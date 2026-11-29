// Cc.dll's vertex smoothing and painting: CcWorld::SmoothAll and
// VertexPaint, CcRoom::ListVertices and ClearPaint, CcObject::ListVertices
// (room.h, object.h), following the original code (docs/cc-replacement.md,
// "Step 4.4.5.2"). Addresses below are the original Cc.dll's. The lights'
// painting itself (CcLight::PaintRoom) is still the original's.
#include "room.h"

#include "bsp.h"
#include "ccmath_impl.h"
#include "ccstring.h"
#include "mesh.h"
#include "object.h"
#include "ph.h"
#include "probe.h"
#include "runtime.h"
#include "srtnode.h"
#include "x87mem.h"

extern "C" {
int __cdecl printf(const char* fmt, ...);
// msvcrt's float-to-integer conversion (truncates; takes ST(0)).
extern void* const cc_imp_ftol __asm__("__imp___ftol");
// Ours (light.cpp), by name.
void __thiscall cc_light_paint_room(CcLight* l, CcRoom* r, bool rebuild) __asm__("?PaintRoom@CcLight@@QAEXPAVCcRoom@@_N@Z");
}

namespace {
using X = pux::cc::Real;
using pux::cc::F;

inline char* at(void* p, unsigned off) { return static_cast<char*>(p) + off; }
template <class T> inline T& field(void* p, unsigned off) { return *reinterpret_cast<T*>(at(p, off)); }
inline void mov32(void* d, const void* s) {
    *static_cast<volatile unsigned*>(d) = *static_cast<const volatile unsigned*>(s);
}

inline int ftol(X v) {
#ifdef CC_PORTABLE
    return pux::cc::x87::ftol_portable(v);
#else
    int r;
    __asm__ volatile("call *%1" : "=a"(r) : "m"(cc_imp_ftol), "t"(v) : "edx", "ecx", "st", "memory");
    return r;
#endif
}

inline CcObject* objects_of(CcRoom* r) { return static_cast<CcObject*>(r->list[1]); }
inline CcLight* light_next(CcLight* l) { return field<CcLight*>(l, 0x108); }
inline CcName& light_name(CcLight* l) { return field<CcName>(l, 0xf8); }

// The paints of the static objects' smooth (+0x50) polygons are deleted.
void clear_paint(CcObject* list) {
    for (CcObject* o = list; o; o = o->room_next) {
        if (!o->is_static) continue;
        CcMesh* const m = o->mesh;
        if (!m) continue;
        for (int i = 0; i < m->npolygons; ++i) {
            CcPolygon* const p = static_cast<CcPolygon**>(m->poly_end)[i];
            if (p->material->unknown_50) {
                ::operator delete(p->paint);
                p->paint = nullptr;
            }
        }
    }
}

// The paint object's type (vftable slot 2): 3 Gouraud, 4 textured.
inline int paint_type(void* paint) {
    using Fn = int(__thiscall*)(void*);
    return (*reinterpret_cast<Fn*>(*static_cast<char**>(paint) + 8))(paint);
}

// A vertex in the object's world space, two groupings (ListVertices).
void world_g1(float* out, const float* p, const CcSRT& s) {
    const float* m = s.m;
    out[0] = F(((X(m[6]) * p[2] + X(m[3]) * p[1]) + X(p[0]) * m[0]) + s.t.x);
    out[1] = F(((X(m[7]) * p[2] + X(m[1]) * p[0]) + X(m[4]) * p[1]) + s.t.y);
    out[2] = F(((X(m[8]) * p[2] + X(m[2]) * p[0]) + X(m[5]) * p[1]) + s.t.z);
}
void world_g2(float* out, const float* p, const CcSRT& s) {
    const float* m = s.m;
    out[0] = F(((X(m[3]) * p[1] + X(m[6]) * p[2]) + X(m[0]) * p[0]) + s.t.x);
    out[1] = F(((X(m[1]) * p[0] + X(m[4]) * p[1]) + X(m[7]) * p[2]) + s.t.y);
    out[2] = F(((X(m[2]) * p[0] + X(m[5]) * p[1]) + X(m[8]) * p[2]) + s.t.z);
}

// At the head of the world's temporary list (SmoothAll, inlined).
void to_temp(CcListVertex* v) {
    CcWorld* const w = v->world;
    v->next = w->temp_vertices;
    if (v->next) v->next->prev = v;
    v->prev = nullptr;
    w->temp_vertices = v;
}

}  // namespace

// ---- CcObject::ListVertices (0x10016de0) -----------------------------------------------
//
// For each polygon with a smooth material (flag set, +0x50 == 1): three list
// vertices in w's general list at the polygon's corners in world space,
// pointing at the corners' colours in the polygon's paint: a textured paint
// (type 4: rgb floats at +4, +0x14, +0x24) or a Gouraud one (type 3: packed
// colours at +4, +8, +0xc). Other paints are skipped; a polygon without a
// paint crashes the original.
void CcObject::ListVertices(CcWorld* w) {
    CC_PROBE(ObjectListVertices);
    GetWorldRelation();
    for (CcPolygon* p = mesh->polygons; p; p = p->next) {
        CcMaterial* const mat = p->material;
        if (!mat->flag || mat->unknown_50 != 1) continue;
        CcVertex** const va = static_cast<CcVertex**>(mesh->vert_end);
        char* const paint = static_cast<char*>(p->paint);
        if (paint_type(paint) == 4) {
            CcListVertex* v = new CcListVertex(w);
            world_g1(&v->x, &va[p->a]->x, world);
            v->rgb = reinterpret_cast<float*>(paint + 4);
            v = new CcListVertex(w);
            world_g2(&v->x, &va[p->b]->x, world);
            v->rgb = reinterpret_cast<float*>(paint + 0x14);
            v = new CcListVertex(w);
            world_g2(&v->x, &va[p->c]->x, world);
            v->rgb = reinterpret_cast<float*>(paint + 0x24);
        } else if (paint_type(paint) == 3) {
            CcListVertex* v = new CcListVertex(w);
            world_g2(&v->x, &va[p->a]->x, world);
            v->packed = reinterpret_cast<unsigned*>(paint + 4);
            v = new CcListVertex(w);
            world_g1(&v->x, &va[p->b]->x, world);
            v->packed = reinterpret_cast<unsigned*>(paint + 8);
            v = new CcListVertex(w);
            world_g1(&v->x, &va[p->c]->x, world);
            v->packed = reinterpret_cast<unsigned*>(paint + 0xc);
        }
    }
}

// ---- CcRoom ------------------------------------------------------------------------------

void CcRoom::ListVertices(CcWorld* w) {  // 0x1001c820: the static objects
    CC_PROBE(CcRoomListVertices);
    printf("Room: %s\n", name().GetName());
    for (CcObject* o = objects_of(this); o; o = o->room_next)
        if (o->is_static) o->ListVertices(w);
}
void CcRoom::ClearPaint() {  // 0x1001c7b0
    CC_PROBE(CcRoomClearPaint);
    clear_paint(objects_of(this));
}

// ---- CcWorld -----------------------------------------------------------------------------

// 0x10012580. The corners of every smooth polygon of the static objects are
// listed, then welded: each vertex and every other one closer than 0.01 move
// to the temporary list, all get the average colour, and are deleted. The red
// and green sums stay in x87 registers (unrounded), blue is rounded when the
// loop ends; packed colours come back through _ftol with -255 for red and
// green and +255 for blue (as the original).
void CcWorld::SmoothAll(CcCallback* cb) {
    CC_PROBE(CcWorldSmoothAll);
    while (CcListVertex* v = *reinterpret_cast<CcListVertex* volatile*>(&list_vertices)) {
        v->~CcListVertex();
        ::operator delete(v);
    }
    while (CcListVertex* v = *reinterpret_cast<CcListVertex* volatile*>(&temp_vertices)) {
        v->~CcListVertex();
        ::operator delete(v);
    }
    if (cb) cb->Callbackf(0.0f, const_cast<char*>("Building polygon list"));
    printf("Room: %s\n", name().GetName());
    for (CcObject* o = objects_of(this); o; o = o->room_next)
        if (o->is_static) o->ListVertices(this);
    for (CcRoom* r = rooms; r; r = r->next_room) {
        printf("Room: %s\n", r->name().GetName());
        for (CcObject* o = objects_of(r); o; o = o->room_next)
            if (o->is_static) o->ListVertices(this);
    }
    int n = 0;
    for (CcListVertex* v = list_vertices; v; v = v->next) ++n;
    int done = 0;
    while (CcListVertex* cur = list_vertices) {
        cur->Unlink();
        to_temp(cur);
        if (cb) {
            const float pct = F(X(100.0f) - (X(n - done) * 100.0f) / X(n));
            cb->Callbackf(pct, const_cast<char*>("Welding vertices"));
        }
        for (CcListVertex* v = list_vertices; v;) {
            CcListVertex* const nx = v->next;
            const X dx = X(cur->x) - v->x, dy = X(cur->y) - v->y, dz = X(cur->z) - v->z;
            const X d = pux::cc::Fpu<X>::sqrt((dz * dz + dy * dy) + dx * dx);
            if (d < X(0.01f)) {
                v->Unlink();
                to_temp(v);
            }
            v = nx;
        }
        X r = 0.0f, g = 0.0f, b = 0.0f, cnt = 0.0f;
        const float k = 0.00392156886f;
        for (CcListVertex* v = temp_vertices; v; v = v->next) {
            if (const float* c = v->rgb) {
                r += c[0];
                g += c[1];
                b += c[2];
            } else {
                const unsigned col = *v->packed;
                const X rr = X(int((col >> 16) & 0xff)) * k;
                const float gg = F(X(int((col >> 8) & 0xff)) * k);
                const float bb = F(X(int(col & 0xff)) * k);
                r += rr;
                g += gg;
                b += bb;
            }
            cnt += 1.0f;
        }
        const float cntf = F(cnt), bf = F(b);
        const float inv = F(X(1.0f) / cntf);
        const float R = F(r * inv), G = F(g * inv), B = F(X(bf) * inv);
        for (CcListVertex* v = temp_vertices; v; v = v->next) {
            if (float* c = v->rgb) {
                mov32(&c[0], &R);
                mov32(&c[1], &G);
                mov32(&c[2], &B);
            } else {
                int hi = ftol(X(R) * -255.0) << 8;
                hi = (hi + ftol(X(G) * -255.0)) << 8;
                *v->packed = (unsigned)(ftol(X(B) * 255.0) - hi);
            }
        }
        while (CcListVertex* v = *reinterpret_cast<CcListVertex* volatile*>(&temp_vertices)) {
            v->Unlink();
            ::operator delete(v);
            ++done;
        }
    }
    if (cb) cb->Callbackf(100.0f, const_cast<char*>("Done"));
}

// 0x10011e00. The static objects' smooth polygons lose their paints (world,
// then each room), the world's static tree is rebuilt when asked, then every
// light (the world's, then each room's) paints the world, then every room in
// turn; the rebuilt tree is deleted again at the end.
void CcWorld::VertexPaint(bool rebuild, CcCallback* cb) {
    CC_PROBE(CcWorldVertexPaint);
    int nrooms1 = 1, nlights = 0;
    for (CcRoom* r = rooms; r; r = r->next_room) {
        ++nrooms1;
        for (CcLight* l = r->lights; l; l = light_next(l)) ++nlights;
    }
    for (CcLight* l = lights; l; l = light_next(l)) ++nlights;
    if (cb) cb->Callbackf(0.0f, const_cast<char*>("Clearing World"));
    clear_paint(objects_of(this));
    int k = 1;
    for (CcRoom* r = rooms; r; r = r->next_room, ++k) {
        if (cb)
            cb->Callbackf(F(((X(k) + 1.0f) * 100.0f) / X(nrooms1)), const_cast<char*>("Clearing Room '%s'"),
                          r->name().GetName());
        clear_paint(objects_of(r));
    }
    if (cb) cb->Callbackf(100.0f, const_cast<char*>("Clearing Room"));
    if (rebuild) CreateStaticBsp(cb);
    int i = 0;
    auto paint_world = [&](CcLight* l) {
        if (cb)
            cb->Callbackf(F((X(i) * 100.0f) / X(nlights)), const_cast<char*>("Painting World with '%s'"),
                          light_name(l).GetName());
        cc_light_paint_room(l, this, rebuild);
        ++i;
    };
    for (CcLight* l = lights; l; l = light_next(l)) paint_world(l);
    for (CcRoom* r = rooms; r; r = r->next_room)
        for (CcLight* l = r->lights; l; l = light_next(l)) paint_world(l);
    int base = nlights;
    for (CcRoom* rm = rooms; rm; rm = rm->next_room, base += nlights) {
        int j = 0;
        auto paint_room = [&](CcLight* l) {
            if (cb)
                cb->Callbackf(F((X(base + j) * 100.0f) / X(nlights * nrooms1)),
                              const_cast<char*>("Painting Room '%s' with '%s'"), rm->name().GetName(),
                              light_name(l).GetName());
            cc_light_paint_room(l, rm, rebuild);
            ++j;
        };
        for (CcLight* l = lights; l; l = light_next(l)) paint_room(l);
        for (CcRoom* r = rooms; r; r = r->next_room)
            for (CcLight* l = r->lights; l; l = light_next(l)) paint_room(l);
    }
    if (rebuild) {
        if (static_bsp) pux::cc::vdelete(static_bsp);
        static_bsp = nullptr;
    }
    if (cb) cb->Callbackf(100.0f, const_cast<char*>("Done!"));
}
