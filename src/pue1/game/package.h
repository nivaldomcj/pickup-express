// Packages and delivery (docs/game/pickup-exe.md "Packages & delivery"): the
// pickup/drop choice of a package type (0x429cc0..0x429ff0), a new package for
// Delivery Express (0x4066a0), the PackageBody class (0x42a100..0x42ab80) and
// the AnimatedProp class (0x42ac20..0x42af80), ported from the assembly.
// Callees of other areas not ported yet: src/game/pending/package.def.
//
// PackageBody (0x120 bytes, vtable 0x43ca40; a PhysicsBody 0x411420, which
// sets +0x10 game, +0x48 seconds since start, +0x50 dt, +0x60 the level (game
// +0x12c8), +0x64 collidable, +0x88 rotation (CcMatrixRot), +0xb4 half
// extents, +0xc0 CcPosition (position, room +0xcc), +0xd4 velocity):
//   +0xe8 / +0xec  next / previous in the level's package list (level +0x18c)
//   +0xf0 / +0xf4  next / previous in the carrier's list (car +0xfc; car +0xf8
//                  counts them)
//   +0xf8  the car carrying it, or 0     +0xfc  i32 reward: the pickup-drop
//          distance rounded down to tens, at least 10
//   +0x100 f32 time picked up (+0x48), FLT_MAX when not carried
//   +0x104 f32 time delivered (+0x48 - 0.001), FLT_MAX before
//   +0x108 pickup point   +0x10c drop point   +0x110 u8 on the ground
//   +0x114 the PackageType (+0x0c game, +0x11 u8 special, +0x14 name,
//          +0x28 CcBlueprint)   +0x118 the model (CcNamedSrtNode)
// Its slots: 0 0x42a2a0, 1 message 0x42a970, 2 update 0x42a380, 3 visual
// 0x42a820, 14 (+0x38, "is a package") 0x42acf0 returns this; the rest the
// PhysicsBody's.
//
// AnimatedProp (0x100 bytes, vtable 0x43ca9c; the boost item of the car's
// on-collide 0x437b40: slot 15, +0x3c, returns this):
//   +0xe8 / +0xec  next / previous in the level's list (level +0x194)
//   +0xf0 0  +0xf4 u8 available (0 at construction)  +0xf5 u8 on the ground
//   +0xf8 its type (+0x28 CcBlueprint)  +0xfc the model (hidden at construction)
//
// Game messages: +0x08 type, +0x0c size, +0x10 / +0x14 the payload (0x40fb80
// sets the header). 0x15: picked up by the car whose id is +0x10; 0x16:
// delivered, the reward +0x14 to the carrier's driver; 0x14 (0x78 bytes): a new
// package (id, type name, pickup and drop names, reward).
#pragma once

#include "cc/ccmath_impl.h"
#include "cc/loaded.h"
#include "cc/ph.h"
#include "cc/srtnode.h"
#include "game/crt.h"
#include "game/exe.h"
#include "game/fpu.h"
#include "game/pending.h"
#include "game/leaf.h"
#include "game/messages.h"
#include "game/town.h"
#include "game/vehicle.h"

namespace pux::pue1::game {

// Defined by other areas (src/game/game.h includes them all):
inline void deliveryai_retarget_0x40cac0(void* d);  // ai.h


namespace package {
constexpr unsigned kLevelNext = 0xe8, kLevelPrev = 0xec, kCarNext = 0xf0, kCarPrev = 0xf4, kCarrier = 0xf8, kReward = 0xfc,
                   kPickedAt = 0x100, kDeliveredAt = 0x104, kPickup = 0x108, kDrop = 0x10c, kGround = 0x110, kType = 0x114,
                   kNode = 0x118;
constexpr unsigned kSize = 0x120;
constexpr u32 kVtable = 0x43ca40;
// the level's lists, the car's fields
constexpr unsigned kLevelPackages = 0x18c, kLevelProps = 0x194, kLevelRoom = 0x15c, kCarCount = 0xf8, kCarFirst = 0xfc;
constexpr u32 kFltMaxBits = 0x7f7fffff;  // FLT_MAX (an immediate)
}  // namespace package

namespace prop {
constexpr unsigned kLevelNext = 0xe8, kLevelPrev = 0xec, kAvailable = 0xf4, kGround = 0xf5, kType = 0xf8, kNode = 0xfc;
constexpr unsigned kSize = 0x100;
constexpr u32 kVtable = 0x43ca9c;
}  // namespace prop

#ifndef PUX_SUBST
// Ours natively, in the original's slot order (package.cpp); the substitution
// build stores the original's (kVtable).
extern void* const kPackageBodyVtable[20];
extern void* const kAnimatedPropVtable[20];
inline void* const* kPackageBodyVtable_or_null() { return kPackageBodyVtable; }
inline void* const* kAnimatedPropVtable_or_null() { return kAnimatedPropVtable; }
#else
inline void* const* kPackageBodyVtable_or_null() { return nullptr; }
inline void* const* kAnimatedPropVtable_or_null() { return nullptr; }
#endif

namespace package_detail {

inline void copy_words(void* d, const void* s, unsigned n) {
    for (unsigned i = 0; i < n; ++i) static_cast<u32*>(d)[i] = static_cast<const u32*>(s)[i];
}
inline void set_vtable_of(void* o, [[maybe_unused]] void* const* ours, [[maybe_unused]] u32 orig) {
#ifdef PUX_SUBST
    set_vtable(o, exe::ptr<void* const>(orig));
#else
    set_vtable(o, ours);
#endif
}
// strcpy as the original inlines it (msvcrt's is not imported).
inline void copy_string(void* d, const char* s) {
    char* o = static_cast<char*>(d);
    char c;
    do {
        c = *s++;
        *o++ = c;
    } while (c);
}
inline CcNamedSrtNode* node(void* o, unsigned off) { return ptr<CcNamedSrtNode>(o, off); }
inline u8* level(void* o) { return ptr<u8>(o, 0x60); }
inline u8* game_of(void* o) { return ptr<u8>(o, 0x10); }

// The spot a marker gives (0x430140): position and room, rotation, velocity
// (0x48 bytes); the original constructs only its CcPosition.
struct Spot {
    CcPosition pos;
    u8 rest[0x38];
};
static_assert(sizeof(Spot) == 0x48);

// +0x100 / +0x104 against +0x48, as 0x42a320 and the update test them:
// t > now (fcomp; and 0x4100; je), else now - t == 0 (test ah, 0x44; jnp).
template <class X>
inline bool after_or_at(void* o, unsigned t) {
    if (at<float>(o, t) > at<float>(o, 0x48)) return true;
    // PUE1: test ah, 0x40: equal or unordered (PT-BR: test ah, 0x44; jp, equal only)
    return fpu::eq_or_unordered(X(at<float>(o, 0x48)) - X(at<float>(o, t)), X(0.0f));  // 0x43c500
}

// The fall and spin of a body with nobody carrying it, shared by 0x42a380
// (from 0x42b41b) and 0x42ad70 (the same code; `ground` is the on-the-ground
// byte): unless it rests on the ground with |v|^2 <= 0.0001, it moves by its
// velocity (per step), v.y -= dt * 0.1, and a ray from the new position down
// by the half height (no dynamic BSPs, portals followed) puts it on the
// ground, v = 0. Then it turns about y by 2 dt.
template <class X>
inline void fall_and_spin(void* o, unsigned ground) {
    if (at<u8>(o, ground)) {
        const X vz = at<float>(o, 0xdc), vy = at<float>(o, 0xd8), vx = at<float>(o, 0xd4);
        if (!((vx * vx + vy * vy) + vz * vz > X(0.0001f))) goto spin;  // 0x43ca90
    }
    at<float>(o, 0xc0) = F(X(at<float>(o, 0xd4)) + X(at<float>(o, 0xc0)));
    at<float>(o, 0xc4) = F(X(at<float>(o, 0xd8)) + X(at<float>(o, 0xc4)));
    at<float>(o, 0xc8) = F(X(at<float>(o, 0xdc)) + X(at<float>(o, 0xc8)));
    at<float>(o, 0xd8) = F(X(at<float>(o, 0xd8)) - X(at<float>(o, 0x50)) * X(0.1f));  // 0x43c5b0
    {
        PhLine line;
        line.dynamic = false;
        line.follow = true;
        copy_words(&line.start, &at<u8>(o, 0xc0), 3);
        line.room = ptr<CcRoom>(o, 0xcc);
        copy_words(&line.end, &at<u8>(o, 0xc0), 3);
        line.end.y = F(X(at<float>(o, 0xc4)) - X(at<float>(o, 0xb8)));
        const bool hit = line.GetBspCollision();
        at<u8>(o, ground) = hit;
        if (hit) {
            at<float>(o, 0xc4) = F((X(1.0f) - X(line.t)) * X(at<float>(o, 0xb8)) + X(at<float>(o, 0xc4)));  // 0x43c530
            at<u32>(o, 0xd4) = 0;
            at<u32>(o, 0xd8) = 0;
            at<u32>(o, 0xdc) = 0;
        }
    }
spin:
    at<CcMatrixRot>(o, 0x88).RotateByYAxis(F(X(at<float>(o, 0x50)) + X(at<float>(o, 0x50))));
}

// The model at the body's position and rotation, in the level's room
// (0x42a820's start, 0x42aeb0).
inline void place_model(void* o, CcNamedSrtNode* n) {
    copy_words(&n->pos, &at<u8>(o, 0xc0), 3);
    copy_words(&n->rot, &at<u8>(o, 0x88), 11);
    n->SetRoom(ptr<CcRoom>(level(o), package::kLevelRoom), true);
    n->NotifyChange();
}

// The pickup/drop choice (0x429cc0..0x429ff0): `nextp` walks the level's
// points, `which` is the package field of the same kind (+0x108 / +0x10c),
// `allow` / `deny` the point's lists. A point is free when no package lying
// there (no carrier) has its point within 1 m (|d|^2 < 1); it counts when its
// allow list takes the type and its deny list does not. n < 0: count them;
// else return the n-th (0 first), or 0.
using NextFn = void* (*)(void*, void*);
using TestFn = bool (*)(void*, void*);
template <class X>
inline bool point_taken(void* type, void* p, unsigned which) {
    for (u8* pk = static_cast<u8*>(town_next_package_0x42d200(ptr<u8>(ptr<u8>(type, 0x0c), 0x12bc), nullptr)); pk;
         pk = static_cast<u8*>(town_next_package_0x42d200(ptr<u8>(ptr<u8>(type, 0x0c), 0x12bc), pk))) {
        if (at<u32>(pk, package::kCarrier)) continue;
        const float* a = &marker_pos_0x4301a0(p)->x;
        const float* b = &marker_pos_0x4301a0(ptr<u8>(pk, which))->x;
        const X dx = X(b[0]) - X(a[0]), dy = X(b[1]) - X(a[1]), dz = X(b[2]) - X(a[2]);
        if (!((dz * dz + dy * dy) + dx * dx >= X(1.0f))) return true;  // 0x43c530; PUE1: test ah, 1; jne: nearer or NaN (PT-BR: jnp)
    }
    return false;
}

}  // namespace package_detail

// ---- the pickup/drop choice -------------------------------------------------

// 0x429cc0 (package type): how many pickup points (level +0x1ac, 0x42d180)
// can take a package of this type now (0 without a level, game +0x12c8).
template <class X>
inline int32_t ptype_pickup_count_0x429cc0(void* type) {
    using namespace package_detail;
    u8* lv = ptr<u8>(ptr<u8>(type, 0x0c), 0x12bc);
    if (!lv) return 0;
    int32_t n = 0;
    for (void* p = town_next_pickup_0x42d180(lv, nullptr); p; p = town_next_pickup_0x42d180(lv, p)) {
        if (point_taken<X>(type, p, package::kPickup)) continue;
        if (pickup_allows_0x430430(p, type) && !pickup_denies_0x4304a0(p, type)) ++n;
    }
    return n;
}

// 0x429dd0 (package type, n): the n-th of those points (n counts down; the
// point where it was 0), or 0.
template <class X>
inline void* ptype_pickup_nth_0x429dd0(void* type, int32_t n) {
    using namespace package_detail;
    u8* lv = ptr<u8>(ptr<u8>(type, 0x0c), 0x12bc);
    if (!lv) return nullptr;
    void* p = town_next_pickup_0x42d180(lv, nullptr);
    for (; p; p = town_next_pickup_0x42d180(lv, p)) {
        if (point_taken<X>(type, p, package::kPickup)) continue;
        if (pickup_allows_0x430430(p, type) && !pickup_denies_0x4304a0(p, type)) {
            if (n-- == 0) break;
        }
    }
    return p;
}

// 0x429ee0: as 0x429cc0 for the drop points (level +0x1b4, 0x42d1c0; the
// packages' +0x10c; lists 0x430770 / 0x4307e0).
template <class X>
inline int32_t ptype_drop_count_0x429ee0(void* type) {
    using namespace package_detail;
    u8* lv = ptr<u8>(ptr<u8>(type, 0x0c), 0x12bc);
    if (!lv) return 0;
    int32_t n = 0;
    for (void* p = town_next_drop_0x42d1c0(lv, nullptr); p; p = town_next_drop_0x42d1c0(lv, p)) {
        if (point_taken<X>(type, p, package::kDrop)) continue;
        if (drop_allows_0x430770(p, type) && !drop_denies_0x4307e0(p, type)) ++n;
    }
    return n;
}

// 0x429ff0: as 0x429dd0 for the drop points.
template <class X>
inline void* ptype_drop_nth_0x429ff0(void* type, int32_t n) {
    using namespace package_detail;
    u8* lv = ptr<u8>(ptr<u8>(type, 0x0c), 0x12bc);
    if (!lv) return nullptr;
    void* p = town_next_drop_0x42d1c0(lv, nullptr);
    for (; p; p = town_next_drop_0x42d1c0(lv, p)) {
        if (point_taken<X>(type, p, package::kDrop)) continue;
        if (drop_allows_0x430770(p, type) && !drop_denies_0x4307e0(p, type)) {
            if (n-- == 0) break;
        }
    }
    return p;
}

// ---- PackageBody --------------------------------------------------------------

void* package_ctor_0x42a100(void* self, void* type, Game* g, u32 id, void* spot, void* pickup, void* drop);
void* PUX_THISCALL package_delete_0x42a2a0(void* self, u32 flags);
void package_collect_0x42ab00(void* self, void* car);
void package_detach_0x42ab80(void* self);

// 0x42a320: seconds since the pickup (+0x48 - +0x100), 0 before it.
template <class X>
inline X package_since_pickup_0x42a320(void* self) {
    if (at<float>(self, package::kPickedAt) > at<float>(self, 0x48)) return X(0.0f);  // 0x43c500
    return X(at<float>(self, 0x48)) - X(at<float>(self, package::kPickedAt));
}
// 0x42a350: seconds since the delivery (+0x48 - +0x104), 0 before it.
template <class X>
inline X package_since_delivery_0x42a350(void* self) {
    if (at<float>(self, package::kDeliveredAt) > at<float>(self, 0x48)) return X(0.0f);  // 0x43c500
    return X(at<float>(self, 0x48)) - X(at<float>(self, package::kDeliveredAt));
}

// 0x42ab00 inlined in 0x42a970: on `car`'s list, +0x64 = 0, the model hidden,
// +0x100 = now.
inline void package_attach(void* self, u8* car) {
    using namespace package;
    set_ptr(self, kCarrier, car);
    u8* first = ptr<u8>(car, kCarFirst);
    set_ptr(self, kCarNext, first);
    if (first) set_ptr(first, kCarPrev, self);
    at<u32>(self, kCarPrev) = 0;
    set_ptr(car, kCarFirst, self);
    ++at<int32_t>(car, kCarCount);
    at<u8>(self, 0x64) = 0;
    if (CcNamedSrtNode* n = package_detail::node(self, kNode)) n->Hide(true);
    at<u32>(self, kPickedAt) = at<u32>(self, 0x48);
}

// The delivery message (0x16, from the package's id +0x0c, size 0x18) for the
// carrier's driver (+0x10 its id +0x34, +0x14 `reward`), handled here and sent
// (0x40fc90, 0x40fdd0); then an AI driver (its slot 1 returns non-zero)
// replans (0x40cac0).
inline void package_send_delivered(void* self, u32 reward) {
    alignas(4) u8 msg[0x18];
    msg_init(msg, at<u32>(self, 0x0c), 0x16);
    u8* drv = ptr<u8>(ptr<u8>(self, package::kCarrier), 0xf4);
    at<u32>(msg, 0x0c) = 0x18;
    at<u32>(msg, 0x14) = reward;
    at<u32>(msg, 0x10) = at<u32>(drv, 0x34);
    Game* g = ptr<Game>(self, 0x10);
    msg_broadcast_0x40fc90(msg, g, 1);
    msg_send_host_0x40fdd0(msg, g, 1);
    u8* d = ptr<u8>(ptr<u8>(self, package::kCarrier), 0xf4);
    if (vcall<void*>(d, 1)) deliveryai_retarget_0x40cac0(ptr<u8>(ptr<u8>(self, package::kCarrier), 0xf4));
}

// 0x42a380 (slot 2): the 100 Hz update.
//   Not carried: fall_and_spin (on the ground +0x110).
//   Carried by a car whose driver may collect (0x42b450):
//     a special type (+0x11): 2.5 s after the pickup, the delivery message
//       with reward 0, then removed (+0x20);
//     else: removed 2 s after the delivery; at the drop point (|pos - drop|^2
//       < r^2, r the point's slot 1, 5 m) the reward to the driver's money
//       (+0x4c), the drop marker hidden (0x430700), a sound (the player's car,
//       0x432a30: plain 0x409410, else at the package 0x409500; sample game
//       +0x166c), the delivery message, +0x104 = now - 0.001. For the
//       player's car otherwise the marker turns (0x430710(dt)).
//   Then (carried) it follows the car: position, rotation and velocity from
//   the car's slots 6, 8 and 11.
template <class X>
void PUX_THISCALL package_update_0x42a380(void* self) {
    using namespace package;
    using namespace package_detail;
    u8* car = ptr<u8>(self, kCarrier);
    if (!car) {
        fall_and_spin<X>(self, kGround);
        return;
    }
    u8* type = ptr<u8>(self, kType);
    if (at<u8>(type, 0x11)) {
        if (!player_is_here_0x42b450(ptr<u8>(car, 0xf4))) goto follow;
        if (at<float>(self, kPickedAt) > at<float>(self, 0x48)) goto follow;
        if (!(X(at<float>(self, 0x48)) - X(at<float>(self, kPickedAt)) > X(2.5f))) goto follow;  // 0x43ca98
        package_send_delivered(self, 0);
        at<u8>(self, 0x20) = 1;
        goto follow;
    }
    // delivered 2 s ago or more: removed (and 0x100 jne: less, or NaN, goes on)
    if (!(at<float>(self, kDeliveredAt) > at<float>(self, 0x48))) {
        const X since = X(at<float>(self, 0x48)) - X(at<float>(self, kDeliveredAt));
        if (since >= X(2.0f)) {  // 0x43c740; and 0x100; jne (less, or NaN, goes on)
            at<u8>(self, 0x20) = 1;
            return;
        }
    }
    // not delivered yet (+0x104 > now, or now - +0x104 == 0)
    if (!after_or_at<X>(self, kDeliveredAt)) goto follow;
    if (player_is_here_0x42b450(ptr<u8>(car, 0xf4))) {
        float dpos[3];
        void* drop = ptr<u8>(self, kDrop);
        droppoint_pos_0x430690(drop, dpos);
        const X dx = X(at<float>(self, 0xc0)) - X(dpos[0]);
        const X dy = X(at<float>(self, 0xc4)) - X(dpos[1]);
        const X dz = X(at<float>(self, 0xc8)) - X(dpos[2]);
        const float d2 = F((dz * dz + dy * dy) + dx * dx);
        const float r = F(vcall<X>(drop, 1));
        if (vcall<X>(drop, 1) * X(r) > X(d2)) {
            u8* drv = ptr<u8>(ptr<u8>(self, kCarrier), 0xf4);
            at<float>(drv, 0x4c) = F(X(at<int32_t>(self, kReward)) + X(at<float>(drv, 0x4c)));
            droppoint_hide_0x430700(ptr<u8>(self, kDrop));
            u8* g = game_of(self);
            if (vehicle_is_player_0x432a30(ptr<u8>(self, kCarrier))) {
                fn_0x409410(ptr<u8>(g, 0x165c), 0, 0);
            } else {
                alignas(4) u8 at_[0x10];  // a CcPosition (not constructed)
                fn_0x409500(ptr<u8>(g, 0x165c), vcall<void*>(self, 6, static_cast<void*>(at_)), 0);
            }
            package_send_delivered(self, at<u32>(self, kReward));
            at<float>(self, kDeliveredAt) = F(X(at<float>(self, 0x48)) - X(0.001f));  // 0x43dabc
            return;
        }
    }
    if (vehicle_is_player_0x432a30(ptr<u8>(self, kCarrier))) droppoint_animate_0x430710<X>(ptr<u8>(self, kDrop), at<float>(self, 0x50));
follow : {
    u8* c = ptr<u8>(self, kCarrier);
    alignas(4) u8 p[0x10], m[0x2c], v[0x0c];  // CcPosition, CcMatrixRot, CcCoord3d (not constructed)
    copy_words(&at<u8>(self, 0xc0), vcall<void*>(c, 6, static_cast<void*>(p)), 4);
    copy_words(&at<u8>(self, 0x88), vcall<void*>(ptr<u8>(self, kCarrier), 8, static_cast<void*>(m)), 11);
    copy_words(&at<u8>(self, 0xd4), vcall<void*>(ptr<u8>(self, kCarrier), 11, static_cast<void*>(v)), 3);
}
}

// 0x42a820 (slot 3): the model follows the body; the drop marker is shown
// (0x4306f0) while the player's car (0x432a30) carries this package
// undelivered, else hidden (0x430700) unless another such package of the
// level has the same drop point.
template <class X>
void PUX_THISCALL package_visual_0x42a820(void* self) {
    using namespace package;
    using namespace package_detail;
    if (CcNamedSrtNode* n = node(self, kNode)) place_model(self, n);
    bool hide = true;
    for (u8* o = static_cast<u8*>(town_next_package_0x42d200(level(self), nullptr)); o; o = static_cast<u8*>(town_next_package_0x42d200(level(self), o))) {
        if (o == self) continue;
        if (at<u8>(ptr<u8>(o, kType), 0x11)) continue;
        if (at<u32>(o, kDrop) != at<u32>(self, kDrop)) continue;
        u8* c = ptr<u8>(o, kCarrier);
        if (!c) continue;
        if (!after_or_at<X>(o, kDeliveredAt)) continue;
        if (vehicle_is_player_0x432a30(c)) hide = false;
    }
    if (!at<u8>(ptr<u8>(self, kType), 0x11)) {
        if (u8* c = ptr<u8>(self, kCarrier)) {
            if (after_or_at<X>(self, kDeliveredAt) && vehicle_is_player_0x432a30(c)) {
                droppoint_show_0x4306f0(ptr<u8>(self, kDrop));
                return;
            }
        }
    }
    if (hide) droppoint_hide_0x430700(ptr<u8>(self, kDrop));
}

// 0x42a970 (slot 1, a game message):
//   0x15 (picked up by car +0x10): unless a network game (+0x2a4 == 2 with
//     +0x10ac) and already carried, the car (0x42cea0 in the level) takes it:
//     the message handled (0x40fc90), detached, attached, a sound at the
//     package (sample game +0x1668); a special type sets the car's +0x160.
//   0x16 (delivered): handled; a special type is removed (+0x20); else the
//     reward +0x14 to the carrier's driver's money, a sound (+0x166c), +0x104
//     = now - 0.001.
template <class X>
void PUX_THISCALL package_message_0x42a970(void* self, void* msg) {
    using namespace package;
    u8* g = package_detail::game_of(self);
    const u32 type = at<u32>(msg, 0x08);
    if (type == 0x16) {
        msg_broadcast_0x40fc90(msg, ptr<Game>(self, 0x10), 1);
        if (at<u8>(ptr<u8>(self, kType), 0x11)) {
            at<u8>(self, 0x20) = 1;
            return;
        }
        if (u8* c = ptr<u8>(self, kCarrier)) {
            u8* drv = ptr<u8>(c, 0xf4);
            at<float>(drv, 0x4c) = F(X(at<int32_t>(msg, 0x14)) + X(at<float>(drv, 0x4c)));
        }
        alignas(4) u8 p[0x10];  // a CcPosition (not constructed)
        fn_0x409500(ptr<u8>(ptr<u8>(self, 0x10), 0x165c), vcall<void*>(self, 6, static_cast<void*>(p)), 0);
        at<float>(self, kDeliveredAt) = F(X(at<float>(self, 0x48)) - X(0.001f));  // 0x43dabc
        return;
    }
    if (type != 0x15) return;
    if (at<u32>(g, 0x2a4) == 2 && at<u8>(g, 0x10ac) && at<u32>(self, kCarrier)) return;
    u8* car = static_cast<u8*>(town_car_by_id_0x42cea0(package_detail::level(self), at<u32>(msg, 0x10)));
    if (!car) return;
    msg_broadcast_0x40fc90(msg, ptr<Game>(self, 0x10), 1);
    package_detach_0x42ab80(self);
    if (!at<u32>(self, kCarrier)) package_attach(self, car);
    alignas(4) u8 p[0x10];  // a CcPosition (not constructed)
    fn_0x409500(ptr<u8>(ptr<u8>(self, 0x10), 0x1658), vcall<void*>(self, 6, static_cast<void*>(p)), 0);
    if (at<u8>(ptr<u8>(self, kType), 0x11)) at<u8>(car, 0x160) = 1;
}

// 0x4066a0 (game, type name or 0): a new package for Delivery Express. The
// type: by name (0x41c3b0), else the next of a shuffled bag of the
// non-special types (game +0x1274 array, +0x1270 count, +0x126c cursor;
// refilled with rand() when used up: 0x41c3f0 / 0x41c440). A random free
// pickup and drop point (0x429cc0..0x429ff0, rand()); the type's slot 2
// makes the body at the pickup point's spot. Then (random type only) a sound
// (game +0x1670), the message 0x14 (0x78 bytes: id, type name, pickup and
// drop names, reward) handled (0x40fc90), and every driver (0x41c160)
// replans (0x40cac0). Returns the body, or 0.
template <class X>
void* delivery_new_package_0x4066a0(Game* g, const char* name) {
    const int32_t types = game_count_package_types_0x41c350(g);
    if (!types) return nullptr;
    u8* type;
    if (name) {
        type = static_cast<u8*>(game_find_package_type_0x41c3b0(g, name));
    } else {
        int32_t i = at<int32_t>(g, 0x1260);
        if (!(i < at<int32_t>(g, 0x1264))) {
            at<int32_t>(g, 0x1260) = 0;
            at<int32_t>(g, 0x1264) = 0;
            if (types > 0) {
                do {
                    const int32_t left = game_count_free_package_types_0x41c3f0(g);
                    const int32_t r = crt::rand() % left;
                    void* t = game_free_package_type_0x41c440(g, r);
                    ptr<u32>(g, 0x1268)[at<int32_t>(g, 0x1264)] = pux::cc::ptr_bits(t);
                    ++at<int32_t>(g, 0x1264);
                } while (at<int32_t>(g, 0x1264) < types);
            }
            i = at<int32_t>(g, 0x1260);
        }
        type = pux::cc::ptr_from_bits<u8>(ptr<u32>(g, 0x1268)[i]);
        at<int32_t>(g, 0x1260) = i + 1;
    }
    const int32_t np = ptype_pickup_count_0x429cc0<X>(type);
    if (!np) return nullptr;
    void* pickup = ptype_pickup_nth_0x429dd0<X>(type, crt::rand() % np);
    const int32_t nd = ptype_drop_count_0x429ee0<X>(type);
    if (!nd) return nullptr;
    void* drop = ptype_drop_nth_0x429ff0<X>(type, crt::rand() % nd);
    if (!type || !pickup || !drop) return nullptr;
    package_detail::Spot spot;
    marker_place_0x430140(pickup, &spot);
    u8* body = static_cast<u8*>(vcall<void*>(type, 2, 0u, static_cast<void*>(&spot), pickup, drop));
    if (!body) return nullptr;
    if (!name) fn_0x409410(ptr<u8>(g, 0x1660), 0, 0);
    // Bytes the strings leave are the stack's (sent as they are).
    alignas(4) u8 msg[0x78];
    msg_init(msg, 0, 0x14);
    at<u32>(msg, 0x0c) = 0x78;
    at<u32>(msg, 0x10) = at<u32>(body, 0x0c);
    package_detail::copy_string(msg + 0x14, ptr<char>(ptr<u8>(body, package::kType), 0x14));
    package_detail::copy_string(msg + 0x34, marker_name_0x430120(pickup));
    package_detail::copy_string(msg + 0x54, marker_name_0x430120(drop));
    at<u32>(msg, 0x74) = at<u32>(body, package::kReward);
    msg_broadcast_0x40fc90(msg, g, 1);
    for (void* d = game_next_driver_0x41c160(g, nullptr); d; d = game_next_driver_0x41c160(g, d)) deliveryai_retarget_0x40cac0(d);
    return body;
}

// ---- AnimatedProp -------------------------------------------------------------

void* prop_ctor_0x42ac20(void* self, void* type, Game* g, u32 id, void* spot);
void* PUX_THISCALL prop_delete_0x42ad00(void* self, u32 flags);
void PUX_THISCALL prop_visual_0x42aeb0(void* self);
void PUX_THISCALL prop_message_0x42af20(void* self, void* msg);
void prop_take_0x42af80(void* self);
// 0x42afa0: made available again (the game modes' prop timer): with a model,
// shown and available (package.cpp).
void prop_show_0x42afa0(void* self);

// 0x42ad70 (slot 2): the 100 Hz update: fall_and_spin (on the ground +0xf5).
template <class X>
void PUX_THISCALL prop_update_0x42ad70(void* self) {
    package_detail::fall_and_spin<X>(self, prop::kGround);
}

}  // namespace pux::pue1::game
