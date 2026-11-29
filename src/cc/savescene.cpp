// Cc.dll's scene writer, CcRoom::SaveScene (room.h), following the original
// code at 0x10020760 and its helpers (docs/cc-replacement.md, "Step
// 4.4.5.3"). References in the file are the objects' addresses. Pickup.exe
// does not call it (a tool's function); it writes what LoadScene reads, with
// the original's quirks kept: textured paints are written with type 3, and a
// mesh blueprint with instances is written only when its first instance is
// in the room being saved (or in one of the world's rooms when saving the
// world).
#include "room.h"

#include "bsp.h"
#include "ccmath_impl.h"
#include "ccstream.h"
#include "ccstring.h"
#include "mesh.h"
#include "object.h"
#include "ph.h"
#include "probe.h"
#include "runtime.h"
#include "srtnode.h"

class GtTexture;

extern "C" {
// Ours (gttexture.cpp, projector.cpp).
char* __thiscall cc_texture_name(GtTexture* t) __asm__("?GetName@GtTexture@@QAEPADXZ");
GtTexture* __thiscall cc_flare_star(CcLensFlare* f) __asm__("?GetStarTexture@CcLensFlare@@QAEPAVGtTexture@@XZ");
GtTexture* __thiscall cc_flare_flare(CcLensFlare* f) __asm__("?GetFlareTexture@CcLensFlare@@QAEPAVGtTexture@@XZ");
}

namespace {
using X = pux::cc::Real;
using pux::cc::F;
using Out = CcChunkWriteStream;

inline char* at(void* p, unsigned off) { return static_cast<char*>(p) + off; }
template <class T> inline T& field(void* p, unsigned off) { return *reinterpret_cast<T*>(at(p, off)); }
inline unsigned ref(const void* p) { return reinterpret_cast<unsigned>(p); }

// A string chunk (f020): the length with the terminator (0 for none), then
// the bytes.
void write_string(Out& o, const char* s) {
    o.OpenHeader(0xf020);
    unsigned n = 0;
    if (s) {
        while (s[n]) ++n;
        ++n;
    }
    o.WriteInt(n);
    for (int i = 0; i < (int)n; ++i) o.WriteChar((unsigned char)s[i]);
    o.CloseHeader();
}
// 0x10024a30: the name chunk (f010): name, prefix.
void write_name(Out& o, CcName& n) {
    o.OpenHeader(0xf010);
    write_string(o, n.GetName());
    write_string(o, n.prefix);
    o.CloseHeader();
}
// 0x10024c60
void write_vec(Out& o, unsigned short id, const float* v) {
    o.OpenHeader(id);
    o.WriteFloat(v[0]);
    o.WriteFloat(v[1]);
    o.WriteFloat(v[2]);
    o.CloseHeader();
}
// The world transform: position (f040), scale, rotation rows (f070, f050).
void write_transform(Out& o, CcSrtNode* n) {
    n->GetWorldRelation();
    write_vec(o, 0xf040, &n->world.t.x);
    o.WriteFloat(n->scale);
    o.OpenHeader(0xf070);
    const float* const m = n->world.m;  // (the original copies the 11 dwords to its stack first)
    o.OpenHeader(0xf050);
    write_vec(o, 0xf040, m);
    write_vec(o, 0xf040, m + 3);
    write_vec(o, 0xf040, m + 6);
    o.CloseHeader();
    o.CloseHeader();
}
// 0x10024ca0: a node (f0c0) and its subtrees, polygons with their mesh
// polygon's index and owner object.
void write_node(Out& o, CcBspNode* n) {
    if (!n) return;
    o.OpenHeader(0xf0c0);
    if (!n->neg) {
        o.WriteInt(0);
    } else {
        o.WriteInt(1);
        write_node(o, n->neg);
    }
    if (!n->pos) {
        o.WriteInt(0);
    } else {
        o.WriteInt(1);
        write_node(o, n->pos);
    }
    write_vec(o, 0xf040, &n->normal.x);
    write_vec(o, 0xf040, &n->point.x);
    for (CcBspNodePoly* p = n->polys; p; p = p->next) {
        o.OpenHeader(0xf0c1);
        write_vec(o, 0xf040, &p->area.x);
        write_vec(o, 0xf040, &p->normal.x);
        write_vec(o, 0xf040, &p->v0.x);
        write_vec(o, 0xf040, &p->e1.x);
        write_vec(o, 0xf040, &p->e2.x);
        char* const op = reinterpret_cast<char*>(p->objpoly);
        o.WriteInt((unsigned)field<CcPolygon*>(op, 0x10)->index);
        o.WriteInt(field<unsigned>(op, 0xc));
        o.CloseHeader();
    }
    o.CloseHeader();
}
void write_trees(Out& o, unsigned short id, CcBspTree* t) {
    if (!t) return;
    o.OpenHeader(id);
    for (; t; t = t->next) write_node(o, t->root);
    o.CloseHeader();
}
// A colour of a Gouraud or flat paint: the bytes r, g, b of a CcColorInt
// (little endian at c) over 255.
void write_colour_int(Out& o, const unsigned char* c) {
    const float k = 0.00392156886f;
    const float r = F(X(int(c[2])) * k), g = F(X(int(c[1])) * k), b = F(X(int(c[0])) * k);
    o.OpenHeader(0xf030);
    o.WriteFloat(r);
    o.WriteFloat(g);
    o.WriteFloat(b);
    o.CloseHeader();
}
inline int paint_type(void* paint) {
    using Fn = int(__thiscall*)(void*);
    return (*reinterpret_cast<Fn*>(*static_cast<char**>(paint) + 8))(paint);
}

// 0x10020bee: a mesh blueprint (0x3100).
void write_mesh(Out& o, CcMesh* m) {
    o.OpenHeader(0x3100);
    write_name(o, m->name());
    o.WriteInt(ref(m));
    o.WriteChar(m->backdrop);
    o.WriteChar(m->portal);
    o.WriteInt(ref(m->parent));
    write_transform(o, m);
    for (CcVertex* v = m->vertices; v; v = v->next) {
        o.OpenHeader(0x3110);
        write_vec(o, 0xf040, &v->x);
        if (v->normal) write_vec(o, 0xf040, v->normal);
        if (v->extra) write_vec(o, 0xf030, v->extra);
        o.CloseHeader();
    }
    for (CcPolygon* p = m->polygons; p; p = p->next) {
        o.OpenHeader(0x3120);
        o.WriteInt((unsigned)p->a);
        o.WriteInt((unsigned)p->b);
        o.WriteInt((unsigned)p->c);
        o.WriteInt(ref(p->material));
        if (unsigned char* q = static_cast<unsigned char*>(p->paint)) {
            if (paint_type(q) == 1) {
                o.OpenHeader(0xf090);
                o.WriteInt(1);
                write_colour_int(o, q + 4);
                o.CloseHeader();
            }
            if (paint_type(q) == 3) {
                o.OpenHeader(0xf090);
                o.WriteInt(3);
                write_colour_int(o, q + 4);
                write_colour_int(o, q + 8);
                write_colour_int(o, q + 0xc);
                o.CloseHeader();
            }
            if (paint_type(q) == 4) {
                o.OpenHeader(0xf090);
                o.WriteInt(3);  // (sic)
                write_vec(o, 0xf030, reinterpret_cast<float*>(q + 4));
                write_vec(o, 0xf030, reinterpret_cast<float*>(q + 0x14));
                write_vec(o, 0xf030, reinterpret_cast<float*>(q + 0x24));
                o.CloseHeader();
            }
        }
        if (p->uv) {
            o.OpenHeader(0xf060);
            for (int i = 0; i < 6; ++i) o.WriteFloat(p->uv->uv[i]);
            o.CloseHeader();
        }
        o.CloseHeader();
    }
    o.OpenHeader(0xf0a0);
    o.WriteInt((unsigned)m->vampire);
    o.CloseHeader();
    if (m->lod_enabled) {
        o.OpenHeader(0xf0d0);
        o.WriteInt(m->lod_enabled);
        o.WriteFloat(m->lod_min);
        o.WriteFloat(m->lod_max);
        o.CloseHeader();
    }
    o.OpenHeader(0xf0b2);
    o.WriteChar(m->visible);
    o.CloseHeader();
    o.CloseHeader();
}
// 0x100217a0: a null (0x4200), blueprint or instance.
void write_null(Out& o, CcNull* n) {
    o.OpenHeader(0x4200);
    write_name(o, n->name());
    o.WriteInt(ref(n));
    o.WriteInt(ref(n->room));
    o.WriteInt(ref(n->parent));
    write_transform(o, n);
    if (n->user_data && n->user_size) {
        o.OpenHeader(0x4210);
        o.WriteInt(n->user_size);
        o.WriteBlock(static_cast<char*>(n->user_data), (int)n->user_size);
        o.CloseHeader();
    }
    o.CloseHeader();
}
// 0x10021970: a light (0x4300), blueprint or instance.
void write_light(Out& o, char* l) {
    CcSrtNode* const n = reinterpret_cast<CcSrtNode*>(l);
    o.OpenHeader(0x4300);
    write_name(o, field<CcName>(l, 0xf8));
    o.WriteInt(ref(l));
    o.WriteInt(ref(n->room));
    o.WriteInt(ref(n->parent));
    write_transform(o, n);
    o.OpenHeader(0x4311);
    o.WriteChar(field<unsigned char>(l, 0x14f) != 0);
    o.WriteFloat(field<float>(l, 0x140));
    write_vec(o, 0xf030, &field<float>(l, 0x134));
    o.WriteFloat(field<float>(l, 0x144));
    o.WriteFloat(field<float>(l, 0x148));
    if (char* lm = field<char*>(l, 0x130)) write_string(o, cc_texture_name(field<GtTexture*>(lm, 8)));
    o.CloseHeader();
    o.OpenHeader(0x4320);
    for (unsigned off = 0x154; off <= 0x160; off += 4) o.WriteFloat(field<float>(l, off));
    if (CcLensFlare* f = field<CcLensFlare*>(l, 0x150)) {
        write_string(o, cc_texture_name(cc_flare_star(f)));
        write_string(o, cc_texture_name(cc_flare_flare(f)));
    }
    o.CloseHeader();
    o.OpenHeader(0x4330);
    write_vec(o, 0xf040, &field<float>(l, 0x164));
    o.WriteFloat(field<float>(l, 0x170));
    o.WriteFloat(field<float>(l, 0x174));
    o.CloseHeader();
    o.OpenHeader(0xf0b0);
    o.WriteInt(field<unsigned char>(l, 0x14c));
    o.CloseHeader();
    o.CloseHeader();
}
// 0x10021550: an object instance (0x4100).
void write_object(Out& o, CcObject* ob) {
    o.OpenHeader(0x4100);
    write_name(o, ob->name());
    o.WriteInt(ref(ob));
    o.WriteInt(ref(ob->mesh));
    o.WriteInt(ref(ob->room));
    o.WriteInt(ref(ob->parent));
    o.WriteChar(ob->visible);
    o.WriteInt((unsigned)ob->portal_type);
    o.WriteInt(ref(ob->portal_room));
    write_transform(o, ob);
    o.OpenHeader(0xf0b0);
    o.WriteInt(ob->is_static);
    o.CloseHeader();
    o.OpenHeader(0xf0b1);
    o.WriteInt(ob->collidable);
    o.CloseHeader();
    if (ob->bsp) {
        o.OpenHeader(0x4101);
        write_node(o, ob->bsp->root);
        o.CloseHeader();
    }
    o.CloseHeader();
}
// 0x100214b0: a room's instances: objects, backdrops, portals, nulls, lights.
void write_instances(Out& o, CcRoom* r) {
    for (int k = 1; k <= 3; ++k)
        for (CcObject* ob = static_cast<CcObject*>(r->list[k]); ob; ob = ob->room_next) write_object(o, ob);
    for (CcNull* n = static_cast<CcNull*>(r->list[6]); n; n = n->room_next) write_null(o, n);
    for (char* l = reinterpret_cast<char*>(r->lights); l; l = field<char*>(l, 0x108)) write_light(o, l);
}
// A room chunk (0x1100): its name, reference and trees.
void write_room(Out& o, CcRoom* r) {
    o.OpenHeader(0x1100);
    write_name(o, r->name());
    o.WriteInt(ref(r));
    write_trees(o, 0x1200, r->static_bsp);
    write_trees(o, 0x1201, r->portal_bsp);
    o.CloseHeader();
}

}  // namespace

int CcRoom::SaveScene(char* path, int) {
    CC_PROBE(CcRoomSaveScene);
    Out o(path);
    o.WriteChar('C');
    o.WriteChar('c');
    o.WriteChar('F');
    o.WriteChar('f');
    o.WriteInt(0x98092901u);
    o.OpenHeader(1);
    CcWorld* const w = world;
    const bool is_world = w == static_cast<void*>(this);
    if (is_world) {
        o.OpenHeader(0x1000);
        write_room(o, this);
        for (CcRoom* r = w->rooms; r; r = r->next_room) write_room(o, r);
        o.CloseHeader();
    }
    o.OpenHeader(0x2000);
    for (CcMaterial* m = w->GetNextMaterial(nullptr); m; m = w->GetNextMaterial(m)) {
        o.OpenHeader(0x2100);
        write_name(o, m->name());
        o.WriteInt(ref(m));
        if (GtTexture* t = field<GtTexture*>(m, 8)) {
            o.OpenHeader(0x2110);
            write_string(o, cc_texture_name(t));
            o.CloseHeader();
        }
        o.OpenHeader(0x2140);
        write_vec(o, 0xf030, &m->colors[1]);
        write_vec(o, 0xf030, &m->colors[4]);
        o.WriteFloat(m->colors[0]);
        o.CloseHeader();
        o.OpenHeader(0x2150);
        o.WriteChar((unsigned char)m->unknown_50);
        o.WriteChar(m->flag);
        o.WriteInt((unsigned)m->unknown_04);
        o.CloseHeader();
        o.OpenHeader(0x2153);
        o.WriteInt((unsigned)m->unknown_54);
        o.WriteFloat(m->unknown_58);
        o.WriteFloat(m->unknown_5c);
        o.WriteFloat(m->unknown_0c);
        o.CloseHeader();
        o.CloseHeader();
    }
    o.CloseHeader();
    o.OpenHeader(0x3000);
    for (CcBlueprint* b = w->blueprints; b; b = b->GetNext()) {
        if (CcMesh* m = b->GetMesh()) {
            bool write = !m->objects;
            bool first = true;
            for (CcObject* in = m->objects; in && !write; in = in->inst_next, first = false) {
                bool here = in->room == static_cast<void*>(this);
                if (is_world && !here)
                    for (CcRoom* r = w->rooms; r && !here; r = r->next_room) here = in->room == r;
                if (here) {
                    if (first) write = true;
                    break;
                }
            }
            if (write) write_mesh(o, m);
            else continue;
        }
        if (CcNull* n = b->GetNull()) write_null(o, n);
        if (CcLight* l = b->GetLight()) write_light(o, reinterpret_cast<char*>(l));
    }
    o.CloseHeader();
    o.OpenHeader(0x4000);
    if (is_world) {
        write_instances(o, this);
        for (CcRoom* r = w->rooms; r; r = r->next_room) write_instances(o, r);
    } else {
        write_instances(o, this);
    }
    o.CloseHeader();
    o.CloseHeader();
    return 1;
}
