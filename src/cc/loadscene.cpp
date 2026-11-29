// Cc.dll's scene loader, CcRoom::LoadScene (room.h), following the original
// code at 0x10021d20 (docs/cc-replacement.md, "Step 4.4.5.3"; the format in
// docs/engine-scene.md). The lights, lens flares, polygon paints and
// textures it creates are still the original's classes.
//
// The original keeps temporaries on its stack across chunks: one CcVertex
// and one CcPolygon per mesh blueprint (a vertex without a position chunk
// keeps the previous one's), and the colours of the paint chunks for the
// whole call. They are kept the same way here. Two global lists collect
// fix-ups: parents by reference (per section) and the BSP node polygons'
// object polygons (to the end of the file).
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
#include "light.h"

inline void* operator new(decltype(sizeof 0), void* p) noexcept { return p; }

class GtTextureGroup;
class GtTextureReference;
class GtTexture;

extern "C" {
// Ours (light.cpp, projector.cpp; by name, without light.h).
void* __thiscall cc_light_ctor(void* self) __asm__("??0CcLight@@QAE@XZ");
void __thiscall cc_light_dtor(void* self) __asm__("??1CcLight@@UAE@XZ");
CcLight* __thiscall cc_light_add_to_room(void* self, CcRoom* r) __asm__("?AddToRoom@CcLight@@QAEPAV1@PAVCcRoom@@@Z");
CcBlueprint* __thiscall cc_light_make_blueprint(void* self, CcWorld* w) __asm__("?MakeBlueprint@CcLight@@QAEPAVCcBlueprint@@PAVCcWorld@@@Z");
void __thiscall cc_light_set_light_map(void* self, GtTexture* t) __asm__("?SetLightMap@CcLight@@QAEXPAVGtTexture@@@Z");
CcLensFlare* __cdecl cc_lens_flare_create(CcWorld* w, GtTexture* a, GtTexture* b) __asm__("?Create@CcLensFlare@@SAPAV1@PAVCcWorld@@PAVGtTexture@@1@Z");
// Ours (gttexture.cpp; by name, without gttexture.h).
GtTextureReference* __cdecl cc_load_texture(GtTextureGroup* g, char* fmt, ...) __asm__("?LoadTexture@GtTextureGroup@@QAAPAVGtTextureReference@@PADZZ");
GtTexture* __thiscall cc_texture_of(GtTextureReference* r) __asm__("?GetTexture@GtTextureReference@@QAEPAVGtTexture@@XZ");
// Ours (polypaint.cpp).
void* __thiscall cc_paint_flat_ctor(void* self, float* c) __asm__("??0CcPolyPaintFlat@@QAE@AAVCcColorFlt@@@Z");
void* __thiscall cc_paint_tri_ctor(void* self, float* a, float* b, float* c) __asm__("??0CcPolyPaintTri@@QAE@AAVCcColorFlt@@00@Z");
void* __thiscall cc_paint_trif_ctor(void* self, float* a, float* b, float* c) __asm__("??0CcPolyPaintTriF@@QAE@AAVCcColorFlt@@00@Z");
}

namespace {
using X = pux::cc::Real;
using pux::cc::F;


using Stream = CcChunkReadStream;

// The two global fix-up lists (0x10120690, 0x10120694).
struct ParentFix {
    Ptr32<ParentFix> next;
    int child;   // reference
    int parent;  // reference
};
struct PolyFix {
    Ptr32<PolyFix> next;
    Ptr32<CcBspNodePoly> poly;
    int index;   // the object polygon
    int object;  // the object's reference
};
ParentFix* g_parents;
PolyFix* g_polys;

// A string of the name chunks: a length, then that many bytes (operator new).
char* read_string(Stream& s) {
    char* p = nullptr;
    const unsigned n = s.ReadInt();
    if (n) {
        p = static_cast<char*>(::operator new(n));
        for (int i = 0; i < (int)n; ++i) p[i] = (char)s.ReadChar();
    }
    return p;
}
// 0xf010 (opened by the caller): the name and the prefix sub-chunks.
void read_name_strings(Stream& s, char*& name, char*& prefix) {
    s.OpenChunk();
    name = read_string(s);
    s.CloseChunk();
    s.OpenChunk();
    prefix = read_string(s);
    s.CloseChunk();
}
void read_name(Stream& s, CcName& n) {
    char *a, *b;
    read_name_strings(s, a, b);
    n.SetName(a);
    n.SetPrefix(b);
    ::operator delete(a);
    ::operator delete(b);
}
// An optional name chunk (f010) of an entity, then the chunk is closed.
void read_entity_name(Stream& s, CcName& n) {
    if (s.OpenChunk() == 0xf010) read_name(s, n);
    s.CloseChunk();
}
void read_vec(Stream& s, float* v) {
    v[0] = s.ReadFloat();
    v[1] = s.ReadFloat();
    v[2] = s.ReadFloat();
}
// A chunk holding a vector (id: f030 colour, f040 position).
void read_vec_chunk(Stream& s, unsigned short id, float* v) {
    if (s.OpenChunk() == id) read_vec(s, v);
    s.CloseChunk();
}

void progress(CcCallback* cb, Stream& s, const char* fmt, const char* name) {
    const float pct = F((X(s.pos) * 100.0f) / X(s.size));
    cb->Callbackf(pct, const_cast<char*>(fmt), name);
}

void add_parent_fix(int child, int parent) {
    if (!parent) return;
    ParentFix* f = static_cast<ParentFix*>(::operator new(0xc));
    if (!f) return;
    f->next = g_parents;
    g_parents = f;
    f->child = child;
    f->parent = parent;
}
// 0x10024a00: the chain from n, its last node first.
void delete_chain(ParentFix* n) {
    if (n && n->next) delete_chain(n->next);
    ::operator delete(n);
}
void delete_parent_fixes() {
    if (!g_parents) return;
    if (ParentFix* n = g_parents->next) delete_chain(n);
    ::operator delete(g_parents);
}

// 0x10024b00: the rotation chunk (f070): axis angles (f040) or a matrix
// (f050: three rows of f040; the decompiler shows a third CloseChunk there,
// the code has two).
void read_rotation(Stream& s, CcSrtNode* n) {
    if (s.OpenChunk() == 0xf070) {
        const unsigned short id = s.OpenChunk();
        if (id == 0xf040) {
            n->rot_mode = 1;
            read_vec(s, reinterpret_cast<float*>(n->axis_raw));
        } else if (id == 0xf050) {
            n->rot_mode = 0;
            field<unsigned>(n, 0xc4) = 0x3f800000;
            field<unsigned>(n, 0xc8) = 0x3f800000;
            for (int r = 0; r < 3; ++r) read_vec_chunk(s, 0xf040, reinterpret_cast<float*>(at(n, 0xa0 + 12 * r)));
        }
        s.CloseChunk();
    }
    s.CloseChunk();
}

// 0x10024fe0: a node polygon (f0c1), its object polygon fixed up later.
CcBspNodePoly* read_node_poly(Stream& s) {
    CcBspNodePoly* p = nullptr;
    if (s.OpenChunk() == 0xf0c1) {
        p = new CcBspNodePoly;
        read_vec_chunk(s, 0xf040, &p->area.x);
        read_vec_chunk(s, 0xf040, &p->normal.x);
        read_vec_chunk(s, 0xf040, &p->v0.x);
        read_vec_chunk(s, 0xf040, &p->e1.x);
        read_vec_chunk(s, 0xf040, &p->e2.x);
        const int index = (int)s.ReadInt();
        const int object = (int)s.ReadInt();
        PolyFix* f = static_cast<PolyFix*>(::operator new(0x10));
        if (f) {
            f->poly = p;
            f->next = g_polys;
            g_polys = f;
            f->index = index;
            f->object = object;
        }
    }
    s.CloseChunk();
    return p;
}
// 0x10024ed0: a node (the f0c0 chunk is open): the negative and positive
// children when flagged, the plane, then its polygons (each at the head).
CcBspNode* read_node(Stream& s) {
    CcBspNode* n = new CcBspNode;
    if (s.ReadInt()) {
        if (s.OpenChunk() == 0xf0c0) n->neg = read_node(s);
        s.CloseChunk();
    }
    if (s.ReadInt()) {
        if (s.OpenChunk() == 0xf0c0) n->pos = read_node(s);
        s.CloseChunk();
    }
    read_vec_chunk(s, 0xf040, &n->normal.x);
    read_vec_chunk(s, 0xf040, &n->point.x);
    while (s.ChunksLeft())
        if (CcBspNodePoly* p = read_node_poly(s)) {
            p->next = n->polys;
            n->polys = p;
        }
    return n;
}
// A tree (f0c0 is open) at the head of a chain.
void read_tree(Stream& s, Ptr32<CcBspTree>& head) {
    head = new CcBspTree(head);
    head->root = read_node(s);
}
// A room's BSP chunks: 0x1200 static trees, 0x1201 portal trees, a bare
// f0c0 a static tree.
void read_room_bsps(Stream& s, CcRoom* r) {
    while (s.ChunksLeft()) {
        const unsigned short id = s.OpenChunk();
        if (id == 0x1200 || id == 0x1201) {
            while (s.ChunksLeft()) {
                if (s.OpenChunk() == 0xf0c0) read_tree(s, id == 0x1200 ? r->static_bsp : r->portal_bsp);
                s.CloseChunk();
            }
        } else if (id == 0xf0c0) {
            read_tree(s, r->static_bsp);
        }
        s.CloseChunk();
    }
}

// A light's chunks (blueprint and instance): colour and lens flare (0x4320),
// shading with a light map (0x4310, 0x4311 with a flag first), cone (0x4330),
// baked (f0b0). Field meanings in engine-scene.md.
void read_light_chunks(Stream& s, CcLight* l, CcWorld* w, GtTextureGroup* g) {
    while (s.ChunksLeft()) {
        const unsigned short id = s.OpenChunk();
        if (id == 0x4320) {
            for (unsigned o = 0x154; o <= 0x160; o += 4) field<float>(l, o) = s.ReadFloat();
            if (s.ChunksLeft()) {
                char *a, *b;
                read_name_strings(s, a, b);
                GtTexture* ta = nullptr;
                GtTexture* tb = nullptr;
                if (a) ta = cc_texture_of(cc_load_texture(g, a));
                if (b) tb = cc_texture_of(cc_load_texture(g, b));
                field<Ptr32<CcLensFlare>>(l, 0x150) = cc_lens_flare_create(w, ta, tb);
                ::operator delete(a);
                ::operator delete(b);
            }
        } else if (id == 0x4310 || id == 0x4311) {
            if (id == 0x4311) field<unsigned char>(l, 0x14f) = s.ReadChar() != 0;
            field<float>(l, 0x140) = s.ReadFloat();
            read_vec_chunk(s, 0xf030, &field<float>(l, 0x134));
            field<float>(l, 0x144) = s.ReadFloat();
            field<float>(l, 0x148) = s.ReadFloat();
            if (s.ChunksLeft()) {
                s.OpenChunk();
                char* t = read_string(s);
                s.CloseChunk();
                cc_light_set_light_map(l, cc_texture_of(cc_load_texture(g, t)));
                ::operator delete(t);
            }
        } else if (id == 0x4330) {
            read_vec_chunk(s, 0xf040, &field<float>(l, 0x164));
            field<float>(l, 0x170) = s.ReadFloat();
            field<float>(l, 0x174) = s.ReadFloat();
        } else if (id == 0xf0b0) {
            field<unsigned char>(l, 0x14c) = s.ReadInt() != 0;
        }
        s.CloseChunk();
    }
}
// The transform of a node: position (f040), scale, rotation.
void read_transform(Stream& s, CcSrtNode* n) {
    read_vec_chunk(s, 0xf040, &n->pos.x);
    n->scale = s.ReadFloat();
    read_rotation(s, n);
}
// The user data chunks (0x4210) of a null.
void read_user_data(Stream& s, CcNull* n) {
    while (s.ChunksLeft()) {
        if (s.OpenChunk() == 0x4210) {
            n->user_size = s.ReadInt();
            n->user_data = ::operator new(n->user_size);
            s.ReadBlock(ptr_as<char>(n->user_data), (int)n->user_size);
        }
        s.CloseChunk();
    }
}

// The original's stack temporaries, each in its own slot for the whole call:
// fields they never set (padding, the meshes' transform caches, ...) are copied
// into the heap objects as whatever the stack held, so ours must not share
// their storage with anything else either.
struct Temps {
    alignas(8) unsigned char mesh[sizeof(CcMesh)];
    alignas(8) unsigned char poly[sizeof(CcPolygon)];
    alignas(8) unsigned char vert[sizeof(CcVertex)];
    alignas(8) unsigned char mat[sizeof(CcMaterial)];
    alignas(8) unsigned char obj[sizeof(CcObject)];
    alignas(8) unsigned char null[sizeof(CcNull)];
    alignas(8) unsigned char light[0x178];
    alignas(8) unsigned char room_name[8];
    float flat[3], tri[3][3], trif[3][3];  // the paint chunks' colours
};

}  // namespace

CcLoadedScene* CcRoom::LoadScene(char* path, GtTextureGroup* group, int flags, CcCallback* cb) {
    CC_PROBE(CcRoomLoadScene);
    if (cb) cb->Callbackf(0.0f, const_cast<char*>("Loading %s"), path);
    Stream s(path);
    if (!s.file) return nullptr;
    CcLoadedScene* const scene = new CcLoadedScene(world, path);
    if (s.ReadChar() != 'C' || s.ReadChar() != 'c' || s.ReadChar() != 'F' || s.ReadChar() != 'f') return scene;
    if (s.ReadInt() != 0x98092901u) return scene;
    if (s.OpenChunk() != 1) return scene;
    g_polys = nullptr;
    Temps t;  // left uninitialised, as the original's stack
    Temps& pc = t;
    while (s.ChunksLeft()) {
        const unsigned short section = s.OpenChunk();
        if (section == 0x3000 && !(flags & 0x40)) {
            // ---- blueprints ----
            g_parents = nullptr;
            while (s.ChunksLeft()) {
                const unsigned short id = s.OpenChunk();
                if (id == 0x3100) {
                    CcMesh& m = *new (t.mesh) CcMesh;
                    CcPolygon& p = *new (t.poly) CcPolygon;
                    CcVertex& v = *new (t.vert) CcVertex;
                    read_entity_name(s, m.name());
                    if (cb) progress(cb, s, "Processing Blueprints, Mesh: %s", m.name().GetName());
                    const int ref = (int)s.ReadInt();
                    m.backdrop = s.ReadChar() != 0;
                    m.portal = s.ReadChar() != 0;
                    bool skip = false;
                    if (m.backdrop && (flags & 0x200)) skip = true;
                    if (m.portal && (flags & 0x100)) skip = true;
                    if ((m.backdrop || m.portal || !(flags & 0x80)) && !skip) {
                        add_parent_fix(ref, (int)s.ReadInt());
                        read_transform(s, &m);
                        while (s.ChunksLeft()) {
                            const unsigned short c = s.OpenChunk();
                            if (c == 0xf0a0) {
                                m.SetVampireMode(static_cast<CC_VAMPIREMODE>(s.ReadInt()), false);
                            } else if (c == 0x3110) {
                                read_vec_chunk(s, 0xf040, &v.x);
                                while (s.ChunksLeft()) {
                                    const unsigned short k = s.OpenChunk();
                                    if (k == 0xf030) {
                                        v.extra = static_cast<float*>(::operator new(0xc));
                                        read_vec(s, v.extra);
                                    } else if (k == 0xf040) {
                                        v.normal = static_cast<float*>(::operator new(0xc));
                                        read_vec(s, v.normal);
                                    }
                                    s.CloseChunk();
                                }
                                v.AddToMesh(m);
                            } else if (c == 0x3120) {
                                p.a = (int)s.ReadInt();
                                p.b = (int)s.ReadInt();
                                p.c = (int)s.ReadInt();
                                p.material = scene->GetMaterialByReference((int)s.ReadInt());
                                while (s.ChunksLeft()) {
                                    const unsigned short k = s.OpenChunk();
                                    if (k == 0xf060) {
                                        for (int i = 0; i < 3; ++i) {
                                            const float u = s.ReadFloat();
                                            const float w = s.ReadFloat();
                                            p.SetMappingCoord(i, u, w);
                                        }
                                    } else if (k == 0xf090) {
                                        const unsigned type = s.ReadInt();
                                        if (type == 1) {
                                            read_vec_chunk(s, 0xf030, pc.flat);
                                            void* q = ::operator new(8 + pux::cc::kVptrExtra);  // a CcPolyPaint has a vtable
                                            p.paint = q ? cc_paint_flat_ctor(q, pc.flat) : nullptr;
                                        } else if (type == 3) {
                                            for (int i = 0; i < 3; ++i) read_vec_chunk(s, 0xf030, pc.tri[i]);
                                            void* q = ::operator new(0x10 + pux::cc::kVptrExtra);  // a CcPolyPaint has a vtable
                                            p.paint = q ? cc_paint_tri_ctor(q, pc.tri[0], pc.tri[1], pc.tri[2]) : nullptr;
                                        } else if (type == 4) {
                                            for (int i = 0; i < 3; ++i) read_vec_chunk(s, 0xf030, pc.trif[i]);
                                            void* q = ::operator new(0x34 + pux::cc::kVptrExtra);  // a CcPolyPaint has a vtable
                                            p.paint = q ? cc_paint_trif_ctor(q, pc.trif[0], pc.trif[1], pc.trif[2]) : nullptr;
                                        }
                                    }
                                    s.CloseChunk();
                                }
                                p.AddToMesh(m);
                            } else if (c == 0xf0b2) {
                                m.visible = s.ReadChar() != 0;
                            } else if (c == 0xf0d0) {
                                m.lod_enabled = s.ReadInt() != 0;
                                m.lod_min = s.ReadFloat();
                                m.lod_max = s.ReadFloat();
                            }
                            s.CloseChunk();
                        }
                        CcMesh* const added = m.AddToWorld(world);
                        if (void* r = ::operator new(0x18)) new (r) CcLoadedMesh(scene, added, ref);
                        if (void* r = ::operator new(0x18)) new (r) CcLoadedBlueprint(scene, added->GetBlueprint(), ref);
                    }
                    v.~CcVertex();
                    p.~CcPolygon();
                    m.~CcMesh();
                } else if (id == 0x4200) {
                    CcNull* const n = new CcNull;
                    read_entity_name(s, n->name());
                    if (cb) progress(cb, s, "Processing Blueprints, Null: %s", n->name().GetName());
                    const int ref = (int)s.ReadInt();
                    s.ReadInt();
                    add_parent_fix(ref, (int)s.ReadInt());
                    read_transform(s, n);
                    CcBlueprint* const bp = n->MakeBlueprint(world);
                    read_user_data(s, n);
                    if (void* r = ::operator new(0x18)) new (r) CcLoadedBlueprint(scene, bp, ref);
                } else if (id == 0x4300) {
                    void* const lm = ::operator new(0x178 + pux::cc::kVptrExtra);  // sizeof(CcLight)
                    CcLight* const l = lm ? static_cast<CcLight*>(cc_light_ctor(lm)) : nullptr;
                    read_entity_name(s, field<CcName>(l, 0xf8));
                    if (cb) progress(cb, s, "Processing Blueprints, Light: %s", field<CcName>(l, 0xf8).GetName());
                    const int ref = (int)s.ReadInt();
                    s.ReadInt();
                    add_parent_fix(ref, (int)s.ReadInt());
                    read_transform(s, reinterpret_cast<CcSrtNode*>(l));
                    read_light_chunks(s, l, world, group);
                    CcBlueprint* const bp = cc_light_make_blueprint(l, world);
                    if (void* r = ::operator new(0x18)) new (r) CcLoadedBlueprint(scene, bp, ref);
                }
                s.CloseChunk();
            }
            for (ParentFix* f = g_parents; f; f = f->next) {
                CcBlueprint* const child = scene->GetBlueprintByReference(f->child);
                CcBlueprint* const parent = scene->GetBlueprintByReference(f->parent);
                if (child && parent) {
                    CcNamedSrtNode* const pn = parent->GetNode();
                    child->GetNode()->SetParent(pn);
                    parent->GetNode()->unknown_f0 = false;
                }
            }
            delete_parent_fixes();
        } else if (section == 0x1000) {
            // ---- rooms: the world's part first, then the rooms ----
            if (cb) progress(cb, s, "Processing Rooms", nullptr);
            if (!(flags & 0x20)) {
                if (s.ChunksLeft()) {
                    if (s.OpenChunk() == 0x1100) {
                        if (cb) progress(cb, s, "Processing World", nullptr);
                        s.OpenChunk();
                        char *a, *b;
                        read_name_strings(s, a, b);
                        s.CloseChunk();
                        if (flags & 0x4000) {
                            world->name().SetName(a);
                            world->name().SetPrefix(b);
                        }
                        if (void* r = ::operator new(0x18)) new (r) CcLoadedRoom(scene, world, (int)s.ReadInt());
                        ::operator delete(a);
                        ::operator delete(b);
                        read_room_bsps(s, world);
                    }
                    s.CloseChunk();
                }
                while (s.ChunksLeft()) {
                    if (s.OpenChunk() == 0x1100) {
                        CcName& rn = *new (t.room_name) CcName;
                        read_entity_name(s, rn);
                        if (cb) progress(cb, s, "Processing Room: %s", rn.GetName());
                        CcRoom* r = world->GetRoomByName(rn);
                        if (!r) {
                            r = world->CreateRoom();
                            r->name() = rn;
                        }
                        if (void* q = ::operator new(0x18)) new (q) CcLoadedRoom(scene, r, (int)s.ReadInt());
                        read_room_bsps(s, r);
                        rn.~CcName();
                    }
                    s.CloseChunk();
                }
            }
        } else if (section == 0x2000) {
            // ---- materials ----
            while (s.ChunksLeft()) {
                if (s.OpenChunk() == 0x2100) {
                    CcMaterial& m = *new (t.mat) CcMaterial;
                    read_entity_name(s, m.name());
                    const int ref = (int)s.ReadInt();
                    if (cb) progress(cb, s, "Processing Material: %s", m.name().GetName());
                    while (s.ChunksLeft()) {
                        switch (s.OpenChunk()) {
                        case 0x2110: {
                            s.OpenChunk();
                            char* t = read_string(s);
                            s.CloseChunk();
                            field<Ptr32<GtTexture>>(&m, 8) = cc_texture_of(cc_load_texture(group, t));
                            ::operator delete(t);
                            break;
                        }
                        case 0x2140:
                            read_vec_chunk(s, 0xf030, &m.colors[1]);
                            read_vec_chunk(s, 0xf030, &m.colors[4]);
                            m.colors[0] = s.ReadFloat();
                            break;
                        case 0x2150:
                            m.unknown_50 = s.ReadChar();
                            m.flag = s.ReadChar() != 0;
                            m.unknown_04 = (int)s.ReadInt();
                            break;
                        case 0x2152:
                            m.unknown_54 = (int)s.ReadInt();
                            m.unknown_58 = s.ReadFloat();
                            m.unknown_5c = s.ReadFloat();
                            break;
                        case 0x2153:
                            m.unknown_54 = (int)s.ReadInt();
                            m.unknown_58 = s.ReadFloat();
                            m.unknown_5c = s.ReadFloat();
                            m.unknown_0c = s.ReadFloat();
                            break;
                        default: break;
                        }
                        s.CloseChunk();
                    }
                    CcMaterial* const added = m.AddToWorld(world);
                    if (void* r = ::operator new(0x18)) new (r) CcLoadedMaterial(scene, added, ref);
                    m.~CcMaterial();
                }
                s.CloseChunk();
            }
        } else if (section == 0x4000) {
            // ---- instances ----
            g_parents = nullptr;
            while (s.ChunksLeft()) {
                const unsigned short id = s.OpenChunk();
                if (id == 0x4100) {
                    if (!(flags & 0x2400) && !(flags & 0x40)) {
                        CcObject& so = *new (t.obj) CcObject;
                        read_entity_name(s, so.name());
                        if (cb) progress(cb, s, "Processing Instance, Object: %s", so.name().GetName());
                        const int ref = (int)s.ReadInt();
                        CcMesh* const mesh = scene->GetMeshByReference((int)s.ReadInt());
                        if (!mesh) {
                            so.~CcObject();
                        } else {
                            so.SetMesh(mesh);
                            CcRoom* r = scene->GetRoomByReference((int)s.ReadInt());
                            if (!r) r = this;
                            CcObject* const o = so.AddToRoom(r);
                            if (void* q = ::operator new(0x18)) new (q) CcLoadedObject(scene, o, ref);
                            so.~CcObject();
                            add_parent_fix(ref, (int)s.ReadInt());
                            o->visible = s.ReadChar() != 0;
                            o->SetPortalType(static_cast<CC_PORTALTYPE>(s.ReadInt()));
                            if (CcRoom* pr = scene->GetRoomByReference((int)s.ReadInt())) o->SetPortalRoom(pr);
                            read_transform(s, o);
                            while (s.ChunksLeft()) {
                                const unsigned short c = s.OpenChunk();
                                if (c == 0x4101) {
                                    while (s.ChunksLeft()) {
                                        if (s.OpenChunk() == 0xf0c0) read_tree(s, o->bsp);
                                        s.CloseChunk();
                                        CcRoom* const home = o->GetRoom();
                                        o->SetRoom(world, false);
                                        o->SetRoom(home, false);
                                    }
                                } else if (c == 0xf0b0) {
                                    o->is_static = s.ReadInt() != 0;
                                } else if (c == 0xf0b1) {
                                    o->collidable = s.ReadInt() != 0;
                                }
                                s.CloseChunk();
                            }
                            if (!o->is_static && (flags & 0x8000)) o->mesh->CreateDynamicBsp(true);
                        }
                    }
                } else if (id == 0x4200) {
                    if (!(flags & 0x3000)) {
                        CcNull& sn = *new (t.null) CcNull;
                        read_entity_name(s, sn.name());
                        if (cb) progress(cb, s, "Processing Instance, Null: %s", sn.name().GetName());
                        const int ref = (int)s.ReadInt();
                        CcRoom* r = scene->GetRoomByReference((int)s.ReadInt());
                        if (!r) r = this;
                        CcNull* const n = sn.AddToRoom(r);
                        if (void* q = ::operator new(0x18)) new (q) CcLoadedNull(scene, n, ref);
                        sn.~CcNull();
                        add_parent_fix(ref, (int)s.ReadInt());
                        read_transform(s, n);
                        read_user_data(s, n);
                    }
                } else if (id == 0x4300 && !(flags & 0x2800)) {
                    unsigned char* const lbuf = t.light;
                    cc_light_ctor(lbuf);
                    read_entity_name(s, field<CcName>(reinterpret_cast<CcLight*>(lbuf), 0xf8));
                    if (cb) progress(cb, s, "Processing Instance, Light: %s", field<CcName>(reinterpret_cast<CcLight*>(lbuf), 0xf8).GetName());
                    const int ref = (int)s.ReadInt();
                    CcRoom* r = scene->GetRoomByReference((int)s.ReadInt());
                    if (!r) r = this;
                    CcLight* const l = reinterpret_cast<CcLight*>(cc_light_add_to_room(lbuf, r));
                    if (void* q = ::operator new(0x18)) new (q) CcLoadedLight(scene, l, ref);
                    cc_light_dtor(lbuf);
                    add_parent_fix(ref, (int)s.ReadInt());
                    read_transform(s, reinterpret_cast<CcSrtNode*>(l));
                    read_light_chunks(s, l, world, group);
                }
                s.CloseChunk();
            }
            for (ParentFix* f = g_parents; f; f = f->next) {
                CcNamedSrtNode* const child = scene->GetSrtNodeByReference(f->child);
                CcNamedSrtNode* const parent = scene->GetSrtNodeByReference(f->parent);
                if (child && parent) {
                    child->SetParent(parent);
                    parent->unknown_f0 = false;
                }
            }
            delete_parent_fixes();
        }
        s.CloseChunk();
    }
    s.CloseChunk();
    if (cb) cb->Callbackf(100.0f, const_cast<char*>("Post Processing BSP-Tree"));
    for (PolyFix* f = g_polys; f;) {
        PolyFix* const nx = f->next;
        if (CcObject* o = scene->GetObjectByReference(f->object)) f->poly->objpoly = o->GetPolygon(f->index);
        ::operator delete(f);
        f = nx;
    }
    if (flags & 8) scene->OptimizeMaterials();
    if (cb) cb->Callbackf(100.0f, const_cast<char*>("Done"));
    return scene;
}
