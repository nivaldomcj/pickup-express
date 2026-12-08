// The car's collisions (docs/game/vehicle.md): Pickup.exe 0x4371b0 (against the
// other dynamic objects, then the world), 0x437670 (vftable slot +0x40, the
// world contact response) and 0x437b40 (slot +0x44, on-collide). Included by
// vehicle_impl.h, which declares vehicle_collide, vehicle_contact and
// vehicle_wheels; conventions there. The car's own slots: slots.h.
//
// ---- The other dynamic objects: Body ----------------------------------------
//
// The original walks the level's list (level +0x188, next at object +0x58:
// 0x42d120) and reaches each object through its vftable: the type tests +0x34
// (a car: 0x42acf0 returns this), +0x38 (a package, inferred from 0x437b40)
// and +0x3c (a boost item, inferred: taking one starts the boost), the sphere
// +0x28 and the on-collide handler +0x44; for a car also the OBB +0x24,
// velocity +0x2c, mass +0x30 and impulse +0x4c. A Body is the env's view of one
// such object, with the type tests' results:
//
//   car         +0x34: the Car (its slots are slots.h's and vehicle_on_collide,
//               so a car-car collision writes into the other Car), else 0
//   package     +0x38's result, else 0 (opaque: only passed back to env)
//   boost       +0x3c's result, else 0 (opaque)
//   object      the env's handle of the object (user(car) for a car)
//   collidable  byte +0x64; for a car its own field<uint8_t>(car, 0x64) is
//               read instead
//
// Body::of(car) is a car's view (+0x38 and +0x3c return 0 for a car).
//
// ---- Env members called here ----------------------------------------------
//
//   void restart(Car&, float mode)                  0x42b720(driver +0xf4, mode): 0.0 restart now
//                                                   (upside down too long), 1.0 arm the countdown
//                                                   (kill surface). Shared with update.h.
//   template <class Fn> void collide_bodies(Car&, Fn fn)
//                                                   fn(const Body&) for each object of the level's
//                                                   list (level +0x60 -> +0x188, next +0x58), in
//                                                   order, this car included (fn skips it); the
//                                                   next object is read after fn returns, as
//                                                   0x42d120(level, current) is called then.
//   void collide_body_sphere(const Body&, PhSphere& out)
//                                                   a non-car's slot +0x28 (out freshly constructed)
//   void collide_body_on_collide(const Body&, Car& by)
//                                                   a non-car's slot +0x44 with this car
//   void collide_ai_hit_car(Car&, Car& other)       0x4385af: x = driver->vft[+4](); if x,
//                                                   x->vft[+0x18](other)
//   void collide_ai_hit_wall(Car&, PhCollidedPoly*) 0x438b1b: x = driver->vft[+4](); if x,
//                                                   x->vft[+0x14](poly) (the poly is freed after)
//   on-collide (0x437b40), the gameplay around the physics writes:
//   bool collide_can_collect(Car&)                  0x42b450(driver): the local player, or an AI
//                                                   allowed by the game mode (+0x2a4, +0x10ac)
//   bool collide_package_special(void* package)     byte [[package +0x114] +0x11]
//   void collide_ai_replan(Car&)                    if driver->vft[+4](): 0x40cac0(driver)
//                                                   (driver +0x84 = 2 unless 5)
//   void collide_collect_package(void* package, Car&)  0x42ab00(package, car)
//   bool collide_is_local_player(Car&)              0x42b430(driver): game +0x12dc == driver
//   void collide_sound(Car&, const CcPosition* at)  at == 0: 0x409410(game +0x1668; 0, 0);
//                                                   else 0x409500(game +0x1668; at, 0)
//   void collide_pickup_messages(Car&, void* item)  message 0x15 (0x40fb80, item +0x0c), then
//                                                   0x18 with car +0x0c (0x40fc90(game, 1)) and
//                                                   0x40fdd0(game, 1)
//   void collide_ai_replan_all(Car&)                for x in game +0x1238 (next +0x7c, 0x41c160):
//                                                   if x->vft[+4](): 0x40cac0(x)
//   bool collide_boost_available(void* boost)       byte boost +0xf4
//   void collide_take_boost(void* boost)            0x42af80(boost)
//   void collide_bump(Car&, const Body& other)      0x439029..0x4390de, neither a package nor a
//                                                   boost: game mode test (+0x2a4 == 2 and not
//                                                   +0x10ac: nothing), driver +0x48 > 0 and +0x58
//                                                   > 500,000, other is a car: its driver takes
//                                                   +0x48 (+0x58 = 0, ours 0), message 0x1d,
//                                                   0x423e40 when game +0x12dc +0x44 is 0.
//                                                   No physics.
//
// And vehicle_wheels (wheels.h), which 0x437670 calls.
#pragma once

#include "cc/ccmath_impl.h"
#include "cc/ccphys.h"
#include "cc/mesh.h"
#include "cc/objpoly.h"
#include "cc/ph.h"
#include "cc/srtnode.h"
#include "vehicle/slots.h"
#include "vehicle/vehicle.h"

namespace pux::pue1::vehicle {

struct Body {
    Car* car = nullptr;       // +0x34
    void* package = nullptr;  // +0x38
    void* boost = nullptr;    // +0x3c
    void* object = nullptr;   // the env's handle
    bool collidable = false;  // +0x64 (non-cars)

    static Body of(Car& c) {
        Body b;
        b.car = car_as_car(c);
        b.package = car_as_package(c);
        b.boost = car_as_boost(c);
        b.object = user(c);
        return b;
    }
};

// 0x437b40 (slot +0x44): this car touched `other` (called on both sides of a
// collision). +0x15c = 1; a package or boost item is collected (boost: +0x12c
// = 500,000 ticks, +0x130 = 1 when it was not running); else the gameplay
// bump. The physics writes are the car's fields here; the rest is env.
template <class X, class Env>
void vehicle_on_collide(Car& car, Env& env, const Body& other) {
    field<uint8_t>(car, 0x15c) = 1;
    if (void* pkg = other.package) {
        if (!env.collide_can_collect(car)) return;
        if (env.collide_package_special(pkg)) {
            if (field<uint8_t>(car, 0x160)) return;
            field<uint8_t>(car, 0x160) = 1;
            env.collide_ai_replan(car);
        }
        // packages carried (+0xf8) against the record's capacity (+0x48), signed
        if (!(field<int32_t>(car, 0xf8) < rec<int32_t>(car, 0x48)) && !env.collide_package_special(pkg)) return;
        env.collide_collect_package(pkg, car);
        if (env.collide_is_local_player(car)) {
            env.collide_sound(car, static_cast<const CcPosition*>(nullptr));
        } else {
            CcPosition at;
            car_position<X>(car, at);
            env.collide_sound(car, static_cast<const CcPosition*>(&at));
        }
        env.collide_pickup_messages(car, pkg);
        env.collide_ai_replan_all(car);
        return;
    }
    if (void* boost = other.boost) {
        if (!env.collide_boost_available(boost)) return;
        if (env.collide_is_local_player(car)) {
            env.collide_sound(car, static_cast<const CcPosition*>(nullptr));
        } else {
            CcPosition at;
            car_position<X>(car, at);
            env.collide_sound(car, static_cast<const CcPosition*>(&at));
        }
        env.collide_pickup_messages(car, boost);
        if (field<int32_t>(car, 0x12c) == 0) field<uint8_t>(car, 0x130) = 1;
        field<int32_t>(car, 0x12c) = 500000;
        env.collide_take_boost(boost);
        return;
    }
    env.collide_bump(car, other);
}

// 0x437670 (slot +0x40): the response to a world contact. The upside-down
// timer, then the wheels (called here, before the box, not at the end), then
// the box against the polygons: each round takes the deepest (GetCollisionAndBestFree),
// moves the box out of it through a CcConstraint, keeps the peak speed into
// the walls, and, unless the material's restitution is 0.99 or more, applies
// StaticCollision at the contact point; the poly is freed and the box tested
// again. Finally the body follows the box (car_move), +0x124 = 0.
template <class X, class Env>
void vehicle_contact(Car& car, Env& env, PhCollidedPolyList* polys) {
    using Fp = pux::cc::Fpu<X>;
    using pux::cc::F;
    using pux::cc::ptr_as;

    // R[4] below 0.1 (PUE1: test ah, 1; je: a NaN counts too): upside down.
    int32_t& upside = field<int32_t>(car, 0x128);
    if (!(X(field<float>(car, 0x11d4)) >= X(0.1f))) {
        upside = static_cast<int32_t>(static_cast<uint32_t>(upside) + static_cast<uint32_t>(field<int32_t>(car, 0x40)));
        if (upside > 300000) {
            upside = 0;
            env.restart(car, 0.0f);
        }
    } else {
        upside = 0;
    }

    vehicle_wheels<X>(car, env, polys);

    PhOBB obb;
    car_obb<X>(car, obb);
    obb.dynamic = false;
    obb.follow = true;
    // The box centre relative to the origin (record +0x84 - com +0x9c, kept
    // on the x87 stack) through the box's rows: off.y, off.z, off.x stored in
    // that order.
    const X cx = X(rec<float>(car, 0x84)) - rec<float>(car, 0x9c);
    const X cy = X(rec<float>(car, 0x88)) - rec<float>(car, 0xa0);
    const X cz = X(rec<float>(car, 0x8c)) - rec<float>(car, 0xa4);
    const float* r = obb.rows;
    float peak = 0.0f;  // [esp+0x18]: the largest v . dir_max
    bool kill = false;  // [esp+0x13]: a kill-surface material (+0x54 == 0x0f)
    CcCoord3d off;
    off.y = F((X(r[7]) * cz + X(r[4]) * cy) + X(r[1]) * cx);
    off.z = F((X(r[8]) * cz + X(r[5]) * cy) + X(r[2]) * cx);
    off.x = F((X(r[6]) * cz + X(r[3]) * cy) + X(r[0]) * cx);

    if (polys->GetCollision(obb, true) != 0) {
        auto& L = *reinterpret_cast<pux::cc::CollidedPolyList*>(polys);
        {
            CcConstraint con;
            const int n = L.count;
            const float inv_n = F(X(1.0f) / X(n));  // fild; fdivr 1.0f
            if (n != 0) {
                do {
                    if (polys->GetCollisionAndBestFree(obb) == 0) break;
                    if (!L.poly_max) break;
                    float rest = __builtin_bit_cast(float, 0x3f666666u);  // 0.9: no material
                    bool killed = false;
                    if (CcObjPolygon* op = ptr_as<CcObjPolygon>(L.poly_max->poly)) {
                        if (CcPolygon* mp = op->GetMeshPoly()) {
                            if (CcMaterial* mat = mp->material) {
                                detail::mov32(&rest, &mat->unknown_5c);
                                if (mat->unknown_54 == 0x0f) {
                                    kill = true;
                                    if (L.poly_max) delete ptr_as<PhCollidedPoly>(L.poly_max);
                                    killed = true;
                                }
                            }
                        }
                    }
                    if (!killed) {
                        env.collide_ai_hit_wall(car, ptr_as<PhCollidedPoly>(L.poly_max));
                        // out of the deepest poly: -free_max . dir_max, clipped by the planes so far
                        const X m = Fp::neg(X(L.free_max));
                        CcCoord3d a;
                        a.x = F(m * L.dir_max.x);
                        a.y = F(m * L.dir_max.y);
                        a.z = F(m * L.dir_max.z);
                        const CcCoord3d d = con.AttemptMove(a);
                        obb.center.x = F(X(obb.center.x) + d.x);
                        obb.center.y = F(X(obb.center.y) + d.y);
                        obb.center.z = F(X(obb.center.z) + d.z);
                        CcCoord3d pn;
                        pn.x = F(Fp::neg(X(L.dir_max.x)));
                        pn.y = F(Fp::neg(X(L.dir_max.y)));
                        pn.z = F(Fp::neg(X(L.dir_max.z)));
                        con.AddPlane(pn);
                        const CcCoord3d& v = field<CcCoord3d>(car, 0x120c);
                        const X vn = (X(v.z) * L.dir_max.z + X(v.y) * L.dir_max.y) + X(L.dir_max.x) * v.x;
                        if (vn > X(peak)) peak = F(vn);  // ordered >
                        if (!(X(rest) >= X(0.99f))) {  // PUE1: below or NaN (PT-BR: a NaN skips it)
                            const pux::cc::CollidedPoly& q = *L.poly_max;
                            const X tx = X(q.contact.x) - obb.center.x;
                            const float ty = F(X(q.contact.y) - obb.center.y);  // PUE1 stores it (PT-BR: kept)
                            const float tz = F(X(q.contact.z) - obb.center.z);
                            CcCoord3d rp;  // the contact relative to the body's origin
                            rp.x = F(tx + off.x);
                            rp.y = F(X(ty) + off.y);
                            rp.z = F(X(tz) + off.z);
                            CcCoord3d nn;
                            nn.x = F(Fp::neg(X(q.free_dir.x)));
                            nn.y = F(Fp::neg(X(q.free_dir.y)));
                            nn.z = F(Fp::neg(X(q.free_dir.z)));
                            const float e = F((X(1.0f) - rest) * inv_n);
                            car.body.StaticCollision(rp, nn, e);
                        }
                        if (L.poly_max) delete ptr_as<PhCollidedPoly>(L.poly_max);
                        if (polys->GetCollision(obb, true) == 0) break;
                    }
                } while (L.count != 0);
            }
            // PUE1 (the end of 0x437670): the body follows the box: move by box centre - (off + pos);
            // the y and z sums are stored (fstp) before the subtraction, x stays on
            // the x87 stack (PT-BR keeps y there too).
            const X wx = X(off.x) + field<float>(car, 0x1190);
            const float wy = F(X(off.y) + field<float>(car, 0x1194));
            const float wz = F(X(off.z) + field<float>(car, 0x1198));
            const float dx = F(wx - obb.center.x);
            const X dy = X(wy) - obb.center.y;
            const X dz = X(wz) - obb.center.z;
            CcCoord3d mv;
            mv.x = F(Fp::neg(X(dx)));
            mv.y = F(Fp::neg(dy));
            mv.z = F(Fp::neg(dz));
            car_move<X>(car, mv);
            field<int32_t>(car, 0x124) = 0;
        }  // ~CcConstraint
        if (kill) env.restart(car, 1.0f);
    }
    // the peak speed into the walls (+0x1134), ordered >
    if (X(peak) > X(field<float>(car, 0x1134))) detail::mov32(&field<float>(car, 0x1134), &peak);
}

// 0x4371b0: this car against the other dynamic objects, then the world.
template <class X, class Env>
void vehicle_collide(Car& car, Env& env) {
    using Fp = pux::cc::Fpu<X>;
    using pux::cc::F;

    PhSphere sphere;
    car_sphere<X>(car, sphere);
    PhOBB obb;
    sphere.dynamic = false;
    sphere.follow = true;
    car_obb<X>(car, obb);
    obb.dynamic = false;
    obb.follow = true;

    env.collide_bodies(car, [&](const Body& b) {
        if (b.car == &car) return;
        if (!(b.car ? field<uint8_t>(*b.car, 0x64) != 0 : b.collidable)) return;
        if (Car* other = b.car) {
            PhSphere os;
            car_sphere<X>(*other, os);
            if (sphere.GetCollision(os)) {
                PhOBB ob;
                car_obb<X>(*other, ob);
                // D (Ghidra's unaff_EBX, unaff_EBP, pfVar16): centre to centre
                CcCoord3d D;
                D.x = F(X(sphere.center.x) - os.center.x);
                D.y = F(X(sphere.center.y) - os.center.y);
                D.z = F(X(sphere.center.z) - os.center.z);
                if (obb.GetCollisionAndFree(ob, D)) {
                    env.collide_ai_hit_car(car, *other);
                    // again along the first query's separation direction (negated)
                    D.x = F(Fp::neg(X(obb.dir.x)));
                    D.y = F(Fp::neg(X(obb.dir.y)));
                    D.z = F(Fp::neg(X(obb.dir.z)));
                    obb.GetCollisionAndFree(ob, D);  // result not tested
                    CcCoord3d M;
                    M.x = F(X(D.x) * obb.pen);
                    M.y = F(X(D.y) * obb.pen);
                    M.z = F(X(D.z) * obb.pen);
                    car_move<X>(car, M);
                    CcCoord3d va, vb;
                    const CcCoord3d& v1 = car_velocity(car, va);
                    const float vs = F((X(D.z) * v1.z + X(D.y) * v1.y) + X(D.x) * v1.x);
                    const CcCoord3d& v2 = car_velocity(*other, vb);
                    const float vo = F((X(D.z) * v2.z + X(D.y) * v2.y) + X(D.x) * v2.x);
                    const float m1 = F(car_mass<X>(car));
                    const X m2 = car_mass<X>(*other);
                    const X rel = X(vs) - vo;
                    if (!(rel >= X(0.0f))) {  // approaching; PUE1: test ah, 1; je: below or NaN (PT-BR jp: a NaN skipped)
                        const float j = F((rel * X(-2.0f)) / (X(1.0f) / m2 + X(1.0f) / X(m1)));
                        CcCoord3d p0{0.0f, 0.0f, 0.0f};
                        CcCoord3d J;
                        J.x = F(X(D.x) * j);
                        J.y = F(X(D.y) * j);
                        J.z = F(X(D.z) * j);
                        car_impulse<X>(car, p0, J);
                        const X nj = Fp::neg(X(j));
                        CcCoord3d p1{0.0f, 0.0f, 0.0f};
                        CcCoord3d K;
                        K.x = F(X(D.x) * nj);
                        K.y = F(X(D.y) * nj);
                        K.z = F(X(D.z) * nj);
                        car_impulse<X>(*other, p1, K);
                    }
                    vehicle_on_collide<X>(car, env, b);
                    vehicle_on_collide<X>(*other, env, Body::of(car));
                }
            }  // ~PhOBB, ~PhSphere
        }
        if (b.package) {
            PhSphere os;
            env.collide_body_sphere(b, os);
            if (sphere.GetCollision(os)) {
                vehicle_on_collide<X>(car, env, b);
                env.collide_body_on_collide(b, car);
            }
        }
        if (b.boost) {
            PhSphere os;
            env.collide_body_sphere(b, os);
            if (sphere.GetCollision(os)) {
                vehicle_on_collide<X>(car, env, b);
                env.collide_body_on_collide(b, car);
            }
        }
    });

    if (sphere.GetBspCollision()) {
        field<uint8_t>(car, 0x15d) = 1;
        vehicle_contact<X>(car, env, sphere.GetPolyList());
    } else {
        field<int32_t>(car, 0x128) = 0;
    }
}  // ~PhOBB, ~PhSphere

}  // namespace pux::pue1::vehicle
