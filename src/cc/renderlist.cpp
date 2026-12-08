// Cc.dll's render list (renderlist.h) and the render functions of CcObject
// and CcRoom that fill it, following the original's code (addresses below;
// docs/port/cc-replacement.md, "Step 4.5.4.2"). CcLight (step 4.5.5.2), CcProjector
// (light.h) and the camera (4.5.7): their fields are read by offset here.
#include "renderlist.h"

#include "ccmath_impl.h"
#include "mesh.h"
#include "object.h"
#include "objpoly.h"
#include "pool.h"
#include "probe.h"
#include "room.h"
#include "sprite.h"
#include "runtime.h"
#include "x87mem.h"
#include "camera.h"
#include "light.h"
#include "gttexture.h"
#include "ccsyms.h"

extern "C" {
// msvcrt's float-to-integer conversion (truncates; takes ST(0)).
extern void* const cc_imp_ftol __asm__("__imp___ftol");
// Ours (projector.cpp, protected).
// Ours (sprite.cpp).
}

namespace pux::cc::pool {
AffectingNext g_affecting_next = {g_render.affecting_lights[0], g_render.affecting_projectors[0]};
}  // namespace pux::cc::pool

namespace {
using X = pux::cc::Real;
using pux::cc::F;
using pux::cc::pue1;
namespace nf = pux::cc::nf;
using namespace pux::cc::pool;

inline int ftol(X v) {
#ifdef CC_PORTABLE
    return pux::cc::x87::ftol_portable(v);
#else
    int r;
    __asm__ volatile("call *%1" : "=a"(r) : "m"(cc_imp_ftol), "t"(v) : "edx", "ecx", "st", "memory");
    return r;
#endif
}
inline void put(float& d, const float& s) { __builtin_memcpy(&d, &s, 4); }
inline void put_u(void* d, const void* s) {
    *static_cast<volatile unsigned*>(d) = *static_cast<const volatile unsigned*>(s);
}
template <class O>
inline float& f(O* p, unsigned off) { return field<float>(p, off); }
// A flag byte as the original tests it (a bool would be tested by its low bit).
inline unsigned char byte_of(const void* p) { return *static_cast<const volatile unsigned char*>(p); }

// The room's object lists: objects (+8), backdrops (+0xc), portals (+0x10).
inline CcObject* room_list(CcRoom* r, unsigned off) { return field<Ptr32<CcObject>>(r, off); }
const unsigned kObjectLists[3] = {8, 0xc, 0x10};

// The camera's fields (step 4.5.7).
namespace cam {
enum : unsigned {
    kRadius = 0x8fc,     // added to an object's radius for the distance test
    kSortScale = 0x914,  // z to the sort key's range (1 / far, inferred)
    kMirror = 0x91c,
    kBackdropPass = 0x91e,
    kFar = 0x92c,
    kFrame = 0x94c,      // the frame stamp of the material batches
    kLodByDistance = 0x9e0,
};
}

// 0x1001bda0: v = M^T v in place (no translation).
void rotate_t(float* v, const float* m) {
    const X y = (X(m[7]) * v[2] + X(m[1]) * v[0]) + X(m[4]) * v[1];
    const X z = (X(m[8]) * v[2] + X(m[2]) * v[0]) + X(m[5]) * v[1];
    const X x = (X(m[6]) * v[2] + X(m[3]) * v[1]) + X(m[0]) * v[0];
    v[0] = F(x), v[1] = F(y), v[2] = F(z);
}

// The key the original stores: 0x80000000 - _ftol(v).
inline void set_key(CcSortObject* s, X v) {
    const unsigned k = 0x80000000u - static_cast<unsigned>(ftol(v));
    __builtin_memcpy(s->key, &k, 4);
}
}  // namespace

// ---- CcAffectingLight, CcAffectingProjector (8) ------------------------------------

// 0x1000c430, 0x1000c470
void* CcAffectingLight::operator new(decltype(sizeof 0)) { return take(g_affecting_next.light, 8, g_render.affecting_light); }
void CcAffectingLight::operator delete(void* p) {
    give(p, g_affecting_next.light, g_render.affecting_lights[0], 8, g_render.affecting_light);
}
// 0x1000c6d0, 0x1000c4c0 (both classes')
CcAffectingLight::CcAffectingLight() : next(nullptr), light(nullptr) {}
CcAffectingLight::CcAffectingLight(CcLight* l, CcAffectingLight* n) : next(n), light(l) {}
// 0x1000c4e0
CcAffectingLight::~CcAffectingLight() {
    CcAffectingLight* volatile self = this;
    if (next) delete next;
    self->next = nullptr;
}
// 0x100024c0 (both classes')
CcAffectingLight& CcAffectingLight::operator=(const CcAffectingLight& b) {
    put_u(&next, &b.next), put_u(&light, &b.light);
    return *this;
}

// 0x1000c640, 0x1000c680
void* CcAffectingProjector::operator new(decltype(sizeof 0)) {
    return take(g_affecting_next.projector, 8, g_render.affecting_projector);
}
void CcAffectingProjector::operator delete(void* p) {
    give(p, g_affecting_next.projector, g_render.affecting_projectors[0], 8, g_render.affecting_projector);
}
CcAffectingProjector::CcAffectingProjector() : next(nullptr), projector(nullptr) {}
CcAffectingProjector::CcAffectingProjector(CcProjector* p, CcAffectingProjector* n) : next(n), projector(p) {}
// 0x1000c6e0
CcAffectingProjector::~CcAffectingProjector() {
    CcAffectingProjector* volatile self = this;
    if (next) delete next;
    self->next = nullptr;
}
CcAffectingProjector& CcAffectingProjector::operator=(const CcAffectingProjector& b) {
    put_u(&next, &b.next), put_u(&projector, &b.projector);
    return *this;
}

// An object's lights and projectors of the last frame, freed (each list from
// its head: the destructor deletes the rest first).
struct RenderAccess {
    static void free_affecting(CcObject* o) {
        delete o->lights;
        o->lights = nullptr;
        delete o->global_lights;
        o->global_lights = nullptr;
        delete o->projectors;
        o->projectors = nullptr;
    }
};

// ---- CcRenderList (0x28), CcLinkSort (0x800) ---------------------------------------

// 0x1001c870
CcRenderList::CcRenderList()
    : objects(nullptr), backdrops(nullptr), portals(nullptr), rooms(nullptr), textures(nullptr), materials(nullptr),
      sorted(nullptr), layer_polys(nullptr), temp_sprites(nullptr) {}
// 0x100052f0
CcRenderList& CcRenderList::operator=(const CcRenderList& b) {
    for (unsigned k = 0; k < sizeof *this; k += 4)
        put_u(reinterpret_cast<char*>(this) + k, reinterpret_cast<const char*>(&b) + k);
    return *this;
}
// 0x1001c890
CcRenderList::~CcRenderList() {
    CC_PROBE(RenderListDtor);
    CcRenderList* volatile self = this;
    for (CcRoom* r = rooms; r; r = r->render_next) {
        for (unsigned off : kObjectLists)
            for (CcObject* o = room_list(r, off); o; o = o->room_next) RenderAccess::free_affecting(o);
        for (CcProjector* p = ptr_as<CcProjector>(r->projectors); p; p = field<Ptr32<CcProjector>>(p, 0)) {
            if (CcProjectorPoly* q = field<Ptr32<CcProjectorPoly>>(p, 0x4c)) q->DeleteAll();
            field<Ptr32<CcProjectorPoly>>(p, 0x4c) = nullptr;
        }
    }
    self->rooms = nullptr;
    if (layer_polys) {
        layer_polys->DeleteAll();
        self->layer_polys = nullptr;
    }
    if (CcTempSprite* t = temp_sprites) {
        cc_temp_sprite_dtor(t);
        ::operator delete(t);
    }
}

// 0x1000afb0
CcLinkSort& CcLinkSort::operator=(const CcLinkSort& b) {
    for (unsigned k = 0; k < sizeof *this; k += 4)
        put_u(reinterpret_cast<char*>(this) + k, reinterpret_cast<const char*>(&b) + k);
    return *this;
}
// 0x100180e0: four passes over the key's bytes, each object to the front of
// its bucket; the third and fourth leave the first array as they found it
// (its heads are not cleared after the last pass).
void CcLinkSort::Sort(CcSortObject* list) {
    CC_PROBE(LinkSortSort);
    for (int i = 0; i < 256; ++i) a[i] = nullptr, b[i] = nullptr;
    if (!list) return;
    for (CcSortObject* o = list; o;) {
        CcSortObject* const n = o->sort_next;
        Ptr32<CcSortObject>& h = a[255 - o->key[0]];
        o->sort_next = h, h = o;
        o = n;
    }
    for (int i = 0; i < 256; ++i) {
        CcSortObject* o = a[i];
        if (!o) continue;
        a[i] = nullptr;
        while (o) {
            CcSortObject* const n = o->sort_next;
            Ptr32<CcSortObject>& h = b[o->key[1]];
            o->sort_next = h, h = o;
            o = n;
        }
    }
    for (int i = 0; i < 256; ++i) {
        CcSortObject* o = b[i];
        if (!o) continue;
        b[i] = nullptr;
        while (o) {
            CcSortObject* const n = o->sort_next;
            Ptr32<CcSortObject>& h = a[255 - o->key[2]];
            o->sort_next = h, h = o;
            o = n;
        }
    }
    for (int i = 0; i < 256; ++i)
        for (CcSortObject* o = a[i]; o;) {
            CcSortObject* const n = o->sort_next;
            Ptr32<CcSortObject>& h = b[o->key[3]];
            o->sort_next = h, h = o;
            o = n;
        }
}
// 0x100181e0: slot 0 of each object, the next one read after the call.
void CcLinkSort::PostSort(void* camera_data) {
    using Fn = void(__thiscall*)(CcSortObject*, void*);
    for (int i = 0; i < 256; ++i)
        for (CcSortObject* o = b[i]; o; o = o->sort_next) (*reinterpret_cast<Fn* const*>(o))[0](o, camera_data);
}

// ---- CcObject ----------------------------------------------------------------------

// 0x1001b000: the mesh's vertices into camera space (oow invalid again),
// then each polygon facing the camera (in a mirror the corners b and c
// swapped) into a batch: sorted by its corners' z when the material blends
// (or sort_all), else in its material's list, the material in its texture's
// (or the list's untextured ones) once a frame.
void CcObject::AddVisiblePolygonsToRenderList(CcCamera* c, CcRenderList& l, bool sort_all) {
    CC_PROBE(ObjectAddVisiblePolygons);
    CcMesh* const m = mesh;
    int k = 0;
    for (CcVertex* v = m->vertices; v; v = v->next, ++k) {
        float* const o = ptr_as<float>(vertices[k]);
        const float* const r = relative.m;
        o[0] = F(((X(v->x) * r[0] + X(v->z) * r[6]) + X(v->y) * r[3]) + relative.t.x);
        o[1] = F(((X(v->z) * r[7] + X(v->y) * r[4]) + X(v->x) * r[1]) + relative.t.y);
        o[2] = F(((X(v->z) * r[8] + X(v->y) * r[5]) + X(v->x) * r[2]) + relative.t.z);
        field<unsigned char>(vertices[k], 0x14) = 0;
        field<unsigned char>(vertices[k], 0x15) = 0;
    }
    for (int i = 0; i < m->npolygons; ++i) {
        CcObjPolygon* const op = polygons[i];
        CcPolygon* const mp = op->poly;
        const float* const a = ptr_as<const float>(vertices[mp->a]);
        const float* p = ptr_as<const float>(vertices[mp->b]);
        const float* q = ptr_as<const float>(vertices[mp->c]);
        if (byte_of(c, cam::kMirror)) {
            const float* const t = p;
            p = q, q = t;
        }
        // e1 = p - a (x rounded), e2 = q - a (x and y rounded), n = e2 x e1
        // PUE1 (0x1001b480): p - a's x unrounded
        const X px = pue1() ? X(p[0]) - a[0] : X(F(X(p[0]) - a[0]));
        const X py = X(p[1]) - a[1], pz = X(p[2]) - a[2];
        const float qx = F(X(q[0]) - a[0]), qy = F(X(q[1]) - a[1]);
        const X qz = X(q[2]) - a[2];
        const float nx = F(X(qy) * pz - qz * py);
        const float ny = F(qz * px - X(qx) * pz);
        const X nz = py * qx - X(qy) * px;
        // test ah 0x41, jp: culled unless n . a <= 0 (NaN culls)
        // PUE1: only culled above 0
        if (!nf::le((X(a[2]) * nz + X(ny) * a[1]) + X(nx) * a[0], X(0.0f))) continue;
        CcMaterial* const mat = op->poly->material;
        if (mat->unknown_04 || sort_all) {
            set_key(op, ((X(q[2]) + p[2]) + a[2]) * f(c, cam::kSortScale) * __builtin_bit_cast(float, 0x4caaaaabu));
            op->sort_next = l.sorted;
            l.sorted = op;
            continue;
        }
        const int frame = field<int>(c, cam::kFrame);
        int& stamp = mat->unknown_20[0];
        if (GtTexture* const tex = ptr_from_bits<GtTexture>(mat->unknown_08)) {
            if (stamp != frame) {
                if (field<int>(tex, 0x80) != frame) {
                    field<Ptr32<void>>(tex, 0x78) = nullptr;
                    field<Ptr32<void>>(tex, 0x7c) = l.textures;
#if CC_MSVC_ABI
                    l.textures = reinterpret_cast<void*>(mat->unknown_08);  // read again, as the original does
#else
                    l.textures = tex;  // natively the word +0x08 is an arena offset: its pointer
#endif
                    field<int>(tex, 0x80) = field<int>(c, cam::kFrame);
                }
                field<Ptr32<void>>(mat, 0x28) = nullptr;
                field<Ptr32<void>>(mat, 0x24) = field<Ptr32<void>>(tex, 0x78);
                field<Ptr32<CcMaterial>>(tex, 0x78) = mat;
                stamp = field<int>(c, cam::kFrame);
            }
        } else if (stamp != frame) {
            field<Ptr32<void>>(mat, 0x28) = nullptr;
            field<Ptr32<CcMaterial>>(mat, 0x24) = l.materials;
            l.materials = mat;
            stamp = field<int>(c, cam::kFrame);
        }
        op->sort_next = field<Ptr32<CcSortObject>>(mat, 0x28);
        field<Ptr32<CcObjPolygon>>(mat, 0x28) = op;
    }
}

// 0x1001bab0: a projector (enabled, its camera relation once a frame)
// reaches the object when its circle overlaps the object's in the
// projector's u, v plane (no depth test).
void CcObject::AddAffectingProjectors(CcProjector* first, CcCamera* c) {
    for (CcProjector* p = first; p; p = field<Ptr32<CcProjector>>(p, 0)) {
        if (!byte_of(p, 0x6d)) continue;
        if (!byte_of(p, 0x50)) cc_projector_camera_relation(p, c);
        const X dx = X(relative.t.x) - f(p, 0x1c), dy = X(relative.t.y) - f(p, 0x20), dz = X(relative.t.z) - f(p, 0x24);
        const float u = F((dz * f(p, 0x30) + dy * f(p, 0x2c)) + dx * f(p, 0x28));
        const X v = (dz * f(p, 0x3c) + dy * f(p, 0x38)) + dx * f(p, 0x34);
        const X r = X(current_radius) + f(p, 0x18);
        // and 0x4100, jne: only when (r + R)^2 is above (not NaN)
        if (!(r * r > v * v + X(u) * u)) continue;
        projectors = new CcAffectingProjector(reinterpret_cast<CcProjector*>(p), projectors);
    }
}

// 0x1001bbb0: a light (enabled, intensity not at or below 0, not static-only
// for a static object) reaches the object when its range does (an infinite
// range always); its camera relation (and a spot's direction) once a frame.
// Lights with +0x130 set go to the second list.
void CcObject::AddAffectingLights(CcLight* first, CcCamera* c) {
    for (CcLight* L = first; L; L = field<Ptr32<CcLight>>(L, 0x108)) {
        if (byte_of(L, 0x14c) && is_static) continue;
        if (!byte_of(L, 0x14d)) continue;
        if (nf::le(f(L, 0x140), 0.0f)) continue;  // test ah 0x41, jnp (PUE1 0x1001c030: a NaN too)
        if (field<unsigned>(L, 0x148) != 0x7f7fffffu) {
            CcSrtNode* const n = reinterpret_cast<CcSrtNode*>(L);
            if (n->GetNodeRelation(reinterpret_cast<CcSrtNode*>(c)) && nf::lt(f(L, 0x170), 3.14159265f)) {
                for (unsigned k = 0; k < 12; k += 4) put_u(at(L, 0x118 + k), at(L, 0x164 + k));
                rotate_t(&f(L, 0x118), n->relative.m);
            }
            const X r = X(current_radius) + f(L, 0x148);
            const X dx = X(relative.t.x) - f(L, 0x4c), dy = X(relative.t.y) - f(L, 0x50), dz = X(relative.t.z) - f(L, 0x54);
            // and 0x4100, jne: only when (r + range)^2 is above the distance squared
            if (!(r * r > (dz * dz + dy * dy) + dx * dx)) continue;
        }
        if (field<int>(L, 0x130)) global_lights = new CcAffectingLight(reinterpret_cast<CcLight*>(L), global_lights);
        else lights = new CcAffectingLight(reinterpret_cast<CcLight*>(L), lights);
    }
}

// ---- CcRoom ------------------------------------------------------------------------

// 0x1001b640: each object (visible, with a mesh, of the pass's mirror mode)
// in camera space, its LOD range, the near and far planes and the camera's
// sphere, then the clip; a visible one gets its lights and projectors (the
// room's and the world's) and goes to the list for its mesh type. A portal
// ends the walk.
void CcRoom::AddVisibleObjectsToRenderList(CcCamera* c, CcRenderList& l, CcObject* o) {
    CC_PROBE(RoomAddVisibleObjects);
    for (; o; o = o->room_next) {
        o->rendered = 0;
        if (!byte_of(&o->visible)) continue;
        CcMesh* const m = o->mesh;
        if (!m) continue;
        if (o->vampire == 1 && byte_of(c, cam::kBackdropPass)) continue;
        if (o->vampire == 2 && !byte_of(c, cam::kBackdropPass)) continue;
        o->GetNodeRelation(reinterpret_cast<CcSrtNode*>(c));
        if (o->lod_enabled) {
            if (byte_of(c, cam::kLodByDistance)) {
                const X d = X(o->relative.t.z) / o->relative.scale;
                if (d > o->lod_max) continue;
                if (nf::lt(d, o->lod_min)) continue;  // PUE1 0x1001bae0: NaN flips here and below
            } else if (o->lod_min > __builtin_bit_cast(float, 0x3c23d70au)) {  // 0.01
                continue;
            }
        }
        const X rx = X(m->radius) * o->relative.scale;
        const float r = F(rx);
        put(o->current_radius, r);
        const float z = o->relative.t.z;
        if (-(pue1() ? rx : X(r)) > z) continue;  // PUE1: the radius unrounded here
        if (X(z) - r > f(c, cam::kFar)) continue;
        const float x = o->relative.t.x, y = o->relative.t.y;
        const X rr = X(r) + f(c, cam::kRadius);
        if (nf::lt(rr * rr, (X(x) * x + X(y) * y) + X(z) * z)) continue;  // jnp: NaN passes (not in PUE1)
        o->rendered = 1;
        if (!l.clip->IsObjectVisible(o->relative.t, o->current_radius)) continue;
        o->AddAffectingLights(lights, c);
        if (o->is_static) o->AddAffectingProjectors(projectors, c);
        if (this != ptr_as<CcRoom>(world)) {
            CcRoom* const w = ptr_as<CcRoom>(world);
            o->AddAffectingLights(w->lights, c);
            if (o->is_static) o->AddAffectingProjectors(w->projectors, c);
        }
        if (byte_of(&m->portal)) {
            o->render_next = l.portals;
            l.portals = o;
            return;
        }
        if (byte_of(&m->backdrop)) {
            o->render_next = l.backdrops;
            l.backdrops = o;
        } else {
            o->render_next = l.objects;
            l.objects = o;
        }
    }
}

// 0x1001b900: each custom object (+0x110 set) in camera space; when its
// slot 18 says visible, into the sorted list by its z.
void CcRoom::AddVisibleCusObjectsToRenderList(CcCamera* c, CcRenderList& l, CcCustomObject* o) {
    using IsVisible = int(__thiscall*)(CcCustomObject*, CcCamera*, CcScreenClip*);
    for (; o; o = o->room_next) {
        if (!byte_of(o, 0x110)) continue;
        o->GetNodeRelation(reinterpret_cast<CcSrtNode*>(c));
#if CC_MSVC_ABI
        if (!(*reinterpret_cast<IsVisible* const*>(o))[18](o, c, l.clip)) continue;
#else
        // Itanium: the virtual destructor takes two slots, so slot 18 is not
        // at index 18; call the member (its bool as the slot's int).
        struct Access : CcCustomObject {
            using CcCustomObject::IsVisible;
        };
        if (!(o->*(&Access::IsVisible))(c, l.clip)) continue;
#endif
        CcSortObject* const s = o;
        set_key(s, X(o->relative.t.z) * f(c, cam::kSortScale) * 268435456.0f);
        s->sort_next = l.sorted;
        l.sorted = s;
    }
}

// 0x1001ba10: each visible sprite (+0x5d) in camera space (its position
// node's relation); kept when 0 <= z <= far (a NaN passes) and the clip
// sees its sphere, into the sorted list by its z.
void CcRoom::AddVisibleSpritesToRenderList(CcCamera* c, CcRenderList& l, CcSprite* s) {
    CC_PROBE(RoomAddVisibleSprites);
    for (; s; s = s->room_next) {
        if (!byte_of(&s->visible)) continue;
        s->GetNodeRelation(reinterpret_cast<CcSrtNode*>(c));
        if (nf::lt(s->result.z, 0.0f)) continue;  // PUE1 0x1001beb0: a NaN is behind
        if (s->result.z > f(c, cam::kFar)) continue;
        if (!l.clip->IsObjectVisible(s->result, s->radius)) continue;
        CcSortObject* const o = s;
        set_key(o, X(s->result.z) * f(c, cam::kSortScale) * 268435456.0f);
        o->sort_next = l.sorted;
        l.sorted = o;
    }
}

// 0x1001be10: the objects' lights and projectors of the last frame freed;
// each light's intensity at most 1 and its falloff factors, each
// projector's polygons and camera relation forgotten (not freed).
void CcRoom::InitializeForRendering() {
    CC_PROBE(RoomInitializeForRendering);
    for (unsigned off : kObjectLists)
        for (CcObject* o = room_list(this, off); o; o = o->room_next) RenderAccess::free_affecting(o);
    for (CcLight* L = lights; L; L = field<Ptr32<CcLight>>(L, 0x108)) {
        if (f(L, 0x140) > 1.0f) put(f(L, 0x140), 1.0f);
        f(L, 0x110) = F(X(1.0f) / (X(f(L, 0x148)) - f(L, 0x144)));
        if (nf::lt(f(L, 0x174), 3.14159265f))  // PUE1 0x1001c310: a NaN cone too
            f(L, 0x114) = F(X(1.0f) / (X(f(L, 0x174)) - f(L, 0x170)));
    }
    for (CcProjector* p = ptr_as<CcProjector>(projectors); p; p = field<Ptr32<CcProjector>>(p, 0)) {
        field<unsigned char>(p, 0x50) = 0;
        field<Ptr32<void>>(p, 0x4c) = nullptr;
    }
}
