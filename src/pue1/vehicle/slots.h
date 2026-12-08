// The car's own vftable slots (vftable 0x43cb84) that the collision code
// (collide.h) and the rest of the vehicle code call on a car: the original
// calls them through the vftable, on this car or on another one (a car-car
// collision writes into the other Car). Conventions: vehicle_impl.h.
//
//   slot   original   here
//   +0x18  0x432a50   car_position   CcPosition of the body's origin (pos - R^T com), room
//   +0x20  0x4322a0   car_rotation   R (+0x11c4) as a CcMatrixRot (orthonormalised)
//   +0x24  0x432b60   car_obb        PhOBB: the box (record +0x78 half extents) at its centre
//   +0x28  0x432e90   car_sphere     PhSphere around the box (radius |record +0x78|)
//   +0x2c  0x4322d0   car_velocity   v (+0x120c)
//   +0x30  0x4116a0   car_mass       +0xe0 (the game's mass field, not the body's double)
//   +0x34  0x42acf0   car_as_car     returns this (the type test "is a car")
//   +0x38  0x4116b0   car_as_package returns 0
//   +0x3c  0x4116b0   car_as_boost   returns 0
//   +0x48  0x4370b0   car_move       moves the body by a vector through the portals
//   +0x4c  0x437150   car_impulse    CcRigidBody::ApplyImpulse, keeping the peak |j| in +0x1138
//
// (+0x40 and +0x44 are vehicle_contact and vehicle_on_collide, collide.h.)
// Every slot that returns a structure fills the caller's buffer and returns
// it, as the original. The ones whose output is a Ph class build a local
// object with Cc.dll's constructor, copy its fields into the caller's (a
// freshly constructed one) and destroy the local, as the original: the copy
// leaves out the local's unset srt / pen / dir (the original copies those
// unset words; nothing reads them before the queries write them).
#pragma once

#include "cc/ccmath_impl.h"
#include "cc/ccphys.h"
#include "cc/ph.h"
#include "cc/srtnode.h"
#include "vehicle/vehicle.h"

namespace pux::pue1::vehicle {

namespace detail {
// A float moved as the original moves it (mov, not fld/fstp): as an integer.
inline void mov32(void* dst, const void* src) {
    *static_cast<volatile uint32_t*>(dst) = *static_cast<const volatile uint32_t*>(src);
}
inline void mov96(void* dst, const void* src) {
    for (int i = 0; i < 3; ++i) mov32(static_cast<uint32_t*>(dst) + i, static_cast<const uint32_t*>(src) + i);
}
}  // namespace detail

// +0x34 / +0x38 / +0x3c (0x42acf0, 0x4116b0 twice): the type tests on a car.
inline Car* car_as_car(Car& car) { return &car; }
inline void* car_as_package(Car&) { return nullptr; }
inline void* car_as_boost(Car&) { return nullptr; }

// 0x4322a0 (+0x20): CcMatrixRot = R (+0x11c4), with Cc.dll's
// operator=(Cc3Matrix&) (orthonormalises; scale = inv_scale2 = 1); 11 dwords
// into out.
inline CcMatrixRot& car_rotation(Car& car, CcMatrixRot& out) {
    CcMatrixRot r;
    r = field<Cc3Matrix>(car, 0x11c4);
    for (int i = 0; i < 11; ++i) detail::mov32(reinterpret_cast<uint32_t*>(&out) + i, reinterpret_cast<uint32_t*>(&r) + i);
    return out;
}

// 0x4322d0 (+0x2c): v (+0x120c), copied.
inline CcCoord3d& car_velocity(Car& car, CcCoord3d& out) {
    detail::mov96(&out, &field<CcCoord3d>(car, 0x120c));
    return out;
}

// 0x4116a0 (+0x30): fld dword [this+0xe0].
template <class X>
inline X car_mass(Car& car) {
    return X(field<float>(car, 0xe0));
}

// 0x432a50 (+0x18): the CcPosition of -com (record +0x9c) in the world:
// R^T (-com) + pos, room +0x123c.
template <class X>
inline CcPosition& car_position(Car& car, CcPosition& out) {
    using Fp = pux::cc::Fpu<X>;
    using pux::cc::F;
    CcPosition local;
    CcCoord3d c;
    c.x = F(Fp::neg(X(rec<float>(car, 0x9c))));
    c.y = F(Fp::neg(X(rec<float>(car, 0xa0))));
    c.z = F(Fp::neg(X(rec<float>(car, 0xa4))));
    local = c;
    CcMatrixRot rot;
    const float* m = car_rotation(car, rot).m;
    const CcCoord3d& p = local.pos;
    const X s1 = (X(p.y) * m[4] + X(p.z) * m[7]) + X(p.x) * m[1];
    const X s2 = (X(p.y) * m[5] + X(p.z) * m[8]) + X(p.x) * m[2];
    const X s3 = (X(p.y) * m[3] + X(p.z) * m[6]) + X(p.x) * m[0];
    out.pos.x = F(s3 + field<float>(car, 0x1190));
    out.pos.y = F(s1 + field<float>(car, 0x1194));
    out.pos.z = F(X(F(s2)) + field<float>(car, 0x1198));  // PUE1 rounds z's sum to float first (PT-BR: unrounded)
    out.room = room(car);
    return out;
}

// 0x432e90 (+0x28): the sphere around the box: centre R^T (box centre +0x84 -
// com +0x9c) + pos, radius |half extents +0x78|, room +0x123c, follow =
// dynamic = 1 (the constructor's).
template <class X>
inline PhSphere& car_sphere(Car& car, PhSphere& out) {
    using Fp = pux::cc::Fpu<X>;
    using pux::cc::F;
    PhSphere local;
    CcCoord3d c;
    c.x = F(X(rec<float>(car, 0x84)) - rec<float>(car, 0x9c));
    c.y = F(X(rec<float>(car, 0x88)) - rec<float>(car, 0xa0));
    c.z = F(X(rec<float>(car, 0x8c)) - rec<float>(car, 0xa4));
    detail::mov96(&local.center, &c);
    CcMatrixRot rot;
    const float* m = car_rotation(car, rot).m;
    const CcCoord3d& k = local.center;
    const X s1 = (X(k.y) * m[4] + X(k.z) * m[7]) + X(k.x) * m[1];
    const X s2 = (X(k.y) * m[5] + X(k.z) * m[8]) + X(k.x) * m[2];
    const X s3 = (X(k.y) * m[3] + X(k.z) * m[6]) + X(k.x) * m[0];
    local.room = room(car);
    local.center.x = F(s3 + field<float>(car, 0x1190));
    local.center.y = F(s1 + field<float>(car, 0x1194));
    local.center.z = F(X(F(s2)) + field<float>(car, 0x1198));  // PUE1: z's sum rounded first, as 0x432a50
    const X ex = X(rec<float>(car, 0x78)), ey = X(rec<float>(car, 0x7c)), ez = X(rec<float>(car, 0x80));
    const float r = F(Fp::sqrt((ex * ex + ey * ey) + ez * ez));
    local.radius = r;  // fst, then the same value fstp'd into out
    out.polys = local.polys;
    out.rooms = local.rooms;
    out.radius = r;
    out.room = local.room;
    out.follow = local.follow;
    out.dynamic = local.dynamic;
    detail::mov96(&out.center, &local.center);
    return out;  // local's destructor: its lists are 0
}

// 0x432b60 (+0x24): the box: axes = car_rotation's 11 words (rows, scale,
// inv_scale2), centre R^T (box centre - com) + pos (rows from that copy),
// half extents record +0x78, room +0x123c, follow = dynamic = 1.
template <class X>
inline PhOBB& car_obb(Car& car, PhOBB& out) {
    using pux::cc::F;
    PhOBB local;
    CcMatrixRot rot;
    car_rotation(car, rot);
    for (int i = 0; i < 11; ++i) detail::mov32(local.rows + i, reinterpret_cast<uint32_t*>(&rot) + i);  // rows..inv_scale2
    CcCoord3d c;
    c.x = F(X(rec<float>(car, 0x84)) - rec<float>(car, 0x9c));
    c.y = F(X(rec<float>(car, 0x88)) - rec<float>(car, 0xa0));
    c.z = F(X(rec<float>(car, 0x8c)) - rec<float>(car, 0xa4));
    *reinterpret_cast<CcPosition*>(&local.center) = c;  // CcPosition::operator=(CcCoord3d&) on +0x58
    const float* r = local.rows;
    const CcCoord3d& k = local.center;
    const X s1 = (X(k.z) * r[7] + X(k.y) * r[4]) + X(r[1]) * k.x;
    const X s2 = (X(k.z) * r[8] + X(k.y) * r[5]) + X(r[2]) * k.x;
    const X s3 = (X(k.z) * r[6] + X(k.y) * r[3]) + X(r[0]) * k.x;
    local.room = room(car);
    local.center.x = F(s3 + field<float>(car, 0x1190));
    local.center.y = F(s1 + field<float>(car, 0x1194));
    local.center.z = F(X(F(s2)) + field<float>(car, 0x1198));  // PUE1: z's sum rounded first, as 0x432a50
    CcCoord3d ext;
    detail::mov96(&ext, record(car) + 0x78);
    out.polys = local.polys;
    out.rooms = local.rooms;
    for (int i = 0; i < 11; ++i) detail::mov32(out.rows + i, local.rows + i);
    detail::mov96(&out.ext, &ext);
    detail::mov96(&out.center, &local.center);
    out.room = local.room;
    out.follow = local.follow;
    out.dynamic = local.dynamic;
    return out;
}

// 0x4370b0 (+0x48): pos += v through CcPosition::SetPosAndTracePortals from
// (pos, room +0x123c); writes pos (+0x1190) and the room.
template <class X>
inline void car_move(Car& car, const CcCoord3d& v) {
    using pux::cc::F;
    CcPosition p;
    CcCoord3d& pos = field<CcCoord3d>(car, 0x1190);
    p = pos;
    p.room = room(car);
    CcCoord3d n;
    n.x = F(X(v.x) + pos.x);
    n.y = F(X(pos.y) + v.y);
    n.z = F(X(pos.z) + v.z);
    p.SetPosAndTracePortals(n, 0.0f);
    detail::mov96(&pos, &p.pos);
    room(car) = p.room;
}

// 0x437150 (+0x4c), called as (point, impulse): ApplyImpulse(j, point, 0) on
// the body, then +0x1138 = |j| when |j| > +0x1138 (ordered: a NaN keeps it).
template <class X>
inline void car_impulse(Car& car, CcCoord3d& point, CcCoord3d& j) {
    using Fp = pux::cc::Fpu<X>;
    car.body.ApplyImpulse(j, point, 0);
    const X x = X(j.x), y = X(j.y), z = X(j.z);
    const X len = Fp::sqrt((x * x + y * y) + z * z);
    float& peak = field<float>(car, 0x1138);
    if (len > X(peak)) peak = pux::cc::F(len);
}

}  // namespace pux::pue1::vehicle
