// The bases of the game's objects, ported from the assembly: Entity
// (0x431170), Task (0x42be80) and PhysicsBody (0x411420), and the physics
// body's virtual slots (docs/game/pickup-exe.md, "Entities, tasks & physics
// bodies", "Slot layout of the task family"). objects.h has the Entity and
// Task fields.
//
// PhysicsBody (vtable 0x43c80c, 20 slots; abstract: allocated only as a
// Vehicle 0x1250, PackageBody 0x120 or AnimatedProp 0x100), a Task with:
//   +0x58 next  +0x5c prev (the town's body list +0x188)  +0x60 the town
//   (game +0x12c8 when built)  +0x64 (byte) 1 (collidable?)
//   +0x68 PhOBB (0x6c bytes): its rows (+0x88, a CcMatrixRot) are the
//         body's rotation, its half extents (+0xb4) 1, 1, 1, its centre and
//         room (+0xc0, +0xcc: a CcPosition) the body's position
//   +0xd0, +0xd1 the box's follow / dynamic flags  +0xd4 velocity
//   +0xe0 (float) mass
// The ctor makes it a fixed-step task of 1000 ticks (100 Hz), its next run
// aligned down to a multiple of 1000.
//
// A spawn (0x48 bytes, Spawn below) places a body: position and room,
// rotation, velocity (slot 5, the ctor; the game's spawn code 0x41cd80).
//
// Native builds: Cc.dll's PhOBB / PhSphere have an 8-byte vtable pointer, so
// the box at +0x68 stays raw bytes and the queries get a PhOBB loaded from
// them (BodyObb); the slots that return a PhOBB / PhSphere construct it in
// the caller's storage. The vtables are our arrays (entity.cpp); in the
// substitution build the original's.
#pragma once

#include "cc/ccphys.h"
#include "cc/ph.h"
#include "cc/srtnode.h"
#include "game/fpu.h"
#include "game/objects.h"
#include "game/pending.h"

#ifndef PUX_SUBST
#include <new>
#endif

namespace pux::pue1::game {

namespace entity {
constexpr unsigned kNext = 0x04, kPrev = 0x08, kId = 0x0c, kGame = 0x10;
}
namespace body {
constexpr unsigned kNext = 0x58, kPrev = 0x5c, kTown = 0x60, kCollide = 0x64, kObb = 0x68, kRot = 0x88, kExt = 0xb4, kPos = 0xc0,
                   kRoom = 0xcc, kVel = 0xd4, kMass = 0xe0;
constexpr unsigned kTownBodies = 0x188, kTownWorld = 0x15c;  // town fields
constexpr unsigned kGameTown = 0x12bc;                      // game: the current town
}  // namespace body

// The spawn record slot 5 and the ctor read (and 0x430140 writes).
struct Spawn {
    CcPosition pos;   // +0x00 (room at +0x0c)
    CcMatrixRot rot;  // +0x10
    CcCoord3d vel;    // +0x3c
};
static_assert(sizeof(Spawn) == 0x48);

// ---- vtables ---------------------------------------------------------------
namespace vt {
#ifdef PUX_SUBST
inline void* const* at_addr(u32 a) { return reinterpret_cast<void* const*>(a); }
inline void* const* entity() { return at_addr(0x43cb70); }
inline void* const* task() { return at_addr(0x43cb04); }
inline void* const* body() { return at_addr(0x43c80c); }
#else
extern void* const kEntity[2];
extern void* const kTask[3];
extern void* const kBody[20];
inline void* const* entity() { return kEntity; }
inline void* const* task() { return kTask; }
inline void* const* body() { return kBody; }
#endif
}  // namespace vt

// ---- shared virtuals ---------------------------------------------------------
inline void PUX_THISCALL nop_0x411560(void*) {}                // ret
inline void PUX_THISCALL nop_0x411930(void*, u32) {}           // ret 4
inline void PUX_THISCALL nop_0x411920(void*, u32, u32) {}      // ret 8
inline void* PUX_THISCALL ret0_0x4116b0(void*) { return nullptr; }  // xor eax, eax
inline void* PUX_THISCALL ret_this_0x42acf0(void* o) { return o; }  // mov eax, ecx (AI area; used by HumanPlayer's vtable)

// ---- Entity ------------------------------------------------------------------

// 0x431170 (game, id): pushed at the head of the game's object list +0x123c;
// the id given, or (0) the game's counter +0x1268, which then counts down.
inline void* entity_ctor(void* o, Game* g, u32 id) {
    set_vtable(o, vt::entity());
    set_ptr(o, entity::kGame, g);
    const u32 head = at<u32>(g, game::kObjects);
    at<u32>(o, entity::kNext) = head;
    if (head) set_ptr(ptr<u8>(o, entity::kNext), entity::kPrev, o);
    set_ptr(ptr<u8>(o, entity::kGame), game::kObjects, o);
    at<u32>(o, entity::kPrev) = 0;
    at<u32>(o, entity::kId) = id;
    if (id == 0) {
        u8* gg = ptr<u8>(o, entity::kGame);
        at<u32>(o, entity::kId) = at<u32>(gg, game::kNextId);
        at<u32>(gg, game::kNextId) = at<u32>(gg, game::kNextId) - 1;
    }
    return o;
}

// The unlink both destructors share (0x431220, inlined in 0x4311d0).
inline void entity_unlink(void* o) {
    set_vtable(o, vt::entity());
    if (u8* n = ptr<u8>(o, entity::kNext)) at<u32>(n, entity::kPrev) = at<u32>(o, entity::kPrev);
    if (u8* p = ptr<u8>(o, entity::kPrev))
        at<u32>(p, entity::kNext) = at<u32>(o, entity::kNext);
    else
        at<u32>(ptr<u8>(o, entity::kGame), game::kObjects) = at<u32>(o, entity::kNext);
}
// 0x431220: the destructor body.
inline void entity_dtor(void* o) { entity_unlink(o); }
// 0x4311d0 (slot 0): scalar deleting destructor.
inline void* PUX_THISCALL entity_vdelete(void* o, int flags) {
    entity_unlink(o);
    if (flags & 1) ::operator delete(o);
    return o;
}

// ---- Task --------------------------------------------------------------------

// 0x42be80 (game, id): an Entity at the head of the game's task list
// +0x122c; variable step (+0x1c 0), period 100,000 ticks (1 s), start and
// next run = game time, the game's seconds at +0x4c.
inline void* task_ctor(void* o, Game* g, u32 id) {
    entity_ctor(o, g, id);
    u8* gg = ptr<u8>(o, entity::kGame);
    set_vtable(o, vt::task());
    const u32 head = at<u32>(gg, game::kTasks);
    at<u32>(o, task::kNext) = head;
    if (head) set_ptr(ptr<u8>(o, task::kNext), task::kPrev, o);
    set_ptr(ptr<u8>(o, entity::kGame), game::kTasks, o);
    gg = ptr<u8>(o, entity::kGame);
    at<u32>(o, task::kPrev) = 0;
    at<u32>(o, task::kType) = 0;
    at<u8>(o, task::kRemove) = 0;
    at<u32>(o, task::kPeriod) = 100000;
    at<u32>(o, task::kPeriod + 4) = 0;
    at<u32>(o, task::kStart) = at<u32>(gg, 0x10e0);  // game time (i64), as two dwords
    at<u32>(o, task::kStart + 4) = at<u32>(gg, 0x10e4);
    at<u32>(o, task::kNextRun) = at<u32>(gg, 0x10e0);
    at<u32>(o, task::kNextRun + 4) = at<u32>(gg, 0x10e4);
    at<u32>(o, task::kLastDelta) = 0;
    at<u32>(o, task::kLastDelta + 4) = 0;
    at<u32>(o, task::kSinceStart) = 0;
    at<u32>(o, task::kDelta) = 0;
    at<u32>(o, task::kGameTime) = at<u32>(gg, 0x10f0);  // the game's seconds (float), copied
    return o;
}

// Out of the task list (0x42bf60; inlined in 0x42bf10).
inline void task_unlink(void* o) {
    set_vtable(o, vt::task());
    if (u8* n = ptr<u8>(o, task::kNext)) at<u32>(n, task::kPrev) = at<u32>(o, task::kPrev);
    if (u8* p = ptr<u8>(o, task::kPrev))
        at<u32>(p, task::kNext) = at<u32>(o, task::kNext);
    else
        at<u32>(ptr<u8>(o, entity::kGame), game::kTasks) = at<u32>(o, task::kNext);
}
// 0x42bf60: the destructor body (then the Entity's, a tail jump).
inline void task_dtor(void* o) {
    task_unlink(o);
    entity_dtor(o);
}
// 0x42bf10 (slot 0): scalar deleting destructor.
inline void* PUX_THISCALL task_vdelete(void* o, int flags) {
    task_unlink(o);
    entity_dtor(o);
    if (flags & 1) ::operator delete(o);
    return o;
}

// ---- the box at +0x68 --------------------------------------------------------

namespace detail {
#ifdef PUX_SUBST
// Cc.dll through Pickup.exe's import slots, as the original calls them:
// PhOBB::PhOBB 0x43c1d0, PhOBB::~PhOBB 0x43c1b0 (PUE1; 10.4.1's data map had paired it
// with 0x43c280, CcCamera::RenderLine: a crash when a package was freed); the vftables' addresses
// are in the data slots 0x43c1d4 (PhOBB) and 0x43c0d0 (PhSphere).
inline void obb_construct(void* p) { (**reinterpret_cast<void(PUX_THISCALL**)(void*)>(0x43c1d0))(p); }
inline void obb_destroy(void* p) { (**reinterpret_cast<void(PUX_THISCALL**)(void*)>(0x43c1b0))(p); }
#else
// The raw box as PhOBB() leaves it: lists and room 0, follow, dynamic 1 (no
// 32-bit vtable word natively: 0).
inline void obb_construct(void* p) {
    at<u32>(p, 0x00) = 0;
    at<u32>(p, 0x04) = 0;
    at<u32>(p, 0x08) = 0;
    at<u32>(p, 0x64) = 0;
    at<u8>(p, 0x68) = 1;
    at<u8>(p, 0x69) = 1;
}
// ~PhOBB: deletes the poly list, then the room list.
inline void obb_destroy(void* p) {
    if (void* l = ptr<void>(p, 0x04)) pux::cc::vdelete(l), at<u32>(p, 0x04) = 0;
    if (void* l = ptr<void>(p, 0x08)) pux::cc::vdelete(l), at<u32>(p, 0x08) = 0;
}
// The raw box's fields +0x0c..+0x69 into a native PhOBB (past its vtable
// pointer); with `lists`, the list words too (a shallow copy).
inline void obb_load(const void* raw, PhOBB& o, bool lists) {
    const u8* s = static_cast<const u8*>(raw);
    u8* d = reinterpret_cast<u8*>(&o) + pux::cc::kVptrExtra;
    for (unsigned i = lists ? 4 : 0xc; i < 0x6a; ++i) d[i] = s[i];
}
#endif
}  // namespace detail

// The body's box as a PhOBB for Cc.dll's queries. 32-bit: the object at +0x68
// itself. Native: a PhOBB loaded from the raw bytes at each get() (the
// queries only read it; its lists stay 0).
struct BodyObb {
    void* b;
    explicit BodyObb(void* body) : b(body) {}
#ifdef PUX_SUBST
    PhOBB& get() { return *reinterpret_cast<PhOBB*>(&at<u8>(b, body::kObb)); }
#else
    PhOBB tmp;
    PhOBB& get() {
        detail::obb_load(&at<u8>(b, body::kObb), tmp, false);
        return tmp;
    }
#endif
};

// ---- PhysicsBody -------------------------------------------------------------

// 0x411780 (slot 5, spawn): position and room, rotation (11 dwords) and
// velocity from the spawn; nothing without one.
inline void PUX_THISCALL body_place(void* b, const Spawn* s) {
    if (!s) return;
    const u8* p = reinterpret_cast<const u8*>(s);
    for (unsigned i = 0; i < 0x10; i += 4) at<u32>(b, body::kPos + i) = *reinterpret_cast<const u32*>(p + i);
    for (unsigned i = 0; i < 0x2c; i += 4) at<u32>(b, body::kRot + i) = *reinterpret_cast<const u32*>(p + 0x10 + i);
    for (unsigned i = 0; i < 0xc; i += 4) at<u32>(b, body::kVel + i) = *reinterpret_cast<const u32*>(p + 0x3c + i);
}

// 0x411420 (game, id, spawn or 0): a Task, the box constructed, linked at
// the head of the town's body list (town = game +0x12c8, kept at +0x60),
// fixed step of 1000 ticks with the next run aligned down (_allrem), +0x64
// = 1; position 0 in the town's world (+0xcc: the world is a room), the
// rotation reset, extents 1, velocity and mass 0; then the spawn's position,
// rotation and velocity (0x411780 inlined).
inline void* body_ctor(void* b, Game* g, u32 id, const Spawn* s) {
    task_ctor(b, g, id);
    detail::obb_construct(&at<u8>(b, body::kObb));
    u8* gg = ptr<u8>(b, entity::kGame);
    set_vtable(b, vt::body());
    u8* town = ptr<u8>(gg, body::kGameTown);
    set_ptr(b, body::kTown, town);
    const u32 head = at<u32>(town, body::kTownBodies);
    at<u32>(b, body::kNext) = head;
    if (head) set_ptr(ptr<u8>(b, body::kNext), body::kPrev, b);
    set_ptr(ptr<u8>(b, body::kTown), body::kTownBodies, b);
    at<u32>(b, body::kPrev) = 0;
    at<u32>(b, task::kType) = 1;
    at<i64>(b, task::kPeriod) = 1000;
    const i64 next = at<i64>(b, task::kNextRun);
    at<i64>(b, task::kNextRun) = next - next % 1000;  // _allrem: the remainder truncated toward zero
    at<u8>(b, body::kCollide) = 1;
    at<u32>(b, body::kPos + 0) = 0;
    at<u32>(b, body::kPos + 4) = 0;
    at<u32>(b, body::kPos + 8) = 0;
    at<u32>(b, body::kRoom) = at<u32>(ptr<u8>(b, body::kTown), body::kTownWorld);
    at<CcMatrixRot>(b, body::kRot).Reset();
    at<u32>(b, body::kExt + 0) = 0x3f800000;  // 1.0f (an immediate)
    at<u32>(b, body::kExt + 4) = 0x3f800000;
    at<u32>(b, body::kExt + 8) = 0x3f800000;
    at<u32>(b, body::kVel + 0) = 0;
    at<u32>(b, body::kVel + 4) = 0;
    at<u32>(b, body::kVel + 8) = 0;
    at<u32>(b, body::kMass) = 0;
    body_place(b, s);
    return b;
}

// Out of the town's body list and the box destroyed (0x411720's and
// 0x4116c0's shared part).
inline void body_unlink(void* b) {
    set_vtable(b, vt::body());
    if (u8* n = ptr<u8>(b, body::kNext)) at<u32>(n, body::kPrev) = at<u32>(b, body::kPrev);
    if (u8* p = ptr<u8>(b, body::kPrev))
        at<u32>(p, body::kNext) = at<u32>(b, body::kNext);
    else
        at<u32>(ptr<u8>(b, body::kTown), body::kTownBodies) = at<u32>(b, body::kNext);
    detail::obb_destroy(&at<u8>(b, body::kObb));
}
// 0x411720: the destructor body (then the Task's, a tail jump).
inline void body_dtor(void* b) {
    body_unlink(b);
    task_dtor(b);
}
// 0x4116c0 (slot 0): scalar deleting destructor.
inline void* PUX_THISCALL body_vdelete(void* b, int flags) {
    body_unlink(b);
    task_dtor(b);
    if (flags & 1) ::operator delete(b);
    return b;
}

// 0x411570 (slot 6): the position and room (+0xc0, 4 dwords) into *out.
inline CcPosition* PUX_THISCALL body_position(void* b, CcPosition* out) {
    u32* d = reinterpret_cast<u32*>(out);
    for (unsigned i = 0; i < 4; ++i) d[i] = at<u32>(b, body::kPos + 4 * i);
    return out;
}
// 0x4115a0 (slot 7): the position itself.
inline CcPosition* PUX_THISCALL body_position_ref(void* b) { return &at<CcPosition>(b, body::kPos); }
// 0x4115b0 (slot 8): the rotation (+0x88, 11 dwords) into *out.
inline CcMatrixRot* PUX_THISCALL body_rotation(void* b, CcMatrixRot* out) {
    u32* d = reinterpret_cast<u32*>(out);
    for (unsigned i = 0; i < 11; ++i) d[i] = at<u32>(b, body::kRot + 4 * i);
    return out;
}

// 0x4115d0 (slot 9): a copy of the box into *out (uninitialised storage):
// PhOBB's copy constructor inlined, the lists copied too (shallow), then
// PhOBB's vftable. (The original first copies one byte of the poly-list
// word, then the whole word.)
inline PhOBB* PUX_THISCALL body_obb_copy(void* b, PhOBB* out) {
    const u8* s = &at<u8>(b, body::kObb);
#ifdef PUX_SUBST
    u8* d = reinterpret_cast<u8*>(out);
    for (unsigned i = 4; i < 0x68; i += 4) *reinterpret_cast<u32*>(d + i) = *reinterpret_cast<const u32*>(s + i);
    d[0x68] = s[0x68];
    d[0x69] = s[0x69];
    at<u32>(out, 0) = *reinterpret_cast<const u32*>(0x43c1d4);  // PhOBB::`vftable'
#else
    PhOBB tmp;
    detail::obb_load(s, tmp, true);
    ::new (static_cast<void*>(out)) PhOBB(tmp);
    tmp.polys = nullptr;  // the lists belong to the body
    tmp.rooms = nullptr;
#endif
    return out;
}

// 0x4117e0 (slot 10): the bounding sphere into *out: a PhSphere built
// (lists 0, follow and dynamic 1), its centre and room the body's, its
// radius |extents| = sqrt((x x + y y) + z z), copied into *out (PhSphere's
// copy constructor inlined, then its vftable), the local one destroyed.
template <class X>
PhSphere* PUX_THISCALL body_sphere(void* b, PhSphere* out) {
    using Fp = pux::cc::Fpu<X>;
    PhSphere s;
    const X ex = at<float>(b, body::kExt + 0), ey = at<float>(b, body::kExt + 4), ez = at<float>(b, body::kExt + 8);
    const X r = Fp::sqrt((ex * ex + ey * ey) + ez * ez);
    for (unsigned i = 0; i < 3; ++i) at<u32>(&s.center, 4 * i) = at<u32>(b, body::kPos + 4 * i);
    at<u32>(&s.room, 0) = at<u32>(b, body::kRoom);
    s.radius = F(r);
#ifdef PUX_SUBST
    u8* d = reinterpret_cast<u8*>(out);
    const u8* src = reinterpret_cast<const u8*>(&s);
    for (unsigned i = 4; i < 0x34; i += 4) *reinterpret_cast<u32*>(d + i) = *reinterpret_cast<const u32*>(src + i);
    d[0x34] = src[0x34];
    d[0x35] = src[0x35];
    at<u32>(out, 0) = *reinterpret_cast<const u32*>(0x43c0d0);  // PhSphere::`vftable'
#else
    ::new (static_cast<void*>(out)) PhSphere(s);
#endif
    return out;
}

// 0x411670 (slot 11): the velocity (+0xd4) into *out.
inline CcCoord3d* PUX_THISCALL body_velocity(void* b, CcCoord3d* out) {
    u32* d = reinterpret_cast<u32*>(out);
    for (unsigned i = 0; i < 3; ++i) d[i] = at<u32>(b, body::kVel + 4 * i);
    return out;
}
// 0x4116a0 (slot 12): the mass (fld dword: in ST(0), exact).
inline float PUX_THISCALL body_mass(void* b) { return at<float>(b, body::kMass); }

// 0x411940 (slot 16, the polygons the box touched): the world contact
// response of a plain body. While the list is not empty: the deepest polygon
// (GetCollisionAndBestFree; stop without one or without poly_max), the box
// moved out of it, -free_max x dir_max clipped by the constraint's planes so
// far (AttemptMove), the plane -dir_max added, the polygon deleted, the box
// tested again (GetCollision(box, true); stop if clear). Then the position
// is set back to where it was and moved to the box's new centre through the
// portals (SetPosAndTracePortals).
template <class X>
void PUX_THISCALL body_contact(void* b, PhCollidedPolyList* polys) {
    using Fp = pux::cc::Fpu<X>;
    CcCoord3d& c = at<CcCoord3d>(b, body::kPos);
    const CcCoord3d start = c;
    CcConstraint con;
    auto& L = *reinterpret_cast<pux::cc::CollidedPolyList*>(polys);
    BodyObb box(b);
    if (L.count != 0) {
        do {
            if (polys->GetCollisionAndBestFree(box.get()) == 0) break;
            if (!L.poly_max) break;
            const X m = Fp::neg(X(L.free_max));
            CcCoord3d a;
            a.x = F(m * L.dir_max.x);
            a.y = F(m * L.dir_max.y);
            a.z = F(m * L.dir_max.z);
            const CcCoord3d d = con.AttemptMove(a);
            c.x = F(X(c.x) + d.x);
            c.y = F(X(d.y) + c.y);
            c.z = F(X(d.z) + c.z);
            CcCoord3d n;
            n.x = F(Fp::neg(X(L.dir_max.x)));
            n.y = F(Fp::neg(X(L.dir_max.y)));
            n.z = F(Fp::neg(X(L.dir_max.z)));
            con.AddPlane(n);
            if (L.poly_max) pux::cc::vdelete(pux::cc::ptr_as<PhCollidedPoly>(L.poly_max));
            if (polys->GetCollision(box.get(), true) == 0) break;
        } while (L.count != 0);
    }
    CcCoord3d target = c;
    CcCoord3d from = start;
    CcPosition& pos = at<CcPosition>(b, body::kPos);
    pos = from;
    pos.SetPosAndTracePortals(target, 0.0f);
}  // ~CcConstraint

// 0x4118c0 (slot 18, a vector): moved by it through the portals: position +
// v (each sum rounded to float), SetPosAndTracePortals(p, 0).
template <class X>
void PUX_THISCALL body_move(void* b, const CcCoord3d* v) {
    const CcCoord3d& c = at<CcCoord3d>(b, body::kPos);
    CcCoord3d p;
    p.x = F(X(c.x) + v->x);
    p.y = F(X(c.y) + v->y);
    p.z = F(X(c.z) + v->z);
    at<CcPosition>(b, body::kPos).SetPosAndTracePortals(p, 0.0f);
}

}  // namespace pux::pue1::game
