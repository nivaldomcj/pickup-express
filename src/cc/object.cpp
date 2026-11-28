// Cc.dll's CcSortObject, CcCustomObject and CcObject (object.h), following
// the original code (docs/cc-replacement.md, "Step 4.4.4"). Addresses below are
// the original Cc.dll's. Floats are moved as dwords; arithmetic in 80-bit
// long double with the original's grouping.
#include "object.h"

#include "bsp.h"
#include "ccmath_impl.h"
#include "ccstring.h"
#include "mesh.h"
#include "ph.h"
#include "probe.h"
#include "runtime.h"

extern "C" {
int __cdecl sprintf(char* buf, const char* fmt, ...);
// Ours (objpoly.cpp; the constructor and destructor are inlined here, as in the original).
extern const void* const cc_objpolygon_vftable[] __asm__("??_7CcObjPolygon@@6B@");
// Ours (protected).
void* __thiscall cc_blueprint_mesh_ctor2(void* self, CcMesh* m, CcWorld* w) __asm__("??0CcBlueprint@@IAE@PAVCcMesh@@PAVCcWorld@@@Z");
}

namespace {
using X = long double;
using pux::cc::F;

inline void mov32(void* d, const void* s) {
    *static_cast<volatile unsigned*>(d) = *static_cast<const volatile unsigned*>(s);
}
inline void movn(void* d, const void* s, int n) {
    for (int i = 0; i < n; ++i) mov32(static_cast<unsigned*>(d) + i, static_cast<const unsigned*>(s) + i);
}
inline void mov8(void* d, const void* s) {
    *static_cast<volatile unsigned char*>(d) = *static_cast<const volatile unsigned char*>(s);
}
inline char* at(void* p, unsigned off) { return static_cast<char*>(p) + off; }
inline const char* at(const void* p, unsigned off) { return static_cast<const char*>(p) + off; }
template <class T> inline T& field(void* p, unsigned off) { return *reinterpret_cast<T*>(at(p, off)); }

// The room's lists.
inline CcObject*& bsp_head(CcRoom* r) { return field<CcObject*>(r, 4); }
inline CcCustomObject*& custom_head(CcRoom* r) { return field<CcCustomObject*>(r, 0x18); }
inline CcWorld* world_of(CcRoom* r) { return field<CcWorld*>(r, 0x2c); }
// The list for the mesh's type: portals, backdrops or plain objects.
inline CcObject*& type_head(CcRoom* r, const CcMesh* m) {
    return field<CcObject*>(r, m->portal ? 0x10 : m->backdrop ? 0xc : 8);
}

// CcObjPolygon (0x1c): vftable, +4, +8, owner (+0xc), mesh polygon (+0x10),
// flat normal (+0x14, 3 floats), a list of links (+0x18).
// CcObjVertex (0x1c): +0x10 index, +0x14 (u8), +0x18 normal (3 floats).
struct PolyLink {  // a CcObjPolygon's texture layers (CcTexLayerPoly, render path)
    PolyLink* next;  // +0x00
    PolyLink* prev;  // +0x04
    char* owner;     // +0x08  the CcObjPolygon whose list holds it, or 0
    int refs;        // +0x0c  deleted at 0 or less
};

// The fields after the CcLoadableEntity (+0x104 on).
void copy_object_fields(CcObject* d, const CcObject* s) {
    for (unsigned o = 0x104; o < 0x148; o += 4) mov32(at(d, o), at(s, o));
    mov8(at(d, 0x148), at(s, 0x148));
    mov8(at(d, 0x149), at(s, 0x149));
    for (unsigned o = 0x14c; o < 0x164; o += 4) mov32(at(d, o), at(s, o));
    for (unsigned o = 0x164; o < 0x168; ++o) mov8(at(d, o), at(s, o));
    mov32(at(d, 0x168), at(s, 0x168));
}

// v in the object's world space (AddToBspList): two groupings.
void world_ab(float* out, const float* v, const CcSRT& w) {
    const float* m = w.m;
    out[0] = F(((X(v[1]) * m[3] + X(v[2]) * m[6]) + X(v[0]) * m[0]) + w.t.x);
    out[1] = F(((X(v[1]) * m[4] + X(v[2]) * m[7]) + X(v[0]) * m[1]) + w.t.y);
    out[2] = F(((X(v[1]) * m[5] + X(v[2]) * m[8]) + X(v[0]) * m[2]) + w.t.z);
}
void world_c(float* out, const float* v, const CcSRT& w) {
    const float* m = w.m;
    out[0] = F(((X(v[0]) * m[0] + X(v[1]) * m[3]) + X(v[2]) * m[6]) + w.t.x);
    out[1] = F(((X(v[2]) * m[7] + X(v[1]) * m[4]) + X(v[0]) * m[1]) + w.t.y);
    out[2] = F(((X(v[1]) * m[5] + X(v[2]) * m[8]) + X(v[0]) * m[2]) + w.t.z);
}

inline CcVertex* mesh_vertex(CcMesh* m, int i) { return static_cast<CcVertex**>(m->vert_end)[i]; }
inline CcPolygon* mesh_polygon(CcMesh* m, int i) { return static_cast<CcPolygon**>(m->poly_end)[i]; }

}  // namespace

// ---- CcSortObject (0xc) ---------------------------------------------------------------

CcSortObject::CcSortObject() {  // 0x1000afd0: the vftable only
    CC_PROBE(SortObjectCtor);
}
CcSortObject::CcSortObject(const CcSortObject& b) {  // 0x1000afe0
    CC_PROBE(SortObjectCopyCtor);
    mov32(&sort_next, &b.sort_next);
    mov32(key, b.key);
    for (int i = 0; i < 4; ++i) mov8(&key[i], &b.key[i]);
}
CcSortObject& CcSortObject::operator=(const CcSortObject& b) {  // 0x1000b020
    CC_PROBE(SortObjectAssign);
    mov32(&sort_next, &b.sort_next);
    mov32(key, b.key);
    for (int i = 0; i < 4; ++i) mov8(&key[i], &b.key[i]);
    return *this;
}

// ---- CcCustomObject (0x114) -------------------------------------------------------------

CcCustomObject::CcCustomObject() {  // 0x10014a60 (+0x110 and the sort fields left)
    CC_PROBE(CustomObjectCtor);
    custom_room = nullptr;
    room_next = nullptr;
    room_prev = nullptr;
}
CcCustomObject::CcCustomObject(const CcCustomObject& b) : CcSrtNode(b), CcSortObject(b) {  // 0x1000b050
    CC_PROBE(CustomObjectCopyCtor);
    mov32(&room_next, &b.room_next);
    mov32(&room_prev, &b.room_prev);
    mov32(&custom_room, &b.custom_room);
    unknown_110 = b.unknown_110;
}
CcCustomObject::~CcCustomObject() {  // 0x10014b00
    CC_PROBE(CustomObjectDtor);
    DetachFromRoom();
}
CcCustomObject& CcCustomObject::operator=(const CcCustomObject& b) {  // 0x1000b6d0
    CC_PROBE(CustomObjectAssign);
    CcSrtNode::operator=(b);
    CcSortObject::operator=(b);
    mov32(&room_next, &b.room_next);
    mov32(&room_prev, &b.room_prev);
    mov32(&custom_room, &b.custom_room);
    unknown_110 = b.unknown_110;
    return *this;
}
// 0x10014cf0: at the head of r's custom objects.
void CcCustomObject::AddToRoom(CcRoom* r) {
    CC_PROBE(CustomObjectAddToRoom);
    DetachFromRoom();
    custom_room = r;
    room_next = custom_head(r);
    custom_head(r) = this;
    room_prev = nullptr;
    if (room_next) room_next->room_prev = this;
}
__attribute__((noinline)) void CcCustomObject::DetachFromRoom() {  // 0x10014d70
    CC_PROBE(CustomObjectDetachFromRoom);
    if (!custom_room) return;
    if (!room_prev) custom_head(custom_room) = room_next;
    else room_prev->room_next = room_next;
    if (room_next) room_next->room_prev = room_prev;
    custom_room = nullptr;
}

// ---- CcObject (0x16c) ---------------------------------------------------------------------

CcObject::CcObject() {  // 0x10015750
    CC_PROBE(ObjectCtor);
    ResetMembers();
}
CcObject::CcObject(const CcObject& b) : CcLoadableEntity(b), CcNamedSrtNode(b) {  // 0x1000f050
    CC_PROBE(ObjectCopyCtor);
    copy_object_fields(this, &b);
}
CcObject& CcObject::operator=(CcObject& b) {  // 0x1000f3c0
    CC_PROBE(ObjectAssign);
    entity = b.entity;
    CcNamedSrtNode::operator=(b);
    copy_object_fields(this, &b);
    return *this;
}
// 0x100157e0: the members, then the node (name, hierarchy), then the record.
CcObject::~CcObject() {
    CC_PROBE(ObjectDtor);
    DestroyMembers();
}
// 0x10015970. Not reset: +0x11c, the radius, +0x148, the quaternion, +0xdc,
// +0xf0 and the record pointer.
void CcObject::ResetMembers() {
    CC_PROBE(ObjectResetMembers);
    room_next = room_prev = bsp_next = nullptr;
    room = nullptr;
    portal_room = nullptr;
    portal_type = -1;
    reinterpret_cast<CcMatrixRot&>(relative).Reset();
    relative.t.x = relative.t.y = relative.t.z = 0;
    reinterpret_cast<CcMatrixRot&>(world).Reset();
    world.t.x = world.t.y = world.t.z = 0;
    world_hash = rel_hash = parent_hash = 0;
    vertices = nullptr;
    polygons = nullptr;
    bsp = nullptr;
    parent = next = prev = child = nullptr;
    inst_next = inst_prev = nullptr;
    mesh = nullptr;
    name().Clear();
    rot_mode = 0;
    lod_enabled = 0;
    lod_max = 3.40282347e38f;
    lod_min = 1.17549435e-38f;
    ambience[3] = 1.0f;
    ambience[0] = ambience[1] = ambience[2] = 1.0f;
    bsp_enabled = true;
    visible = true;
    is_static = 0;
    collidable = 1;
    pos.x = pos.y = pos.z = 0;
    rot.Reset();
    scale = 1.0f;
    field<int>(axis_raw, 0) = field<int>(axis_raw, 4) = field<int>(axis_raw, 8) = 0;
    vampire = 0;
    lights = global_lights = nullptr;
    projectors = nullptr;
    object_id = 0;
}
// 0x10015ac0: the object vertices and polygons (with their normals; the
// polygons' links are unlinked and deleted when no longer referenced), then
// out of the mesh's instances.
void CcObject::DetachFromMesh() {
    CC_PROBE(ObjectDetachFromMesh);
    if (vertices) {
        if (mesh)
            for (int i = 0; i < mesh->nvertices; ++i)
                if (char* v = reinterpret_cast<char*>(vertices[i])) {
                    ::operator delete(field<void*>(v, 0x18));
                    ::operator delete(v);
                }
        ::operator delete(vertices);
        vertices = nullptr;
    }
    if (polygons) {
        if (mesh)
            for (int i = 0; i < mesh->npolygons; ++i)
                if (char* p = reinterpret_cast<char*>(polygons[i])) {
                    field<const void*>(p, 0) = cc_objpolygon_vftable;  // ~CcObjPolygon inlined
                    ::operator delete(field<void*>(p, 0x14));
                    for (PolyLink* q = field<PolyLink*>(p, 0x18); q;) {
                        PolyLink* const n = q->next;
                        if (q->owner) {
                            if (n) n->prev = q->prev;
                            if (!q->prev) field<PolyLink*>(q->owner, 0x18) = q->next;
                            else q->prev->next = q->next;
                            q->owner = nullptr;
                        }
                        if (q->refs < 1) ::operator delete(q);
                        q = n;
                    }
                    ::operator delete(p);
                }
        ::operator delete(polygons);
        polygons = nullptr;
    }
    if (mesh) {
        if (inst_next) inst_next->inst_prev = inst_prev;
        if (inst_prev) inst_prev->inst_next = inst_next;
        else mesh->objects = inst_next;
        mesh = nullptr;
    }
}
// 0x10015c60. Not inlined: the destructor ends with it.
__attribute__((noinline)) void CcObject::DestroyMembers() {
    CC_PROBE(ObjectDestroyMembers);
    Unlink();
    DetachFromMesh();
    name().~CcName();
    if (bsp) pux::cc::vdelete(bsp);
    bsp = nullptr;
}
void CcObject::SetVampireMode(CC_VAMPIREMODE m, bool recurse) {  // 0x10015ca0
    CC_PROBE(ObjectSetVampireMode);
    vampire = m;
    if (recurse && !unknown_f0)
        for (CcSrtNode* c = child; c; c = c->next) c->SetVampireMode(m, true);
}
CC_VAMPIREMODE CcObject::GetVampireMode() {  // 0x10015ce0
    CC_PROBE(ObjectGetVampireMode);
    return static_cast<CC_VAMPIREMODE>(vampire);
}
void CcObject::SetPortalRoom(CcRoom* r) {  // 0x10015cf0
    CC_PROBE(ObjectSetPortalRoom);
    portal_room = r;
}
void CcObject::SetPortalType(CC_PORTALTYPE t) {  // 0x10015d00
    CC_PROBE(ObjectSetPortalType);
    portal_type = t;
}
CC_PORTALTYPE CcObject::GetPortalType() {  // 0x10015d10
    CC_PROBE(ObjectGetPortalType);
    return static_cast<CC_PORTALTYPE>(mesh->portal ? portal_type : -1);
}
CcObjPolygon* CcObject::GetPolygon(int i) {  // 0x10015d30
    CC_PROBE(ObjectGetPolygon);
    return polygons ? polygons[i] : nullptr;
}
CcObjVertex* CcObject::GetVertex(int i) {  // 0x10015d50
    CC_PROBE(ObjectGetVertex);
    return vertices ? vertices[i] : nullptr;
}
void CcObject::Hide(bool recurse) {  // 0x10015d70
    CC_PROBE(ObjectHide);
    visible = false;
    if (recurse && !unknown_f0)
        for (CcSrtNode* c = child; c; c = c->next) c->Hide(true);
}
void CcObject::Unhide(bool recurse) {  // 0x10015db0
    CC_PROBE(ObjectUnhide);
    visible = true;
    if (recurse && !unknown_f0)
        for (CcSrtNode* c = child; c; c = c->next) c->Unhide(true);
}
// 0x10015df0: the children get this object's room (not r).
void CcObject::SetRoom(CcRoom* r, bool recurse) {
    CC_PROBE(ObjectSetRoom);
    if (r && room != r) {
        Unlink();
        Link(r);
    }
    if (recurse)
        for (CcSrtNode* c = child; c; c = c->next) c->SetRoom(room, true);
}
// 0x10015e40: at the head of r's list for the mesh's type, and of its
// dynamic-BSP objects when the object has a tree.
void CcObject::Link(CcRoom* r) {
    CC_PROBE(ObjectLink);
    room = r;
    room_prev = nullptr;
    CcObject*& head = type_head(r, mesh);
    room_next = head;
    head = this;
    if (room_next) room_next->room_prev = this;
    if (bsp) {
        bsp_next = bsp_head(room);
        bsp_head(room) = this;
    }
}
// 0x10015ed0: out of both room lists (the room pointer is kept).
void CcObject::Unlink() {
    CC_PROBE(ObjectUnlink);
    CcRoom* const r = room;
    if (!r) return;
    if (CcObject* h = bsp_head(r)) {
        if (h == this) {
            bsp_head(r) = bsp_next;
        } else {
            for (CcObject* q = h->bsp_next; q; q = q->bsp_next) {
                if (q == this) {
                    h->bsp_next = bsp_next;
                    break;
                }
                h = q;
            }
        }
    }
    if (room_next) room_next->room_prev = room_prev;
    if (room_prev) room_prev->room_next = room_next;
    else type_head(room, mesh) = room_next;
}
// 0x10015f90: only for a mesh out of build state, on an object without one.
// The object takes the mesh's world transform as its local one, its name,
// vampire mode and LOD fields; smooth materials get vertex normals, flat ones
// polygon normals (allocated, not computed).
int CcObject::SetMesh(CcMesh* m) {
    CC_PROBE(ObjectSetMesh);
    if (!m || mesh || m->build) return 0;
    mesh = m;
    m->GetWorldRelation();
    movn(&pos, &m->world.t, 3);
    movn(&rot, &m->world, 11);
    name() = m->name();
    vampire = m->vampire;
    vertices = static_cast<CcObjVertex**>(::operator new((unsigned)m->nvertices << 2));
    for (int i = 0; i < m->nvertices; ++i) {
        char* v = static_cast<char*>(::operator new(0x1c));
        if (v) {
            field<int>(v, 0x10) = i;
            field<unsigned char>(v, 0x14) = 0;
            field<void*>(v, 0x18) = nullptr;
        }
        vertices[i] = reinterpret_cast<CcObjVertex*>(v);
    }
    polygons = static_cast<CcObjPolygon**>(::operator new((unsigned)m->npolygons << 2));
    for (int i = 0; i < m->npolygons; ++i) {
        char* p = static_cast<char*>(::operator new(0x1c));
        if (p) {
            CcPolygon* const src = mesh_polygon(m, i);
            field<const void*>(p, 0) = cc_objpolygon_vftable;
            field<void*>(p, 0xc) = nullptr;
            field<CcPolygon*>(p, 0x10) = src;
            field<void*>(p, 0x14) = nullptr;
            field<void*>(p, 0x18) = nullptr;
        }
        polygons[i] = reinterpret_cast<CcObjPolygon*>(p);
        char* const op = reinterpret_cast<char*>(polygons[i]);
        CcPolygon* const mp = field<CcPolygon*>(op, 0x10);
        CcMaterial* const mat = mp->material;
        if (mat && mat->unknown_50) {
            if (!mat->flag) {
                field<void*>(op, 0x14) = ::operator new(0xc);
            } else {
                const int idx[3] = {mp->a, mp->b, mp->c};
                for (int k = 0; k < 3; ++k) {
                    char* const v = reinterpret_cast<char*>(vertices[idx[k]]);
                    if (!field<void*>(v, 0x18)) field<void*>(reinterpret_cast<char*>(vertices[idx[k]]), 0x18) = ::operator new(0xc);
                }
            }
        }
    }
    lod_enabled = m->lod_enabled;
    mov32(&lod_min, &m->lod_min);
    mov32(&lod_max, &m->lod_max);
    mov8(&visible, &m->visible);
    return 1;
}
CcMesh* CcObject::GetMesh() {  // 0x10013b20
    CC_PROBE(ObjectGetMesh);
    return mesh;
}
// 0x10016440 (also AttachToWorld): in r's lists and the mesh's instances; the
// object polygons get the object as owner.
void CcObject::AttachToRoom(CcRoom* r) {
    CC_PROBE(ObjectAttachToRoom);
    Link(r);
    inst_next = mesh->objects;
    if (inst_next) inst_next->inst_prev = this;
    inst_prev = nullptr;
    mesh->objects = this;
    for (int i = 0; i < mesh->npolygons; ++i) field<CcObject*>(polygons[i], 0xc) = this;
}
void CcObject::AttachToWorld(CcWorld* w) {
    CC_PROBE(ObjectAttachToWorld);
    AttachToRoom(reinterpret_cast<CcRoom*>(w));
}
// 0x100161f0 (also AddToWorld): a new object takes this one's record
// pointer, node, name and fields (this one is reset) and is attached to r.
CcObject* CcObject::AddToRoom(CcRoom* r) {
    CC_PROBE(ObjectAddToRoom);
    CcObject* n = new CcObject;
    n->entity = entity;
    static_cast<CcSrtNode&>(*n) = *this;
    n->name() = name();
    copy_object_fields(n, this);
    ResetMembers();
    n->AttachToRoom(r);
    return n;
}
CcObject* CcObject::AddToWorld(CcWorld* w) {
    CC_PROBE(ObjectAddToWorld);
    return AddToRoom(reinterpret_cast<CcRoom*>(w));
}
// 0x100164b0: a new CcLoadedObject (inlined) at the head of the scene's list.
void CcObject::CreateLoadedEntity(CcLoadedScene* s, int ref) {
    CC_PROBE(ObjectCreateLoadedEntity);
    new CcLoadedObject(s, this, ref);
}
// 0x10016560. The copy gets this object's transforms and fields, a clone of
// the mesh (with a blueprint in the room's world), this room, the name plus
// suffix (also on the mesh's name; no check for a null name), and with a
// parent, this object's local transform under it; children are duplicated
// under the copy. The copy's dynamic BSP is not built (it has no mesh yet).
CcSrtNode* CcObject::Duplicate(CcSrtNode* p, bool recurse, char* suffix) {
    CC_PROBE(ObjectDuplicate);
    CcObject* n = new CcObject;
    movn(n->axis_raw, axis_raw, 4);
    mov8(&n->unknown_f0, &unknown_f0);
    movn(&n->rot, &rot, 11);
    movn(&n->relative, &relative, 14);
    movn(&n->pos, &pos, 3);
    movn(&n->quat, &quat, 4);
    n->rot_mode = rot_mode;
    mov32(&n->scale, &scale);
    movn(&n->world, &world, 14);
    mov8(&n->collidable, &collidable);
    mov8(&n->is_static, &is_static);
    mov8(&n->lod_enabled, &lod_enabled);
    mov8(&n->visible, &visible);
    n->portal_type = portal_type;
    n->vampire = vampire;
    mov32(&n->lod_max, &lod_max);
    mov32(&n->lod_min, &lod_min);
    n->object_id = object_id;
    n->name() = name();
    if (bsp) n->CreateDynamicBsp(false);
    n->portal_room = portal_room;
    mov32(&n->current_radius, &current_radius);
    CcMesh* const m = mesh->Clone();
    CcWorld* const w = world_of(room);
    m->SetBuildState(false);
    void* bp = ::operator new(0x20);
    m->blueprint = bp ? static_cast<CcBlueprint*>(cc_blueprint_mesh_ctor2(bp, m, w)) : nullptr;
    n->SetMesh(m);
    n->AttachToRoom(room);
    if (suffix) {
        char buf[256];
        sprintf(buf, "%s%s", n->name().GetName(), suffix);
        n->name().SetName(buf);
        sprintf(buf, "%s%s", n->mesh->name().GetName(), suffix);
        n->mesh->name().SetName(buf);
    }
    if (p) {
        n->SetParent(p);
        movn(&n->pos, &pos, 3);
        movn(&n->rot, &rot, 11);
    }
    if (recurse)
        for (CcSrtNode* c = child; c; c = c->next) c->Duplicate(n, recurse, suffix);
    return n;
}
bool CcObject::IsObject() {  // 0x1000f040
    CC_PROBE(ObjectIsObject);
    return true;
}
void CcObject::SetObjectID(unsigned id, bool recurse) {  // 0x100169d0
    CC_PROBE(ObjectSetObjectID);
    object_id = id;
    if (recurse)
        for (CcSrtNode* c = child; c; c = c->next) c->SetObjectID(id, recurse);
}
// 0x10016a10: the bytes over 255 (as floats times 1/255 rounded to float):
// alpha to +0x160, red, green and blue to +0x154.
void CcObject::SetAmbience(CcColorInt c, bool recurse) {
    CC_PROBE(ObjectSetAmbience);
    const float k = 0.00392156886f;
    ambience[3] = F(X(int(c.value >> 24)) * k);
    ambience[0] = F(X(int((c.value >> 16) & 0xff)) * k);
    ambience[1] = F(X(int((c.value >> 8) & 0xff)) * k);
    ambience[2] = F(X(int(c.value & 0xff)) * k);
    if (recurse)
        for (CcSrtNode* n = child; n; n = n->next) n->SetAmbience(c, recurse);
}
// 0x10016ac0: once, for an object with a mesh: a BSP tree of the mesh's
// polygons in the mesh's space (the polygon list is not freed).
void CcObject::CreateDynamicBsp(bool recurse) {
    CC_PROBE(ObjectCreateDynamicBsp);
    if (mesh && !bsp) {
        CcBspPolyList* l = new CcBspPolyList;
        for (int i = 0; i < mesh->npolygons; ++i) {
            CcObjPolygon* const op = polygons[i];
            CcPolygon* const mp = field<CcPolygon*>(op, 0x10);
            CcCoord3d a, b, c;
            movn(&a, mesh_vertex(mesh, mp->a), 3);
            movn(&b, mesh_vertex(mesh, mp->b), 3);
            movn(&c, mesh_vertex(mesh, mp->c), 3);
            CcBspPoly* bp = new CcBspPoly(op, a, b, c);
            bp->AddToList(l);
        }
        bsp = new CcBspTree(nullptr);
        bsp->root = l->CreateBspTree(nullptr);
    }
    if (recurse)
        for (CcSrtNode* c = child; c; c = c->next) c->CreateDynamicBsp(recurse);
}
void CcObject::DisableDynamicBsp(bool recurse) {  // 0x10016c30
    CC_PROBE(ObjectDisableDynamicBsp);
    bsp_enabled = false;
    if (recurse)
        for (CcSrtNode* c = child; c; c = c->next) c->DisableDynamicBsp(recurse);
}
void CcObject::EnableDynamicBsp(bool recurse) {  // 0x10016c60
    CC_PROBE(ObjectEnableDynamicBsp);
    bsp_enabled = true;
    if (recurse)
        for (CcSrtNode* c = child; c; c = c->next) c->EnableDynamicBsp(recurse);
}
// 0x10016c90: the mesh's vertices in world space widen the box (x compared
// unrounded, y and z rounded first).
void CcObject::CalcBox(CcCoord3d& mx, CcCoord3d& mn, bool recurse) {
    CC_PROBE(ObjectCalcBox);
    GetWorldRelation();
    const float* m = world.m;
    for (int i = 0; i < mesh->nvertices; ++i) {
        const float* v = &mesh_vertex(mesh, i)->x;
        const X x = ((X(v[0]) * m[0] + X(m[6]) * v[2]) + X(v[1]) * m[3]) + world.t.x;
        const float y = F(((X(v[1]) * m[4] + X(v[0]) * m[1]) + X(m[7]) * v[2]) + world.t.y);
        const float z = F(((X(v[1]) * m[5] + X(v[0]) * m[2]) + X(m[8]) * v[2]) + world.t.z);
        if (x > X(mx.x)) mx.x = F(x);
        else if (x < X(mn.x)) mn.x = F(x);
        if (X(y) > X(mx.y)) mov32(&mx.y, &y);
        else if (X(y) < X(mn.y)) mov32(&mn.y, &y);
        if (X(z) > X(mx.z)) mov32(&mx.z, &z);
        else if (X(z) < X(mn.z)) mov32(&mn.z, &z);
    }
    if (recurse)
        for (CcSrtNode* c = child; c; c = c->next) c->CalcBox(mx, mn, recurse);
}
// 0x1001dfd0: the mesh's polygons in world space as BSP polygons of l.
void CcObject::AddToBspList(CcBspPolyList* l) {
    CC_PROBE(ObjectAddToBspList);
    CcMesh* const m = mesh;
    if (!m) return;
    GetWorldRelation();
    for (int i = 0; i < m->npolygons; ++i) {
        CcObjPolygon* const op = polygons[i];
        CcPolygon* const mp = field<CcPolygon*>(op, 0x10);
        float va[3], vb[3], vc[3];
        movn(va, mesh_vertex(m, mp->a), 3);
        movn(vb, mesh_vertex(m, mp->b), 3);
        movn(vc, mesh_vertex(m, mp->c), 3);
        CcCoord3d a, b, c;
        world_ab(&a.x, va, world);
        world_ab(&b.x, vb, world);
        world_c(&c.x, vc, world);
        CcBspPoly* bp = new CcBspPoly(op, a, b, c);
        bp->AddToList(l);
    }
}
CcBspTree* CcObject::GetDynamicBsp() {  // 0x1000f020
    CC_PROBE(ObjectGetDynamicBsp);
    return bsp_enabled ? bsp : nullptr;
}

// 0x1001bdf0: the mesh's radius times the world scale, kept rounded at +0x138
// and returned unrounded in ST(0).
extern "C" long double __thiscall cc_object_get_current_radius(CcObject* o) __asm__("?GetCurrentRadius@CcObject@@QAEMXZ");
extern "C" long double __thiscall cc_object_get_current_radius(CcObject* o) {
    CC_PROBE(ObjectGetCurrentRadius);
    const X r = X(o->mesh->radius) * o->world.scale;
    o->current_radius = F(r);
    return r;
}
