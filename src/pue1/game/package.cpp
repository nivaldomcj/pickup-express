// PackageBody and AnimatedProp: constructors, destructors and the methods
// without floating point (package.h has the layouts), and natively the two
// vtables.
#include "game/package.h"
#include "game/entity.h"
#include "game/leaf.h"
#include "game/messages.h"
#include "game/town.h"
#include "game/game.h"

namespace pux::pue1::game {

using namespace package_detail;

namespace {
void unlink_level(void* self, unsigned head) {
    u8* next = ptr<u8>(self, 0xe8);
    if (next) at<u32>(next, 0xec) = at<u32>(self, 0xec);
    if (u8* prev = ptr<u8>(self, 0xec)) {
        at<u32>(prev, 0xe8) = at<u32>(self, 0xe8);
    } else {
        at<u32>(level(self), head) = at<u32>(self, 0xe8);
    }
}
void link_level(void* self, unsigned head) {
    u8* first = ptr<u8>(level(self), head);
    set_ptr(self, 0xe8, first);
    if (first) set_ptr(first, 0xec, self);
    set_ptr(level(self), head, self);
}
void half_extents(void* self, CcNamedSrtNode* n) {
    if (n) {
        n->CalcBox(at<CcCoord3d>(self, 0xb4), true);
    } else {
        at<u32>(self, 0xb4) = 0x3f000000;  // 0.5
        at<u32>(self, 0xb8) = 0x3f000000;
        at<u32>(self, 0xbc) = 0x3f000000;
    }
}
}  // namespace

// 0x42a100 (type, game, id, spot, pickup point, drop point): the
// PhysicsBody (0x411420), the type's model in the level's room, at the head
// of the level's package list; reward = the distance between the two points'
// spots (_ftol) rounded down to tens, at least 10; not carried, not on the
// ground; half extents from the model's box (else 0.5).
void* package_ctor_0x42a100(void* self, void* type, Game* g, u32 id, void* spot, void* pickup, void* drop) {
    using namespace package;
    body_ctor(self, g, id, static_cast<const Spawn*>(spot));
    set_vtable_of(self, kPackageBodyVtable_or_null(), kVtable);
    set_ptr(self, kType, type);
    set_ptr(self, kNode, ptr<CcBlueprint>(type, 0x28)->MakeInstance(ptr<CcRoom>(level(self), kLevelRoom), true));
    u8* first = ptr<u8>(level(self), kLevelPackages);
    set_ptr(self, kLevelNext, first);
    if (first) set_ptr(first, kLevelPrev, self);
    set_ptr(level(self), kLevelPackages, self);
    at<u32>(self, kLevelPrev) = 0;
    at<u32>(self, kCarNext) = 0;
    at<u32>(self, kCarPrev) = 0;
    set_ptr(self, kPickup, pickup);
    set_ptr(self, kDrop, drop);
    at<u32>(self, kReward) = 0;
    Spot a, b;
    marker_place_0x430140(pickup, &a);
    marker_place_0x430140(drop, &b);
    using X = pux::cc::Real;  // the distance is not stored: x87 (or float) as the build's
    const X dx = X(a.pos.pos.x) - X(b.pos.pos.x), dy = X(a.pos.pos.y) - X(b.pos.pos.y), dz = X(a.pos.pos.z) - X(b.pos.pos.z);
    const X dist = pux::cc::Fpu<X>::sqrt((dz * dz + dy * dy) + dx * dx);
    const int32_t n = static_cast<int32_t>(static_cast<i64>(dist));  // _ftol 0x43b960: truncation
    at<int32_t>(self, kReward) = n;
    at<int32_t>(self, kReward) = n > 10 ? n - n % 10 : 10;
    at<u32>(self, kPickedAt) = kFltMaxBits;
    at<u32>(self, kDeliveredAt) = kFltMaxBits;
    at<u8>(self, kGround) = 0;
    at<u32>(self, kCarrier) = 0;
    half_extents(self, node(self, kNode));
    return self;
}

// 0x42a2a0 (slot 0): detached, out of the level's list, the model deleted
// (no null test, as the original), the drop marker hidden (0x430700), the
// PhysicsBody's destructor body (0x411720); freed with flag 1.
void* PUX_THISCALL package_delete_0x42a2a0(void* self, u32 flags) {
    using namespace package;
    set_vtable_of(self, kPackageBodyVtable_or_null(), kVtable);
    package_detach_0x42ab80(self);
    unlink_level(self, kLevelPackages);
    node(self, kNode)->DeleteHierarchy();
    droppoint_hide_0x430700(ptr<u8>(self, kDrop));
    body_dtor(self);
    if (flags & 1) ::operator delete(self);
    return self;
}

// 0x42ab00 (car): taken by `car` unless already carried (from the car's
// on-collide 0x437b40).
void package_collect_0x42ab00(void* self, void* car) {
    if (at<u32>(self, package::kCarrier)) return;
    package_attach(self, static_cast<u8*>(car));
}

// 0x42ab80: off its carrier's list (count -1), collidable again, the model
// shown, +0x100 = +0x104 = FLT_MAX.
void package_detach_0x42ab80(void* self) {
    using namespace package;
    if (!at<u32>(self, kCarrier)) return;
    if (u8* next = ptr<u8>(self, kCarNext)) at<u32>(next, kCarPrev) = at<u32>(self, kCarPrev);
    if (u8* prev = ptr<u8>(self, kCarPrev)) {
        at<u32>(prev, kCarNext) = at<u32>(self, kCarNext);
    } else {
        at<u32>(ptr<u8>(self, kCarrier), kCarFirst) = at<u32>(self, kCarNext);
    }
    --at<int32_t>(ptr<u8>(self, kCarrier), kCarCount);
    at<u32>(self, kCarPrev) = 0;
    at<u32>(self, kCarNext) = 0;
    at<u32>(self, kCarrier) = 0;
    at<u8>(self, 0x64) = 1;
    if (CcNamedSrtNode* n = node(self, kNode)) n->Unhide(true);
    at<u32>(self, kPickedAt) = kFltMaxBits;
    at<u32>(self, kDeliveredAt) = kFltMaxBits;
}

// 0x42ac20 (type, game, id, spot): the PhysicsBody (0x411420), the type's
// model (+0x28) in the level's room, at the head of the level's list +0x194;
// not available, not on the ground; half extents from the model's box, the
// model hidden (else 0.5).
void* prop_ctor_0x42ac20(void* self, void* type, Game* g, u32 id, void* spot) {
    using namespace prop;
    body_ctor(self, g, id, static_cast<const Spawn*>(spot));
    set_vtable_of(self, kAnimatedPropVtable_or_null(), kVtable);
    set_ptr(self, kType, type);
    set_ptr(self, kNode, ptr<CcBlueprint>(type, 0x28)->MakeInstance(ptr<CcRoom>(level(self), package::kLevelRoom), true));
    link_level(self, package::kLevelProps);
    at<u32>(self, kLevelPrev) = 0;
    at<u32>(self, 0xf0) = 0;
    at<u8>(self, kAvailable) = 0;
    at<u8>(self, kGround) = 0;
    CcNamedSrtNode* n = node(self, kNode);
    half_extents(self, n);
    if (n) node(self, kNode)->Hide(true);
    return self;
}

// 0x42ad00 (slot 0): out of the level's list, the model deleted (no null
// test), the PhysicsBody's destructor body (0x411720); freed with flag 1.
void* PUX_THISCALL prop_delete_0x42ad00(void* self, u32 flags) {
    using namespace prop;
    set_vtable_of(self, kAnimatedPropVtable_or_null(), kVtable);
    unlink_level(self, package::kLevelProps);
    node(self, kNode)->DeleteHierarchy();
    body_dtor(self);
    if (flags & 1) ::operator delete(self);
    return self;
}

// 0x42aeb0 (slot 3): the model follows the body.
void PUX_THISCALL prop_visual_0x42aeb0(void* self) {
    if (CcNamedSrtNode* n = node(self, prop::kNode)) place_model(self, n);
}

// 0x42af20 (slot 1): message 0x15 (taken by the car whose id is +0x10, found
// in the level by 0x42cea0): handled (0x40fc90) and a sound at the prop
// (sample game +0x1668). The boost itself is the car's (0x437b40, 0x42af80).
void PUX_THISCALL prop_message_0x42af20(void* self, void* msg) {
    if (at<u32>(msg, 0x08) != 0x15) return;
    if (!town_car_by_id_0x42cea0(level(self), at<u32>(msg, 0x10))) return;
    msg_broadcast_0x40fc90(msg, ptr<Game>(self, 0x10), 1);
    alignas(4) u8 p[0x10];  // a CcPosition (not constructed)
    fn_0x409500(ptr<u8>(ptr<u8>(self, 0x10), 0x1658), vcall<void*>(self, 6, static_cast<void*>(p)), 0);
}

// 0x42af80: taken (from the car's on-collide 0x437b40): with a model, hidden
// and no longer available.
void prop_take_0x42af80(void* self) {
    if (CcNamedSrtNode* n = node(self, prop::kNode)) {
        n->Hide(true);
        at<u8>(self, prop::kAvailable) = 0;
    }
}

// 0x42afa0: with a model, shown (Unhide, recursively) and available again.
void prop_show_0x42afa0(void* self) {
    if (CcNamedSrtNode* n = node(self, prop::kNode)) {
        n->Unhide(true);
        at<u8>(self, prop::kAvailable) = 1;
    }
}

#ifndef PUX_SUBST
#define SLOT(f) ::pux::pue1::game::slot(&f)
// 0x43ca40
void* const kPackageBodyVtable[20] = {
    SLOT(package_delete_0x42a2a0), SLOT(package_message_0x42a970<pux::cc::Real>), SLOT(package_update_0x42a380<pux::cc::Real>),
    SLOT(package_visual_0x42a820<pux::cc::Real>), SLOT(nop_0x411560), SLOT(body_place), SLOT(body_position), SLOT(body_position_ref),
    SLOT(body_rotation), SLOT(body_obb_copy), SLOT(body_sphere<pux::cc::Real>), SLOT(body_velocity), SLOT(body_mass), SLOT(ret0_0x4116b0),
    SLOT(ret_this_0x42acf0), SLOT(ret0_0x4116b0), SLOT(body_contact<pux::cc::Real>), SLOT(nop_0x411930), SLOT(body_move<pux::cc::Real>), SLOT(nop_0x411920),
};
// 0x43ca9c
void* const kAnimatedPropVtable[20] = {
    SLOT(prop_delete_0x42ad00), SLOT(prop_message_0x42af20), SLOT(prop_update_0x42ad70<pux::cc::Real>), SLOT(prop_visual_0x42aeb0),
    SLOT(nop_0x411560), SLOT(body_place), SLOT(body_position), SLOT(body_position_ref), SLOT(body_rotation), SLOT(body_obb_copy),
    SLOT(body_sphere<pux::cc::Real>), SLOT(body_velocity), SLOT(body_mass), SLOT(ret0_0x4116b0), SLOT(ret0_0x4116b0), SLOT(ret_this_0x42acf0),
    SLOT(body_contact<pux::cc::Real>), SLOT(nop_0x411930), SLOT(body_move<pux::cc::Real>), SLOT(nop_0x411920),
};
#undef SLOT
#endif

}  // namespace pux::pue1::game
