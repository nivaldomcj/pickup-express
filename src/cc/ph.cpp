// Cc.dll's collision classes, exported with the original names (ph.h);
// arithmetic in ph_impl.h with 80-bit x87 values.
#include "ph.h"

#include "ph_impl.h"
#include "probe.h"

// Functions declared as free thiscall functions under their mangled names:
// GetCurrentRadius so that it can return its unrounded ST(0) as long double,
// all ours (object.cpp, objpoly.cpp, srtnode.cpp).
extern "C" {
int __thiscall cc_portal_type(CcObjPolygon*) __asm__("?GetPortalType@CcObjPolygon@@QAE?AW4CC_PORTALTYPE@@XZ");
CcRoom* __thiscall cc_portal_room(CcObjPolygon*) __asm__("?GetPortalRoom@CcObjPolygon@@QAEPAVCcRoom@@XZ");
bool __thiscall cc_object_visible(CcObjPolygon*) __asm__("?GetObjectVisible@CcObjPolygon@@QAE_NXZ");
pux::cc::Real __thiscall cc_current_radius(char*) __asm__("?GetCurrentRadius@CcObject@@QAEMXZ");
bool __thiscall cc_world_relation(char*) __asm__("?GetWorldRelation@CcSrtNode@@QAE_NXZ");
}

namespace {
struct OrigEnv {
    static int portal_type(CcObjPolygon* p) { return cc_portal_type(p); }
    static CcRoom* portal_room(CcObjPolygon* p) { return cc_portal_room(p); }
    static bool object_visible(CcObjPolygon* p) { return cc_object_visible(p); }
    static void world_relation(char* o) { cc_world_relation(o); }
    static pux::cc::Real current_radius(char* o) { return cc_current_radius(o); }
    // Our pools (below). The original's inlined `new` checks for null; the
    // pools never return it.
    static pux::cc::CollidedPolyList* new_poly_list() {
        return reinterpret_cast<pux::cc::CollidedPolyList*>(new PhCollidedPolyList);
    }
    static pux::cc::CollidedRoom* new_room(CcRoom* r, Ptr32<pux::cc::CollidedRoom>* head) {
        return reinterpret_cast<pux::cc::CollidedRoom*>(
            new PhCollidedRoom(r, *reinterpret_cast<PhCollidedRoom**>(head)));
    }
    static void best_axis(int, bool) {}
    static pux::cc::CollidedPoly* new_poly(pux::cc::CollidedPolyList* l) {
        return reinterpret_cast<pux::cc::CollidedPoly*>(new PhCollidedPoly(reinterpret_cast<PhCollidedPolyList*>(l)));
    }
};
using C = pux::cc::Coll<pux::cc::Real, OrigEnv>;
}  // namespace

// ---- PhLine ---------------------------------------------------------------

PhLine::PhLine() : room(nullptr), follow(true), dynamic(true) { CC_PROBE(LineCtor); }
PhLine& PhLine::operator=(const PhLine& b) {
    CC_PROBE(LineAssign);
    return pux::cc::copy_dwords(*this, b);
}
bool PhLine::GetBspCollision() {
    CC_PROBE(LineBspCollision);
    return C::get_bsp_collision(*this);
}
CcRoom* PhLine::GetPortalBspCollision() {
    CC_PROBE(LinePortalBspCollision);
    return C::get_portal_bsp_collision(*this);
}
bool PhLine::TraceBspNode(CcBspNode* node, float t0, float t1) {
    CC_PROBE(LineTraceBspNode);
    return C::trace(*this, C::node(node), t0, t1);
}

// ---- PhSphere -------------------------------------------------------------

PhSphere::PhSphere() : polys(nullptr), rooms(nullptr), room(nullptr), follow(true), dynamic(true) {
    CC_PROBE(SphereCtor);
}
// Fields are moved as integers (pux::cc::mov32), as the original does; a
// float assignment would go through the x87 and quieten signalling NaNs.
PhSphere::PhSphere(const PhSphere& b) : polys(b.polys), rooms(b.rooms), srt(b.srt), room(b.room) {
    CC_PROBE(SphereCopyCtor);
    pux::cc::mov32(&pen, &b.pen);
    pux::cc::mov96(&dir, &b.dir);
    pux::cc::mov96(&center, &b.center);
    pux::cc::mov32(&radius, &b.radius);
    follow = b.follow;
    dynamic = b.dynamic;
}
// The stores after the deletes are kept with volatile writes: the compiler
// may drop stores into an object whose lifetime ends.
PhSphere::~PhSphere() {
    CC_PROBE(SphereDtor);
    PhSphere* volatile self = this;
    if (polys) pux::cc::vdelete(polys), self->polys = nullptr;
    if (rooms) pux::cc::vdelete(rooms), self->rooms = nullptr;
}
PhSphere& PhSphere::operator=(PhSphere& b) {
    CC_PROBE(SphereAssign);
    polys = nullptr;
    rooms = nullptr;
    pux::cc::mov96(&center, &b.center);
    pux::cc::mov32(&radius, &b.radius);
    room = b.room;
    follow = b.follow;
    dynamic = b.dynamic;
    return *this;
}
bool PhSphere::GetCollision(PhSphere& b) {
    CC_PROBE(SphereSphere);
    return C::sphere_sphere(*this, b);
}
bool PhSphere::GetCollision(CcCoord3d& v0, CcCoord3d& v1, CcCoord3d& v2, CcCoord3d& n) {
    CC_PROBE(SphereTriangle);
    return C::sphere_tri(*this, v0, v1, v2, n);
}
bool PhSphere::GetCollision(PhLine& l) {
    CC_PROBE(SphereLine);
    return C::sphere_line(*this, l);
}
bool PhSphere::GetCollision(PhOBB& b) {
    CC_PROBE(SphereObb);
    return C::sphere_obb(*this, reinterpret_cast<pux::cc::ObbView&>(b));
}
bool PhSphere::GetCollisionAndFree(PhOBB& b, CcCoord3d& v) {
    CC_PROBE(SphereObbFree);
    return C::sphere_obb_free(*this, reinterpret_cast<pux::cc::ObbView&>(b), v);
}
bool PhSphere::GetBspCollision() {
    CC_PROBE(SphereBspCollision);
    return C::sphere_bsp(*this);
}
PhCollidedPolyList* PhSphere::GetPolyList() {
    CC_PROBE(SpherePolyList);
    return ptr_as<PhCollidedPolyList>(polys);
}
bool PhSphere::TraceBspNode(CcBspNode* node) {
    CC_PROBE(SphereTraceBspNode);
    return C::sphere_trace(*this, C::node(node));
}

// ---- PhOBB ----------------------------------------------------------------

namespace {
pux::cc::ObbView& view(PhOBB* b) { return *reinterpret_cast<pux::cc::ObbView*>(b); }
}  // namespace

PhOBB::PhOBB() : polys(nullptr), rooms(nullptr), room(nullptr), follow(true), dynamic(true) { CC_PROBE(ObbCtor); }
PhOBB::PhOBB(const PhOBB& b) : polys(b.polys), rooms(b.rooms), srt(b.srt), room(b.room) {
    CC_PROBE(ObbCopyCtor);
    pux::cc::mov32(&pen, &b.pen);
    pux::cc::mov96(&dir, &b.dir);
    for (int i = 0; i < 11; ++i) pux::cc::mov32(rows + i, b.rows + i);
    pux::cc::mov96(&ext, &b.ext);
    pux::cc::mov96(&center, &b.center);
    follow = b.follow;
    dynamic = b.dynamic;
}
PhOBB::~PhOBB() {
    CC_PROBE(ObbDtor);
    PhOBB* volatile self = this;
    if (polys) pux::cc::vdelete(polys), self->polys = nullptr;
    if (rooms) pux::cc::vdelete(rooms), self->rooms = nullptr;
}
PhOBB& PhOBB::operator=(PhOBB& b) {
    CC_PROBE(ObbAssign);
    polys = nullptr;
    rooms = nullptr;
    dynamic = b.dynamic;
    follow = b.follow;
    pux::cc::mov96(&center, &b.center);
    room = b.room;
    for (int i = 0; i < 11; ++i) pux::cc::mov32(rows + i, b.rows + i);
    pux::cc::mov96(&ext, &b.ext);
    return *this;
}
void PhOBB::ClearPolyList() {
    CC_PROBE(ObbClearPolyList);
    if (polys) pux::cc::vdelete(polys), polys = nullptr;
}
bool PhOBB::GetBspCollision() {
    CC_PROBE(ObbBspCollision);
    return C::obb_bsp(view(this));
}
bool PhOBB::GetCollision(PhLine& l, bool clip) {
    CC_PROBE(ObbLine);
    return C::obb_line(view(this), l, clip);
}
bool PhOBB::GetCollision(PhOBB& b) {
    CC_PROBE(ObbObb);
    return C::obb_obb(view(this), view(&b));
}
bool PhOBB::GetRoughCollision(PhOBB& b) {
    CC_PROBE(ObbRough);
    return C::obb_rough(view(this), view(&b));
}
bool PhOBB::GetCollisionAndFree(PhOBB& b, CcCoord3d& v) {
    CC_PROBE(ObbObbFree);
    return C::obb_obb_free(view(this), view(&b), v);
}
PhCollidedPolyList* PhOBB::GetPolyList() {
    CC_PROBE(ObbPolyList);
    return ptr_as<PhCollidedPolyList>(polys);
}
bool PhOBB::TraceBspNode(CcBspNode* node) {
    CC_PROBE(ObbTraceBspNode);
    return C::obb_trace(view(this), C::node(node));
}

// ---- PhCollidedPolyList, PhCollidedPoly, PhCollidedRoom -------------------

// Placement new (no <new> without a CRT).
inline void* operator new(decltype(sizeof 0), void* p) noexcept { return p; }

namespace {
// The original's pools: static arrays of the objects (constructed at load,
// destroyed at exit), each class's operator new a bump allocator over its
// array. Same order as the original's .bss (polys 0x10120698, lists
// 0x10166698, rooms 0x10166f98, counters 0x10167198), so that an overflow
// (there is no bounds check) runs into the same neighbour.
struct Pools {
    alignas(4) unsigned char poly[2048][0x8c];
    unsigned char list[32][0x48];
    unsigned char room[32][0x10];
    // live objects, slots in use below the top, high-water mark (never read)
    int list_live, list_top, list_max;
    int poly_live, poly_top, poly_max;
    int room_live, room_top, room_max;
};
Pools g_pools;
// The tops (the original's .data 0x100583dc, 0x100583e0, 0x100583e4).
unsigned char* g_list_next = g_pools.list[0];
unsigned char* g_poly_next = g_pools.poly[0];
unsigned char* g_room_next = g_pools.room[0];

// operator new: one more live object, the next slot. operator delete: one
// less; at zero the pool starts over, else the slot is reclaimed only if it
// is the top one.
inline void* pool_new(unsigned char*& next, unsigned size, int& live, int& top, int& max) {
    ++live;
    if (++top > max) max = top;
    unsigned char* p = next;
    next += size;
    return p;
}
inline void pool_delete(void* p, unsigned char*& next, unsigned char* base, unsigned size, int& live, int& top) {
    if (--live == 0) {
        next = base;
        top = 0;
        return;
    }
    if (p == next - size) next -= size, --top;
}

// 0x1002cd90 Unlink, also inlined in the destructor and SetPolyList. The
// stores are volatile: in the destructor the compiler could drop them.
inline void unlink(PhCollidedPoly* p) {
    PhCollidedPoly* volatile self = p;
    if (!p->list) return;
    if (p->next) p->next->prev = p->prev;
    if (p->prev) p->prev->next = p->next;
    else p->list->head = p->next;
    --p->list->count;
    self->list = nullptr;
    self->next = nullptr;
    self->prev = nullptr;
}

// Dword copies (floats moved as integers, as the original does).
inline void copy_words(void* dst, const void* src, unsigned from, unsigned to) {
    for (unsigned o = from; o < to; o += 4) pux::cc::mov32(static_cast<char*>(dst) + o, static_cast<const char*>(src) + o);
}
}  // namespace

void pux::cc::pools_init() {  // 0x1002c8e0, 0x1002ca20, 0x10034b80 (in that order)
    for (auto& s : g_pools.list) ::new (s) PhCollidedPolyList;
    for (auto& s : g_pools.poly) ::new (s) PhCollidedPoly;
    for (auto& s : g_pools.room) ::new (s) PhCollidedRoom;
    // Not calls from the game: the probe counts start after these.
    namespace pr = pux::cc::probe;
    const pr::Id ids[] = {pr::PolyListCtor, pr::PolyCtor, pr::RoomCtor};
    for (pr::Id id : ids)
        for (unsigned& n : pr::g_calls[id]) n = 0;
}
void pux::cc::pools_exit() {  // the atexit destructors in reverse: 0x10034bb0, 0x1002ca60, 0x1002c910
    for (int i = 31; i >= 0; --i) reinterpret_cast<PhCollidedRoom*>(g_pools.room[i])->PhCollidedRoom::~PhCollidedRoom();
    for (int i = 2047; i >= 0; --i) reinterpret_cast<PhCollidedPoly*>(g_pools.poly[i])->PhCollidedPoly::~PhCollidedPoly();
    for (int i = 31; i >= 0; --i)
        reinterpret_cast<PhCollidedPolyList*>(g_pools.list[i])->PhCollidedPolyList::~PhCollidedPolyList();
}

PhCollidedPolyList::PhCollidedPolyList() : head(nullptr), count(0) { CC_PROBE(PolyListCtor); }
PhCollidedPolyList::PhCollidedPolyList(const PhCollidedPolyList& b) {
    CC_PROBE(PolyListCopyCtor);
    copy_words(this, &b, 4 + pux::cc::kVptrExtra, 0x48 + pux::cc::kVptrExtra);
}
PhCollidedPolyList::~PhCollidedPolyList() {
    CC_PROBE(PolyListDtor);
    PhCollidedPolyList* volatile self = this;
    while (self->head) pux::cc::vdelete(self->head);
}
PhCollidedPolyList& PhCollidedPolyList::operator=(const PhCollidedPolyList& b) {
    CC_PROBE(PolyListAssign);
    copy_words(this, &b, 4 + pux::cc::kVptrExtra, 0x48 + pux::cc::kVptrExtra);
    return *this;
}
void* PhCollidedPolyList::operator new(decltype(sizeof 0)) {
    CC_PROBE(PolyListNew);
    return pool_new(g_list_next, 0x48, g_pools.list_live, g_pools.list_top, g_pools.list_max);
}
void PhCollidedPolyList::operator delete(void* p) {
    CC_PROBE(PolyListDelete);
    pool_delete(p, g_list_next, g_pools.list[0], 0x48, g_pools.list_live, g_pools.list_top);
}
PhCollidedPoly* PhCollidedPolyList::GetNextPoly(PhCollidedPoly* p) {
    CC_PROBE(PolyListNextPoly);
    return p ? p->next : head;
}
CcCoord3d PhCollidedPolyList::GetAvgNormal() {
    CC_PROBE(PolyListAvgNormal);
    return C::avg_normal(*reinterpret_cast<pux::cc::CollidedPolyList*>(this));
}
bool PhCollidedPolyList::GetCollision(CcCoord3d& a, CcCoord3d& b) {
    CC_PROBE(PolyListSegment);
    return C::list_segment(*reinterpret_cast<pux::cc::CollidedPolyList*>(this), a, b);
}
int PhCollidedPolyList::GetCollision(PhOBB& b, bool all) {
    CC_PROBE(PolyListObb);
    return C::list_obb(*reinterpret_cast<pux::cc::CollidedPolyList*>(this), view(&b), all);
}
int PhCollidedPolyList::GetCollisionAndFree(PhOBB& b, bool all, CcCoord3d& v) {
    CC_PROBE(PolyListObbFree);
    return C::list_free(*reinterpret_cast<pux::cc::CollidedPolyList*>(this), view(&b), all, v);
}
int PhCollidedPolyList::GetCollisionAndBestFree(PhOBB& b) {
    CC_PROBE(PolyListBestFree);
    return C::list_best_free(*reinterpret_cast<pux::cc::CollidedPolyList*>(this), view(&b));
}
int PhCollidedPolyList::GetPlaneCollisionAndFree(PhOBB& b, CcCoord3d& v) {
    CC_PROBE(PolyListPlaneFree);
    return C::list_plane_free(*reinterpret_cast<pux::cc::CollidedPolyList*>(this), view(&b), v);
}

PhCollidedPoly::PhCollidedPoly() : next(nullptr), prev(nullptr), list(nullptr), poly(nullptr) {
    CC_PROBE(PolyCtor);
    reinterpret_cast<pux::cc::CollidedPoly*>(this)->unknown_88 = 0;
}
PhCollidedPoly::PhCollidedPoly(PhCollidedPolyList* l) : next(l->head), prev(nullptr), list(l), poly(nullptr) {
    CC_PROBE(PolyCtorList);
    if (next) next->prev = this;
    list->head = this;
    ++list->count;
    reinterpret_cast<pux::cc::CollidedPoly*>(this)->unknown_88 = 0;
}
// Everything after the vftable, the links too; +0x81..+0x83 (padding after
// the byte at +0x80) are not copied.
PhCollidedPoly::PhCollidedPoly(const PhCollidedPoly& b) {
    CC_PROBE(PolyCopyCtor);
    copy_words(this, &b, 4 + pux::cc::kVptrExtra, 0x80 + pux::cc::kVptrExtra);
    reinterpret_cast<char*>(this)[0x80] = reinterpret_cast<const char*>(&b)[0x80];
    copy_words(this, &b, 0x84 + pux::cc::kVptrExtra, 0x8c + pux::cc::kVptrExtra);
}
PhCollidedPoly::~PhCollidedPoly() {
    CC_PROBE(PolyDtor);
    unlink(this);
}
// The links stay; +0x10..+0x88 as in the copy constructor.
PhCollidedPoly& PhCollidedPoly::operator=(const PhCollidedPoly& b) {
    CC_PROBE(PolyAssign);
    copy_words(this, &b, 0x10 + pux::cc::kVptrExtra, 0x80 + pux::cc::kVptrExtra);
    reinterpret_cast<char*>(this)[0x80] = reinterpret_cast<const char*>(&b)[0x80];
    copy_words(this, &b, 0x84 + pux::cc::kVptrExtra, 0x8c + pux::cc::kVptrExtra);
    return *this;
}
void* PhCollidedPoly::operator new(decltype(sizeof 0)) {
    CC_PROBE(PolyNew);
    return pool_new(g_poly_next, 0x8c, g_pools.poly_live, g_pools.poly_top, g_pools.poly_max);
}
void PhCollidedPoly::operator delete(void* p) {
    CC_PROBE(PolyDelete);
    pool_delete(p, g_poly_next, g_pools.poly[0], 0x8c, g_pools.poly_live, g_pools.poly_top);
}
PhCollidedPoly* PhCollidedPoly::GetNext() {
    CC_PROBE(PolyNext);
    return next;
}
void PhCollidedPoly::SetPolyList(PhCollidedPolyList* l) {
    CC_PROBE(PolySetList);
    unlink(this);
    prev = nullptr;
    list = l;
    next = l->head;
    if (next) next->prev = this;
    list->head = this;
    ++list->count;
}
void PhCollidedPoly::Unlink() {
    CC_PROBE(PolyUnlink);
    unlink(this);
}

PhCollidedRoom::PhCollidedRoom() : next(nullptr), room(nullptr), processed(false) { CC_PROBE(RoomCtor); }
PhCollidedRoom::PhCollidedRoom(CcRoom* r, PhCollidedRoom*& head) : next(head), room(r), processed(false) {
    CC_PROBE(RoomCtorList);
    head = this;
}
PhCollidedRoom::PhCollidedRoom(const PhCollidedRoom& b) : next(b.next), room(b.room), processed(b.processed) {
    CC_PROBE(RoomCopyCtor);
}
PhCollidedRoom::~PhCollidedRoom() {
    CC_PROBE(RoomDtor);
    PhCollidedRoom* volatile self = this;
    if (next) pux::cc::vdelete(next);
    self->next = nullptr;
}
PhCollidedRoom& PhCollidedRoom::operator=(const PhCollidedRoom& b) {
    CC_PROBE(RoomAssign);
    next = b.next;
    room = b.room;
    processed = b.processed;
    return *this;
}
void* PhCollidedRoom::operator new(decltype(sizeof 0)) {
    CC_PROBE(RoomNew);
    return pool_new(g_room_next, 0x10, g_pools.room_live, g_pools.room_top, g_pools.room_max);
}
void PhCollidedRoom::operator delete(void* p) {
    CC_PROBE(RoomDelete);
    pool_delete(p, g_room_next, g_pools.room[0], 0x10, g_pools.room_live, g_pools.room_top);
}
PhCollidedRoom* PhCollidedRoom::GetRoomFromList(CcRoom* r) {
    CC_PROBE(RoomFromList);
    PhCollidedRoom* e = this;
    while (e && e->room != r) e = e->next;
    return e;
}
PhCollidedRoom* PhCollidedRoom::GetUnprocessedRoom() {
    CC_PROBE(RoomUnprocessed);
    PhCollidedRoom* e = this;
    while (e && e->processed) e = e->next;
    return e;
}
