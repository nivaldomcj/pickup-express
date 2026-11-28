// Cc.dll's CcRoom, CcWorld and CcListVertex (room.h), following the
// original code (docs/cc-replacement.md, "Step 4.4.5.1"). Addresses below
// are the original Cc.dll's.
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

inline void* operator new(size_t, void* p) noexcept { return p; }

extern "C" {
// Ours (projector.cpp; named so as not to pull in light.h).
void __thiscall cc_projector_dtor(CcProjector* p) __asm__("??1CcProjector@@QAE@XZ");
void __thiscall cc_lens_flare_dtor(CcLensFlare* l) __asm__("??1CcLensFlare@@QAE@XZ");
// Ours (protected).
void* __thiscall cc_blueprint_mesh_ctor3(void* self, CcMesh* m, CcWorld* w) __asm__("??0CcBlueprint@@IAE@PAVCcMesh@@PAVCcWorld@@@Z");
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
inline char* at(void* p, unsigned off) { return static_cast<char*>(p) + off; }
template <class T> inline T& field(void* p, unsigned off) { return *reinterpret_cast<T*>(at(p, off)); }

// The container's lists (at CcRoom + 4).
enum { L_BSP = 0, L_OBJECTS = 1, L_BACKDROPS = 2, L_PORTALS = 3, L_SPRITES = 4, L_CUSTOM = 5, L_NULLS = 6 };
inline CcObject* objects_of(CcRoom* r) { return static_cast<CcObject*>(r->list[L_OBJECTS]); }
inline CcObject* portals_of(CcRoom* r) { return static_cast<CcObject*>(r->list[L_PORTALS]); }
inline CcNull* nulls_of(CcRoom* r) { return static_cast<CcNull*>(r->list[L_NULLS]); }
inline CcLight* light_next(CcLight* l) { return field<CcLight*>(l, 0x108); }
inline CcName& light_name(CcLight* l) { return field<CcName>(l, 0xf8); }

inline void delete_tree(CcBspTree*& t) {
    if (t) pux::cc::vdelete(t);
    t = nullptr;
}

// The lights delete themselves out of the list; projectors (~CcProjector,
// inlined by the room: out of the list, its material deleted) are freed.
void delete_lights_and_projectors(CcRoom* r) {
    while (CcLight* l = *reinterpret_cast<CcLight* volatile*>(&r->lights)) pux::cc::vdelete(l);
    while (CcProjector* p = *reinterpret_cast<CcProjector* volatile*>(&r->projectors)) {
        cc_projector_dtor(p);
        ::operator delete(p);
    }
}

// The progress of CreateStaticBsp's polygon lists.
void report(CcCallback* cb, int i, int count, const char* fmt, CcObject* o) {
    const float pct = F((X(i) * 100.0f) / X(count));
    cb->Callbackf(pct, const_cast<char*>(fmt), o->name().GetName());
}
inline bool static_collidable(CcObject* o) { return o->is_static && o->collidable; }

// Freeze's loop: the objects' dynamic BSPs go, the objects become static.
void freeze_objects(CcRoom* r) {
    for (CcObject* o = objects_of(r); o; o = o->room_next) {
        if (o->bsp) pux::cc::vdelete(o->bsp);
        o->bsp = nullptr;
        o->bsp_enabled = false;
        o->is_static = 1;
    }
    r->list[L_BSP] = nullptr;
    r->CreateStaticBsp(nullptr);
}

CcWorld* g_worlds;  // 0x10120650: the global list of worlds (only the constructor and destructor use it)

}  // namespace

// ---- CcListVertex (0x20) ----------------------------------------------------------------

CcListVertex::CcListVertex(CcWorld* w) {  // 0x10013c10
    CC_PROBE(ListVertexCtor);
    world = w;
    next = prev = nullptr;
    if (w->list_vertices == this) w->list_vertices = nullptr;
    else if (w->temp_vertices == this) w->temp_vertices = nullptr;
    next = world->list_vertices;
    if (next) next->prev = this;
    prev = nullptr;
    world->list_vertices = this;
    rgb = nullptr;
    packed = nullptr;
}
CcListVertex::~CcListVertex() {  // 0x10013c60
    CC_PROBE(ListVertexDtor);
    Unlink();
}
CcListVertex& CcListVertex::operator=(const CcListVertex& b) {  // 0x1000d1c0
    CC_PROBE(ListVertexAssign);
    movn(this, &b, 8);
    return *this;
}
// 0x10013c60 (also the destructor): out of its list; as the head of neither
// world list, nothing happens to the heads.
__attribute__((noinline)) void CcListVertex::Unlink() {
    CC_PROBE(ListVertexUnlink);
    if (next) next->prev = prev;
    if (prev) {
        prev->next = next;
        return;
    }
    if (world->list_vertices == this) world->list_vertices = next;
    else if (world->temp_vertices == this) world->temp_vertices = next;
}
void CcListVertex::LinktoGeneral() {  // 0x10013ca0: the links are not cleared first
    CC_PROBE(ListVertexLinktoGeneral);
    if (next) next->prev = prev;
    if (!prev) {
        if (world->list_vertices == this) world->list_vertices = next;
        else if (world->temp_vertices == this) world->temp_vertices = next;
    } else {
        prev->next = next;
    }
    next = world->list_vertices;
    if (next) next->prev = this;
    prev = nullptr;
    world->list_vertices = this;
}
void CcListVertex::LinktoTemp() {  // 0x10013d00
    CC_PROBE(ListVertexLinktoTemp);
    if (next) next->prev = prev;
    if (!prev) {
        if (world->list_vertices == this) world->list_vertices = next;
        else if (world->temp_vertices == this) world->temp_vertices = next;
    } else {
        prev->next = next;
    }
    next = world->temp_vertices;
    if (next) next->prev = this;
    prev = nullptr;
    world->temp_vertices = this;
}

// ---- CcRoom (0x50) ------------------------------------------------------------------------

CcRoom::CcRoom() {  // 0x10011360 (protected; for CcWorld)
    CC_PROBE(CcRoomCtorDefault);
    new (name_raw) CcName;
    lights = nullptr;
    projectors = nullptr;
    world = nullptr;
    next_room = prev_room = nullptr;
    static_bsp = portal_bsp = nullptr;
    id = 0;
}
// 0x100113b0: at the head of w's rooms, with w's next id.
CcRoom::CcRoom(CcWorld* w) {
    CC_PROBE(CcRoomCtor);
    new (name_raw) CcName;
    lights = nullptr;
    projectors = nullptr;
    next_room = prev_room = nullptr;
    static_bsp = portal_bsp = nullptr;
    world = w;
    next_room = w->rooms;
    if (next_room) next_room->prev_room = this;
    prev_room = nullptr;
    w->rooms = this;
    id = w->next_room_id++;
}
CcRoom::CcRoom(const CcRoom& b) : CcObjectContainer(b), CcLoadableEntity(b) {  // 0x1000c0f0
    CC_PROBE(CcRoomCopyCtor);
    movn(&next_room, &b.next_room, 11);
}
CcRoom& CcRoom::operator=(CcRoom& b) {  // 0x1000c170
    CC_PROBE(CcRoomAssign);
    movn(list, b.list, 7);
    entity = b.entity;
    movn(&next_room, &b.next_room, 9);
    name() = b.name();
    return *this;
}
// 0x10011420: lights, projectors, the BSPs, out of the world's rooms (unless
// it is the world), the name, the record, then the container's objects.
CcRoom::~CcRoom() {
    CC_PROBE(CcRoomDtor);
    delete_lights_and_projectors(this);
    delete_tree(static_bsp);
    delete_tree(portal_bsp);
    if (world != static_cast<void*>(this)) {
        if (next_room) next_room->prev_room = prev_room;
        if (!prev_room) world->rooms = next_room;
        else prev_room->next_room = next_room;
        world = nullptr;
    }
    name().~CcName();
}
void CcRoom::DeleteMembers() {  // 0x10011590
    CC_PROBE(CcRoomDeleteMembers);
    delete_lights_and_projectors(this);
    delete_tree(static_bsp);
    delete_tree(portal_bsp);
}
void CcRoom::ResetMembers() {  // 0x100116c0
    CC_PROBE(CcRoomResetMembers);
    lights = nullptr;
    projectors = nullptr;
    world = nullptr;
    next_room = prev_room = nullptr;
    static_bsp = portal_bsp = nullptr;
}
CcBspTree* CcRoom::GetStaticBsp() {  // 0x1000c0d0
    CC_PROBE(CcRoomGetStaticBsp);
    return static_bsp;
}
CcBspTree* CcRoom::GetPortalBsp() {  // 0x1000c0e0
    CC_PROBE(CcRoomGetPortalBsp);
    return portal_bsp;
}
CcObject* CcRoom::GetNextObject(CcObject* o) {  // 0x100116e0
    CC_PROBE(CcRoomGetNextObject);
    return o ? o->room_next : objects_of(this);
}
CcLight* CcRoom::GetNextLight(CcLight* l) {  // 0x10011700
    CC_PROBE(CcRoomGetNextLight);
    return l ? light_next(l) : lights;
}
CcNull* CcRoom::GetNextNull(CcNull* n) {  // 0x10011720
    CC_PROBE(CcRoomGetNextNull);
    return n ? n->room_next : nulls_of(this);
}
CcRoom* CcRoom::GetNextRoom() {  // 0x10011740
    CC_PROBE(CcRoomGetNextRoom);
    return next_room;
}
CcRoom* CcRoom::GetPrevRoom() {  // 0x10011740
    CC_PROBE(CcRoomGetPrevRoom);
    return next_room;
}
CcWorld* CcRoom::GetWorld() {  // 0x10011750
    CC_PROBE(CcRoomGetWorld);
    return world;
}
int CcRoom::GetRoomId() {  // 0x10011760
    CC_PROBE(CcRoomGetRoomId);
    return id;
}
// 0x1001c220. For each portal of the room: p in the portal's space; when it
// is behind the portal plane (z <= 0) by less than the radius (scaled), and
// inside one of the portal's triangles (in x, y), p is pushed out along the
// portal's z axis to the radius. NaNs pass the tests.
void CcRoom::ClearPosFromPortals(CcCoord3d& p, float radius) {
    CC_PROBE(CcRoomClearPosFromPortals);
    for (CcObject* o = portals_of(this); o; o = o->room_next) {
        CcMesh* const m = o->mesh;
        if (!m || !m->portal) continue;
        o->GetWorldRelation();
        const CcSRT& s = o->world;
        float q[3];
        movn(q, &p, 3);
        float l[3];
        {
            const X dx = X(q[0]) - s.t.x, dy = X(q[1]) - s.t.y, dz = X(q[2]) - s.t.z;
            const float* mm = s.m;
            l[0] = F(((dz * mm[2] + dy * mm[1]) + dx * mm[0]) * s.inv_scale2);
            l[1] = F(((dz * mm[5] + dy * mm[4]) + dx * mm[3]) * s.inv_scale2);
            l[2] = F(((dz * mm[8] + dy * mm[7]) + dx * mm[6]) * s.inv_scale2);
        }
        const float r = F(X(radius) / s.scale);
        if (X(l[2]) > X(0.0f)) continue;
        if (pux::cc::Fpu<X>::neg(X(r)) > X(l[2])) continue;
        for (CcPolygon* t = m->polygons; t; t = t->next) {
            CcVertex** va = static_cast<CcVertex**>(m->vert_end);
            float v0[3], v1[3], v2[3];
            movn(v0, va[t->a], 3);
            movn(v1, va[t->b], 3);
            movn(v2, va[t->c], 3);
            const X e0 = X(l[0]) - v0[0], e1 = X(l[1]) - v0[1];
            if ((X(v1[0]) - v0[0]) * e1 < (X(v1[1]) - v0[1]) * e0) continue;
            if ((X(v2[0]) - v0[0]) * e1 > (X(v2[1]) - v0[1]) * e0) continue;
            const X f0 = X(l[0]) - v1[0], f1 = X(l[1]) - v1[1];
            if ((X(v2[0]) - v1[0]) * f1 < (X(v2[1]) - v1[1]) * f0) continue;
            const X k = pux::cc::Fpu<X>::neg(X(l[2]) + r);  // fchs (a NaN's sign flips)
            const float* mm = s.m;
            const float ky = F(k * mm[7]), kz = F(k * mm[8]);
            p.x = F(k * mm[6] + p.x);
            p.y = F(X(ky) + p.y);
            p.z = F(X(kz) + p.z);
            break;
        }
    }
}
// 0x1001c470: the room a segment from 'from' to 'to' ends in through the
// portals (PhLine::GetPortalBspCollision), or 0 when it stays in this one.
CcRoom* CcRoom::TracePortals(CcCoord3d& from, CcCoord3d& to, float) {
    CC_PROBE(CcRoomTracePortals);
    PhLine line;
    line.room = this;
    movn(&line.start, &from, 3);
    movn(&line.end, &to, 3);
    CcRoom* const r = line.GetPortalBspCollision();
    return r == this ? nullptr : r;
}
// 0x1001c4d0: the polygons of the static, collidable objects and portals in
// world space, one tree. The callback gets the progress over all objects.
void CcRoom::CreateStaticBsp(CcCallback* cb) {
    CC_PROBE(CcRoomCreateStaticBsp);
    delete_tree(static_bsp);
    int count = 0;
    for (CcObject* o = objects_of(this); o; o = o->room_next) ++count;
    for (CcObject* o = portals_of(this); o; o = o->room_next) ++count;
    CcBspPolyList* l = new CcBspPolyList;
    int i = 0;
    for (CcObject* o = objects_of(this); o; o = o->room_next, ++i)
        if (static_collidable(o)) {
            if (cb) report(cb, i, count, "Building Polygon List for Object '%s'", o);
            o->AddToBspList(l);
        }
    for (CcObject* o = portals_of(this); o; o = o->room_next, ++i)
        if (static_collidable(o)) {
            if (cb) report(cb, i, count, "Building Polygon List for Portal '%s'", o);
            o->AddToBspList(l);
        }
    if (cb) cb->Callbackf(100.0f, const_cast<char*>("Building BSP Tree"));
    static_bsp = new CcBspTree(nullptr);
    static_bsp->root = l->CreateBspTree(nullptr);
}
// 0x1001c660: the non-static, collidable objects build theirs (virtually).
void CcRoom::CreateDynamicBsp() {
    CC_PROBE(CcRoomCreateDynamicBsp);
    for (CcObject* o = objects_of(this); o; o = o->room_next)
        if (!o->is_static && o->collidable) o->CreateDynamicBsp(false);
}
// 0x1001c6a0: the static, collidable portals of type 0.
void CcRoom::CreatePortalBsp() {
    CC_PROBE(CcRoomCreatePortalBsp);
    delete_tree(portal_bsp);
    CcBspPolyList* l = new CcBspPolyList;
    for (CcObject* o = portals_of(this); o; o = o->room_next)
        if (static_collidable(o) && o->portal_type == 0) o->AddToBspList(l);
    portal_bsp = new CcBspTree(nullptr);
    portal_bsp->root = l->CreateBspTree(nullptr);
}
void CcRoom::RemoveStaticBsp() {  // 0x1001c740
    CC_PROBE(CcRoomRemoveStaticBsp);
    delete_tree(static_bsp);
}
// 0x1001c760: every object becomes static, without a dynamic BSP; the
// static tree is rebuilt (virtually).
void CcRoom::Freeze() {
    CC_PROBE(CcRoomFreeze);
    freeze_objects(this);
}

// ---- CcWorld (0x7c) ---------------------------------------------------------------------------

// 0x10011770: at the head of the global list; its own world, id 0.
CcWorld::CcWorld() {
    CC_PROBE(CcWorldCtor);
    next_world = g_worlds;
    if (g_worlds) next_world->prev_world = this;
    prev_world = nullptr;
    g_worlds = this;
    rooms = nullptr;
    scenes = nullptr;
    blueprints = nullptr;
    materials = nullptr;
    lens_flares = nullptr;
    sprite_templates = nullptr;
    list_vertices = nullptr;
    temp_vertices = nullptr;
    world = this;
    next_room_id = 1;
}
CcWorld::CcWorld(const CcWorld& b) : CcRoom(b) {  // 0x1000c1f0
    CC_PROBE(CcWorldCopyCtor);
    movn(&next_world, &b.next_world, 11);
}
CcWorld& CcWorld::operator=(CcWorld& b) {  // 0x1000c370
    CC_PROBE(CcWorldAssign);
    CcRoom::operator=(b);
    movn(&next_world, &b.next_world, 11);
    return *this;
}
// 0x10011800: out of the global list, then everything the world owns, then
// the room part.
CcWorld::~CcWorld() {
    CC_PROBE(CcWorldDtor);
    if (next_world) next_world->prev_world = prev_world;
    if (!prev_world) g_worlds = next_world;
    else prev_world->next_world = next_world;
    while (CcLight* l = *reinterpret_cast<CcLight* volatile*>(&lights)) pux::cc::vdelete(l);
    while (CcProjector* p = *reinterpret_cast<CcProjector* volatile*>(&projectors)) {
        if (field<void*>(p, 8)) cc_projector_dtor(p);
        ::operator delete(p);
    }
    delete_tree(static_bsp);
    delete_tree(portal_bsp);
    while (CcRoom* r = *reinterpret_cast<CcRoom* volatile*>(&rooms)) {
        r->CcRoom::~CcRoom();
        ::operator delete(r);
    }
    while (CcLoadedScene* s = *reinterpret_cast<CcLoadedScene* volatile*>(&scenes)) {
        s->~CcLoadedScene();
        ::operator delete(s);
    }
    while (CcBlueprint* b = *reinterpret_cast<CcBlueprint* volatile*>(&blueprints)) pux::cc::vdelete(b);
    while (CcLensFlare* f = *reinterpret_cast<CcLensFlare* volatile*>(&lens_flares)) {
        cc_lens_flare_dtor(f);
        ::operator delete(f);
    }
    // ~CcSpriteTemplate, inlined (sprite.h)
    while (void** n = *reinterpret_cast<void** volatile*>(&sprite_templates)) {
        void** const nx = static_cast<void**>(n[0]);
        void** const pv = static_cast<void**>(n[1]);
        if (nx) nx[1] = pv;
        if (!pv) field<void*>(n[2], 0x68) = nx;
        else pv[0] = nx;
        if (CcMaterial* m = static_cast<CcMaterial*>(n[3])) {
            m->~CcMaterial();
            ::operator delete(m);
        }
        ::operator delete(n);
    }
    while (CcMaterial* m = *reinterpret_cast<CcMaterial* volatile*>(&materials)) {
        m->~CcMaterial();
        ::operator delete(m);
    }
    while (CcListVertex* v = *reinterpret_cast<CcListVertex* volatile*>(&list_vertices)) {
        v->~CcListVertex();
        ::operator delete(v);
    }
    while (CcListVertex* v = *reinterpret_cast<CcListVertex* volatile*>(&temp_vertices)) {
        v->~CcListVertex();
        ::operator delete(v);
    }
}
CcRoom* CcWorld::CreateRoom() {  // 0x10011a90
    CC_PROBE(CcWorldCreateRoom);
    return new CcRoom(this);
}
CcRoom* CcWorld::GetFirstRoom() {  // 0x10011ab0
    CC_PROBE(CcWorldGetFirstRoom);
    return rooms;
}
CcMaterial* CcWorld::GetNextMaterial(CcMaterial* m) {  // 0x10011ac0
    CC_PROBE(CcWorldGetNextMaterial);
    return m ? m->next : materials;
}
CcBlueprint* CcWorld::GetNextBlueprint(CcBlueprint* b) {  // 0x10011ae0
    CC_PROBE(CcWorldGetNextBlueprint);
    return b ? field<CcBlueprint*>(b, 8) : blueprints;
}
// 0x10011b00: the world when the names match (CcName::Cmp), else the first
// room whose name matches n's.
CcRoom* CcWorld::GetRoomByName(CcName& n) {
    CC_PROBE(CcWorldGetRoomByName);
    if (n.IsVoid()) return nullptr;
    if (name().Cmp(n)) return this;
    for (CcRoom* r = rooms; r; r = r->next_room)
        if (r->name().CmpName(n.GetName())) return r;
    return nullptr;
}
CcRoom* CcWorld::GetRoomById(int i) {  // 0x10011b50 (the world is id 0)
    CC_PROBE(CcWorldGetRoomById);
    if (id == i) return this;
    CcRoom* r = rooms;
    while (r && r->id != i) r = r->next_room;
    return r;
}
// 0x10011b80: the world's nulls, then each room's. After a null of a room,
// the loop keeps asking for that null's successor in every following room,
// so the walk ends with the first room (as the original).
CcNull* CcWorld::GetNextGlobalNull(CcNull* n) {
    CC_PROBE(CcWorldGetNextGlobalNull);
    CcNull* r;
    CcRoom* rm;
    if (n) {
        rm = n->room;
        if (rm) goto walk;
        r = n->room_next;
    } else {
        r = nulls_of(this);
    }
    if (r) return r;
    rm = rooms;
    if (!rm) return r;
walk:
    do {
        r = n ? n->room_next : nulls_of(rm);
        if (r) return r;
        rm = rm->next_room;
    } while (rm);
    return r;
}
CcObject* CcWorld::GetNextGlobalObject(CcObject* o) {  // 0x10011bd0 (as GetNextGlobalNull)
    CC_PROBE(CcWorldGetNextGlobalObject);
    CcObject* r;
    CcRoom* rm;
    if (o) {
        rm = o->room;
        if (rm) goto walk;
        r = o->room_next;
    } else {
        r = objects_of(this);
    }
    if (r) return r;
    rm = rooms;
    if (!rm) return r;
walk:
    do {
        r = o ? o->room_next : objects_of(rm);
        if (r) return r;
        rm = rm->next_room;
    } while (rm);
    return r;
}
// 0x10011c20: in the world's nulls, then each room's: the name, and the
// prefix when one is given.
CcNull* CcWorld::GetNullByName(char* s, char* prefix) {
    CC_PROBE(CcWorldGetNullByName);
    for (CcNull* n = nulls_of(this); n; n = n->room_next)
        if (n->name().CmpName(s) && (!prefix || n->name().CmpPrefix(prefix))) return n;
    for (CcRoom* r = rooms; r; r = r->next_room)
        for (CcNull* n = nulls_of(r); n; n = n->room_next)
            if (n->name().CmpName(s) && (!prefix || n->name().CmpPrefix(prefix))) return n;
    return nullptr;
}
CcObject* CcWorld::GetObjectByName(char* s, char* prefix) {  // 0x10011ce0
    CC_PROBE(CcWorldGetObjectByName);
    for (CcObject* o = objects_of(this); o; o = o->room_next)
        if (o->name().CmpName(s) && (!prefix || o->name().CmpPrefix(prefix))) return o;
    for (CcRoom* r = rooms; r; r = r->next_room)
        for (CcObject* o = objects_of(r); o; o = o->room_next)
            if (o->name().CmpName(s) && (!prefix || o->name().CmpPrefix(prefix))) return o;
    return nullptr;
}
CcLight* CcWorld::GetLightByName(char* s, char* prefix) {  // 0x10011da0: the rooms only
    CC_PROBE(CcWorldGetLightByName);
    for (CcRoom* r = rooms; r; r = r->next_room)
        for (CcLight* l = r->lights; l; l = light_next(l))
            if (light_name(l).CmpName(s) && (!prefix || light_name(l).CmpPrefix(prefix))) return l;
    return nullptr;
}
// 0x10012240: the static, collidable objects of the world and of every
// room (not the portals) in one tree.
void CcWorld::CreateStaticBsp(CcCallback* cb) {
    CC_PROBE(CcWorldCreateStaticBsp);
    delete_tree(static_bsp);
    int count = 0;
    for (CcObject* o = objects_of(this); o; o = o->room_next) ++count;
    for (CcRoom* r = rooms; r; r = r->next_room)
        for (CcObject* o = objects_of(r); o; o = o->room_next) ++count;
    CcBspPolyList* l = new CcBspPolyList;
    int i = 0;
    for (CcObject* o = objects_of(this); o; o = o->room_next, ++i)
        if (static_collidable(o)) {
            if (cb) report(cb, i, count, "Building Polygon List for Object '%s'", o);
            o->AddToBspList(l);
        }
    for (CcRoom* r = rooms; r; r = r->next_room)
        for (CcObject* o = objects_of(r); o; o = o->room_next, ++i)
            if (static_collidable(o)) {
                if (cb) report(cb, i, count, "Building Polygon List for Object '%s'", o);
                o->AddToBspList(l);
            }
    if (cb) cb->Callbackf(100.0f, const_cast<char*>("Building BSP Tree"));
    static_bsp = new CcBspTree(nullptr);
    static_bsp->root = l->CreateBspTree(nullptr);
}
void CcWorld::CreateAllStaticBsp(CcCallback* cb) {  // 0x100123f0: each room's (virtually)
    CC_PROBE(CcWorldCreateAllStaticBsp);
    for (CcRoom* r = rooms; r; r = r->next_room) r->CreateStaticBsp(cb);
}
void CcWorld::CreateAllPortalBsp() {  // 0x10012410
    CC_PROBE(CcWorldCreateAllPortalBsp);
    for (CcRoom* r = rooms; r; r = r->next_room) r->CreatePortalBsp();
}
void CcWorld::CreateAllDynamicBsp() {  // 0x10012430: the world's objects, then each room's
    CC_PROBE(CcWorldCreateAllDynamicBsp);
    for (CcObject* o = objects_of(this); o; o = o->room_next)
        if (!o->is_static && o->collidable) o->CreateDynamicBsp(false);
    for (CcRoom* r = rooms; r; r = r->next_room)
        for (CcObject* o = objects_of(r); o; o = o->room_next)
            if (!o->is_static && o->collidable) o->CreateDynamicBsp(false);
}
void CcWorld::RemoveAllStaticBsp() {  // 0x100124b0: the rooms' (not the world's)
    CC_PROBE(CcWorldRemoveAllStaticBsp);
    for (CcRoom* r = rooms; r; r = r->next_room) delete_tree(r->static_bsp);
}
void CcWorld::FreezeAll() {  // 0x100124e0: the world, then each room (Freeze inlined)
    CC_PROBE(CcWorldFreezeAll);
    freeze_objects(this);
    for (CcRoom* r = rooms; r; r = r->next_room) freeze_objects(r);
}
// 0x10028ce0. A box of sx, sy, sz centred on the origin: a material added to
// the world (flag 1, smooth, grey), a mesh of 8 vertices and 12 triangles
// built on the stack and added to the world (with its own blueprint), and a
// second blueprint of that mesh, returned.
CcBlueprint* CcWorld::CreateBox(float sx, float sy, float sz) {
    CC_PROBE(CcWorldCreateBox);
    CcMesh mesh;
    mesh.SetBuildState(true);
    CcMaterial* m;
    {  // destroyed right after AddToWorld, as in the original
        CcMaterial mat;
        static const unsigned c1 = 0x3df8f8f9, c2 = 0x3efefeff, one = 0x3f800000, k09 = 0x3f666666;
        for (int i = 1; i < 4; ++i) mov32(&mat.colors[i], &c1);
        for (int i = 4; i < 7; ++i) mov32(&mat.colors[i], &c2);
        mat.unknown_50 = 1;
        mat.flag = 1;
        mat.unknown_04 = 0;
        mat.unknown_54 = 0;
        mov32(&mat.unknown_5c, &k09);
        mov32(&mat.unknown_58, &one);
        mat.unknown_0c = 0;
        mat.unknown_08 = 0;
        mat.name().Clear();
        mov32(&mat.colors[0], &one);
        m = mat.AddToWorld(this);
    }
    {
        const float lx = F(X(sx) * X(-0.5f)), ly = F(X(sy) * X(-0.5f)), lz = F(X(sz) * X(-0.5f));
        const float hx = F(X(sx) * X(0.5f)), hy = F(X(sy) * X(0.5f)), hz = F(X(sz) * X(0.5f));
        const float v[8][3] = {{lx, ly, lz}, {hx, ly, lz}, {hx, hy, lz}, {lx, hy, lz},
                               {lx, ly, hz}, {hx, ly, hz}, {hx, hy, hz}, {lx, hy, hz}};
        CcVertex t;
        for (int i = 0; i < 8; ++i) {
            movn(&t.x, v[i], 3);
            t.AddToMesh(mesh);
        }
    }
    {
        static const int tri[12][3] = {{0, 1, 2}, {0, 2, 3}, {5, 4, 7}, {5, 7, 6}, {4, 0, 3}, {4, 3, 7},
                                       {1, 5, 6}, {1, 6, 2}, {4, 5, 1}, {4, 1, 0}, {3, 2, 6}, {3, 6, 7}};
        CcPolygon p;
        for (int i = 0; i < 12; ++i) {
            p.next = nullptr;
            p.uv = nullptr;
            p.paint = nullptr;
            p.a = tri[i][0], p.b = tri[i][1], p.c = tri[i][2];
            p.material = m;
            p.AddToMesh(mesh);
        }
    }
    mesh.SetBuildState(false);
    CcMesh* const added = mesh.AddToWorld(this);
    void* bp = ::operator new(0x20);
    return bp ? static_cast<CcBlueprint*>(cc_blueprint_mesh_ctor3(bp, added, this)) : nullptr;
}
