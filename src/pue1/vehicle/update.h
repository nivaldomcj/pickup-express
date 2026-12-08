// 0x433f20, the car's 100 Hz update (vftable 0x43cb84 slot 2), ported from the
// assembly (analysis/pickup-exe/vehicle/asm/435250.raw) operation by operation;
// conventions in vehicle_impl.h. Ghidra's pseudocode of it is wrong in places
// (docs/game/vehicle.md); the assembly was followed.
//
// The sections, in the original's order:
//   1. saves the position, quaternion and R at entry (the rest snap and the room
//      trace use them); forward speed +0x148 = v.x R[6] + v.z R[8]
//   2. +0x113c decays by dt * 10 down to 0
//   3. gearbox (+0x134..+0x140): shift up above rec+0x6c * ratio, down below 0.3
//      times that, then a 40,000-tick lock; the lock counts down otherwise
//   4. no-contact timer +0x124: over 500,000 ticks, restart (env.restart, mode 0)
//   5. fuel: distance |speed| dt, odometer +0x1130; burns only in game mode 1
//      with the engine on (fuel term kept for 13.)
//   6. boost timer +0x12c counts down; the camera zoom (game +0x12b0)
//   7. engine force +0x144 (0 when the driver's restart is pending or the
//      engine is off), the boost (momentum x 1.1 once, force x 1.2), the
//      coasting +0x158 and braking +0x159 flags
//   8. steering: target +0x150, smoothed angle +0x154 (digital pair or analog)
//   9. whether every wheel touches the ground (for 12.); v and P before the
//      step, with y times 5
//  10. EulerODE, CalcAuxiliary, ResetForceAndTorque; the room trace (PhLine from
//      the entry position to the new one) writes +0x123c
//  11. gravity (ApplyForce, integrated next step); +0x15c/+0x15d cleared; the
//      collision (vehicle_collide, collide.h)
//  12. the rest snap: coasting (or engine off), no object touched, all wheels
//      down, |(v.x, 5 v.y, v.z)| < 0.5 and |(P.x, 5 P.y, P.z)| < 2000 before the
//      step: the entry position, quaternion and R come back and v = 0
//  13. consumption history (+0x164..+0x1100, the newest at +0x1100)
//  14. wheel spin/slip decay and the wheel visuals (when the model exists)
//  15. refuelling at a pump within 5 m (+0x15e), paid with the driver's money
//  16. the camera, for the player's car
//
// ---- The Env contract (members this part calls) ----------------------------
//
//   void  env.restart(Car& car, float mode)
//         0x42b720(car.driver, mode), a thiscall on the driver. mode 0.0: restart
//         now; the game handles it synchronously (0x41cd80: spawn point, then
//         the car's slot +0x14 0x433020 teleports the body in the middle of this
//         update). mode 1.0 (wheels.h, kill surface): arm the countdown (driver
//         +0x2c = 1, +0x30 = 100,000). Only mode 0 is called here.
//   int   env.update_game_mode()
//         game (+0x10) +0x2a0: fuel burns only when it is 1.
//   float& env.update_camera_zoom()
//         game +0x12b0, read-modify-write (every car writes it, not only the
//         player's).
//   int   env.update_gear_count()            .data 0x442568 (2 in the PT-BR exe)
//   float env.update_gear_ratio(int i)       .data 0x443a20[i] ({0.5, 1.0})
//         The gear table: initialised data, not seen written; read through env
//         so the harness can supply the captured values.
//   template <class X>
//   void  env.update_wheel_node(Car& car, Wheel& w, X spin_step, bool steered, float steer)
//         The visual part of the wheel loop (0x435cdf..0x435d5a), called for a
//         wheel whose node (+0x0c) is set while the car's model node (+0x1248)
//         is: on the wheel's CcSrtNode, +0xd0 = F(X(+0xd0) - spin_step) (spin
//         angle; spin_step = dt * w+0x18 as it was before this step's decay,
//         unrounded); if steered (type 0 or 2), +0xd4 = steer (the raw +0x154);
//         then CcSrtNode::NotifyChange. The wheel's own +0x18/+0x1c are already
//         updated when it is called.
//   void* env.update_next_pump(Car& car, void* pump)
//         0x42d1e0(level, pump): pump == nullptr gives the head of the level's
//         fuel-pump list (level +0x1c4), else the next one (pump +8); nullptr at
//         the end. The handle is the env's.
//   bool  env.update_pump_position(void* pump, CcPosition& out)
//         0x430140(pump, &out): false when the pump has no node (pump +4);
//         else out = the node's position (+0x84) and room, true. (The original
//         also copies 11 dwords to out+0x10: past the CcPosition, unused here.)
//   float env.update_fuel_price(Car& car)    level (+0x60) +0x140, per fuel unit
//   void  env.update_money_message(Car& car) 0x42b820(car.driver): the money
//         message (0x1c) after paying for fuel (no physics).
//   void  env.update_camera(Car& car)        0x4390a0(this, 0), the camera; called
//         only when car.player (game +0x12e0 == this).
//
// What the update reads in the car beside its own fields: car.record (rec<>),
// car.driver (+0x2c restart pending, +0x4c money, read-modify-write), the
// wheels' +0x10 type, +0x14 contact, +0x18/+0x1c (written), car.room (written
// by the room trace), and +0x1248 (the model node) as a raw 32-bit dword: only
// whether it is non-zero matters.
#pragma once

#include "cc/ccphys.h"
#include "cc/ccphys_impl.h"
#include "cc/ph.h"
#include "cc/srtnode.h"
#include "vehicle/vehicle.h"

namespace pux::pue1::vehicle {

namespace update_detail {

template <class X>
inline X absx(X v) {  // fabs
    if constexpr (sizeof(X) > 8)
        return __builtin_fabsl(v);
    else if constexpr (sizeof(X) == 8)
        return __builtin_fabs(v);
    else
        return __builtin_fabsf(v);
}

// +0x164..+0x1100 shifted down one dword (rep movsd of 999 dwords, upwards;
// a plain loop in the freestanding build, which has no memmove).
inline void shift_history(uint8_t* raw) {
#ifdef PUX_SUBST
    volatile uint32_t* d = reinterpret_cast<volatile uint32_t*>(raw + 0x164);
    const uint32_t* s = reinterpret_cast<const uint32_t*>(raw + 0x168);
    for (unsigned i = 0; i < 999; ++i) d[i] = s[i];
#else
    __builtin_memmove(raw + 0x164, raw + 0x168, 999 * 4);
#endif
}

inline int32_t sub_ticks(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
inline int32_t add_ticks(int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); }

// The car's slot +0x20 (0x4322a0): R (+0x11c4) as a CcMatrixRot, through
// CcMatrixRot::operator=(Cc3Matrix&) (which orthonormalises it).
inline CcMatrixRot rotation(Car& car) {
    CcMatrixRot m;
    m = field<Cc3Matrix>(car, 0x11c4);
    return m;
}

}  // namespace update_detail

template <class X, class Env>
void vehicle_update(Car& car, Env& env) {
    using pux::cc::F;
    using Fp = pux::cc::Fpu<X>;
    using update_detail::absx;
    auto f = [&car](unsigned off) -> float& { return field<float>(car, off); };
    auto i32 = [&car](unsigned off) -> int32_t& { return field<int32_t>(car, off); };
    auto u32 = [&car](unsigned off) -> uint32_t& { return field<uint32_t>(car, off); };
    auto u8 = [&car](unsigned off) -> uint8_t& { return field<uint8_t>(car, off); };
    auto r = [&car](unsigned off) -> float { return rec<float>(car, off); };
    Driver& driver = *pux::pue1::vehicle::driver(car);
    // PUE1's equality tests (test ah, 0x40): equal or unordered.
    const auto equ = [](float a, float b) { return X(a) == X(b) || a != a || b != b; };
    // No throttle, brake or steering input (0x4343b9 and 0x43463b): PUE1 takes a
    // NaN throttle or brake as zero, a NaN steer as off-centre.
    const auto idle_input = [&](Car&) {
        return equ(f(0x104), 0.0f) && equ(f(0x108), 0.0f) && f(0x118) > -0.1f && !(f(0x118) >= 0.1f);
    };

    // ---- 1. entry state (dword copies) and the forward speed ---------------
    uint32_t pos0[3], rot0[4];                          // [esp+0x38], [esp+0x44]
    detail::copy(pos0, &field<uint32_t>(car, 0x1190), sizeof pos0);
    detail::copy(rot0, &field<uint32_t>(car, 0x119c), sizeof rot0);
    Cc3Matrix R0;                                       // [esp+0xf4] (rep movsd)
    detail::copy(R0.m, &field<float>(car, 0x11c4), sizeof R0.m);
    {
        const float r6 = f(0x11dc), r8 = f(0x11e4);     // [esp+0x28], [esp+0x30]
        const float vx = f(0x120c), vz = f(0x1214);     // [esp+0x1c], [esp+0x24]
        f(0x148) = F(X(r8) * vz + X(vx) * r6);  // PUE1: fstp, the stored speed compared below
        const X speed = X(f(0x148));

        // ---- 2. +0x113c decay ------------------------------------------------
        if (f(0x113c) > 0.0f) f(0x113c) = F(X(f(0x113c)) - X(f(0x50)) * X(10.0f));
        if (!(f(0x113c) >= 0.0f)) u32(0x113c) = 0;  // PUE1: below or NaN

        // ---- 3. gearbox ------------------------------------------------------
        if (i32(0x140) == 0) {
            const X thr = X(r(0x6c)) * f(0x138);
            bool up = false;
            if (!(thr >= speed)) {  // PUE1: fcom; test ah, 1: a NaN shifts up too
                const int32_t g = i32(0x134) + 1;
                if (g < env.update_gear_count()) {
                    i32(0x134) = g;
                    u32(0x13c) = u32(0x138);
                    f(0x138) = env.update_gear_ratio(g);
                    i32(0x140) = 40000;
                    up = true;
                }
            }
            if (!up && thr * X(0.3f) > speed) {  // also reached when the top gear blocks the shift up
                const int32_t g = i32(0x134);
                if (g > 0) {
                    i32(0x134) = g - 1;
                    u32(0x13c) = u32(0x138);
                    f(0x138) = env.update_gear_ratio(g - 1);
                    i32(0x140) = 40000;
                }
            }
        } else {
            i32(0x140) = update_detail::sub_ticks(i32(0x140), i32(0x40));
            if (i32(0x140) < 0) i32(0x140) = 0;
        }
    }

    // ---- 4. no-contact timer -------------------------------------------------
    i32(0x124) = update_detail::add_ticks(i32(0x124), i32(0x40));
    if (i32(0x124) > 500000) {
        i32(0x124) = 0;
        env.restart(car, 0.0f);
    }

    // ---- 5. fuel -------------------------------------------------------------
    X load = !(f(0x104) >= f(0x108)) ? X(f(0x108)) : X(f(0x104));  // the larger; PUE1: NaN brake
    load = load + absx(X(f(0x118)));
    if (load > X(1.0f))
        load = X(1.0f);
    else if (!(load >= X(0.0f)))  // PUE1: below or NaN
        load = X(0.0f);
    const float dist = F(absx(X(f(0x148))) * f(0x50));   // [esp+0x20]
    const float term = F((X(dist) * r(0x68)) * load);      // [esp+0x1c]; PUE1: no PT-BR x 1.1
    f(0x1130) = F(X(dist) + f(0x1130));
    if (env.update_game_mode() == 1 && (field<uint8_t>(driver, 0x2c) | u8(0x15a)) == 0) {
        if (f(0x1128) > 0.0f) {
            f(0x112c) = F(X(term) + f(0x112c));
            f(0x1128) = F(X(f(0x1128)) - term);
        } else {
            u32(0x1128) = 0;
        }
    }

    // ---- 6. boost timer, camera zoom -----------------------------------------
    i32(0x12c) = update_detail::sub_ticks(i32(0x12c), i32(0x40));
    if (i32(0x12c) < 0) i32(0x12c) = 0;
    {
        float& zoom = env.update_camera_zoom();
        zoom = F((X(f(0x11c)) * f(0x50) - X(f(0x120)) * f(0x50)) * X(10.0f) + zoom);
        if (!(zoom >= 5.0f))  // PUE1: below or NaN
            zoom = 5.0f;
        else if (zoom > 75.0f)
            zoom = 75.0f;
    }

    // ---- 7. engine force, boost, coasting and braking flags ------------------
    if ((field<uint8_t>(driver, 0x2c) | u8(0x15a)) != 0) {
        u32(0x144) = 0;
        u8(0x158) = 0;
        u8(0x159) = 1;
    } else {
        const int32_t boost = i32(0x12c);
        X top = X(r(0x6c));
        if (boost != 0) top = top * X(1.2f);
        bool drive;
        // PUE1: the reverse limit and the 10 m/s test below or NaN
        if (f(0x1128) > 0.0f && top > X(f(0x148)) && !(top * X(-0.5f) >= X(f(0x148))) && i32(0x140) == 0)
            drive = true;
        else
            drive = !(absx(X(f(0x148))) >= 10.0);  // f64 10.0 (0x43cbf0)
        if (drive) {
            const float axis = f(0x118);
            const X fwd = (axis > 0.0f ? X(axis) : X(0.0f)) + f(0x104);
            const X back = !(axis >= 0.0f) ? X(axis) : X(0.0f);  // PUE1: below or NaN
            f(0x144) = F(fwd * r(0xdc) - (X(f(0x108)) - back) * r(0xe0));
        } else {
            u32(0x144) = 0;
        }
        if (boost != 0) {
            if (u8(0x130)) {
                f(0x11ac) = F(X(f(0x11ac)) * X(1.1f));
                f(0x11b0) = F(X(f(0x11b0)) * X(1.1f));
                f(0x11b4) = F(X(f(0x11b4)) * X(1.1f));
                u8(0x130) = 0;
            }
            f(0x144) = F(X(f(0x144)) * X(1.2f));
        }
        u8(0x158) = idle_input(car) ? 1 : 0;
        bool braking;  // PUE1: the reverse tests below or NaN
        if (f(0x148) > 0.0f && (f(0x108) > f(0x104) || !(f(0x118) >= 0.0f)))
            braking = true;
        else if (!(f(0x148) >= 0.0f) && (f(0x104) > f(0x108) || f(0x118) > 0.0f))
            braking = true;
        else
            braking = false;
        u8(0x159) = braking ? 1 : 0;
    }

    // ---- 8. steering ---------------------------------------------------------
    if (equ(f(0x114), 0.0f)) {  // PUE1: equal or unordered
        const X target = (X(f(0x110)) - f(0x10c)) * X(0.5f);
        f(0x150) = F(target);
        if (!(target >= X(-0.5f)))  // compared unrounded (fcom before fst); PUE1: below or NaN
            f(0x150) = -0.5f;
        else if (target > X(0.5f))
            f(0x150) = 0.5f;
        const bool fast = f(0x148) > r(0x70);
        X k = X(0.0f);
        if (fast) {
            k = X(1.0f) - (X(f(0x148)) - r(0x70)) / (X(r(0x74)) - r(0x70));
            if (!(k >= X(0.3f))) k = X(0.3f);  // PUE1: below or NaN
        }
        X e = (X(f(0x150)) - f(0x154)) * r(0xe4);
        if (fast) e = e * k;  // (PUE1 has no PT-BR 5x return towards the centre)
        f(0x154) = F(e + f(0x154));
        if (!(f(0x154) >= -0.5f))  // PUE1: below or NaN
            f(0x154) = -0.5f;
        else if (f(0x154) > 0.5f)
            f(0x154) = 0.5f;
    } else {
        const X a = X(f(0x114)) * X(0.5f);
        f(0x150) = F(a);
        f(0x154) = F(a);
    }

    // ---- 9. all wheels down; v and P before the step -------------------------
    uint8_t all_down = 1;  // bl: AND of the wheels' contact bytes
    for (Wheel* w = first_wheel(car); w; w = next_wheel(car, *w)) all_down &= field<uint8_t>(*w, 0x14);
    float v5[3], p5[3];  // (v.x, 5 v.y, v.z), (P.x, 5 P.y, P.z)
    v5[0] = f(0x120c);
    v5[1] = F(X(f(0x1210)) * X(5.0f));
    v5[2] = f(0x1214);
    p5[0] = f(0x11ac);
    p5[1] = F(X(f(0x11b0)) * X(5.0f));
    p5[2] = f(0x11b4);

    // ---- 10. PUE1 (0x43462d): the rest snap before the step ----------------
    // At rest (no input, or +0x15a; not +0x15c; every wheel down; |v5| < 0.5 and
    // |p5| < 2000, both below or NaN), the entry state is put back, v = 0,
    // +0x15d = +0x15c = 0, +0x124 = 0, and the step, gravity and collision are
    // skipped (PT-BR steps and collides first, then snaps back).
    bool rest = (u8(0x15a) || idle_input(car)) && !u8(0x15c) && all_down;
    if (rest) {
        const X vm = Fp::sqrt((X(v5[1]) * v5[1] + X(v5[2]) * v5[2]) + X(v5[0]) * v5[0]);
        rest = !(vm >= X(0.5f));
    }
    if (rest) {
        const X pm = Fp::sqrt((X(p5[1]) * p5[1] + X(p5[2]) * p5[2]) + X(p5[0]) * p5[0]);
        rest = !(pm >= X(2000.0f));
    }
    if (rest) {
        detail::copy(&field<uint32_t>(car, 0x1190), pos0, sizeof pos0);
        detail::copy(&field<uint32_t>(car, 0x119c), rot0, sizeof rot0);
        field<Cc3Matrix>(car, 0x11c4) = R0;  // Cc3Matrix::operator=
        u32(0x120c) = 0;
        u32(0x1210) = 0;
        u32(0x1214) = 0;
        u8(0x15d) = 0;
        u8(0x15c) = 0;
        i32(0x124) = 0;
    } else {
        // ---- 11. the step and the room trace ---------------------------------
        car.body.EulerODE(f(0x50));
        car.body.CalcAuxiliary();
        car.body.ResetForceAndTorque();
        {
            PhLine line;
            detail::copy(&line.start, pos0, sizeof pos0);
            detail::copy(&line.end, &field<uint32_t>(car, 0x1190), sizeof line.end);
            line.room = room(car);
            line.dynamic = false;
            line.follow = true;
            room(car) = line.GetPortalBspCollision();
        }

        // ---- 12. gravity, then the collision ---------------------------------
        {
            CcCoord3d force;
            force.x = 0.0f;
            force.y = F(X(r(0x60)) * f(0xe0));
            force.z = 0.0f;
            const float px = r(0xa8), py = r(0xac), pz = r(0xb0);
            const CcMatrixRot m = update_detail::rotation(car);
            const X ry = (X(py) * m.m[4] + X(pz) * m.m[7]) + X(px) * m.m[1];
            const X rz = (X(py) * m.m[5] + X(pz) * m.m[8]) + X(px) * m.m[2];
            const X rx = (X(py) * m.m[3] + X(pz) * m.m[6]) + X(px) * m.m[0];
            CcCoord3d at;
            at.x = F(rx);
            at.y = F(ry);
            at.z = F(rz);
            car.body.ApplyForce(force, at, 0);
        }
        u8(0x15d) = 0;
        u8(0x15c) = 0;
        vehicle_collide<X>(car, env);
    }

    // ---- 13. consumption history ---------------------------------------------
    update_detail::shift_history(car.raw);  // rep movsd, upwards
    if (dist > 0.0f)
        f(0x1100) = F(X(term) / dist / r(0x68));
    else
        u32(0x1100) = 0;

    // ---- 14. wheel spin/slip decay, wheel visuals ----------------------------
    if (u32(0x1248) != 0) {
        for (Wheel* wp = first_wheel(car); wp; wp = next_wheel(car, *wp)) {
            Wheel& w = *wp;
            if (!wheel_node(w)) continue;
            const X spin_step = X(f(0x50)) * field<float>(w, 0x18);
            field<float>(w, 0x18) = F(X(field<float>(w, 0x18)) - X(f(0x50)) * field<float>(w, 0x18));
            field<float>(w, 0x1c) = F(X(field<float>(w, 0x1c)) - (X(f(0x50)) * field<float>(w, 0x1c)) * X(5.0f));
            const int32_t type = field<int32_t>(w, 0x10);
            env.update_wheel_node(car, w, spin_step, type == 0 || type == 2, f(0x154));
        }
    }

    // ---- 15. refuelling --------------------------------------------------------
    // The car's slot +0x18 (0x432a50): the centre of mass in the world,
    // R-transposed (-rec+0x9c) + position (its room, also written, is not used).
    CcCoord3d com;
    {
        CcPosition local;
        CcCoord3d c;
        c.x = F(Fp::neg(X(r(0x9c))));
        c.y = F(Fp::neg(X(r(0xa0))));
        c.z = F(Fp::neg(X(r(0xa4))));
        local = c;  // CcPosition::operator=(CcCoord3d&)
        const CcMatrixRot m = update_detail::rotation(car);
        const CcCoord3d& q = local.pos;
        const X ry = (X(q.y) * m.m[4] + X(q.z) * m.m[7]) + X(q.x) * m.m[1];
        const X rz = (X(q.y) * m.m[5] + X(q.z) * m.m[8]) + X(q.x) * m.m[2];
        const X rx = (X(q.y) * m.m[3] + X(q.z) * m.m[6]) + X(q.x) * m.m[0];
        com.x = F(rx + f(0x1190));
        com.y = F(ry + f(0x1194));
        com.z = F(rz + f(0x1198));
    }
    u8(0x15e) = 0;
    for (void* pump = env.update_next_pump(car, nullptr); pump; pump = env.update_next_pump(car, pump)) {
        CcPosition at;
        if (!env.update_pump_position(pump, at)) continue;
        const X dx = X(com.x) - at.pos.x;
        const X dy = X(com.y) - at.pos.y;
        const X dz = X(com.z) - at.pos.z;
        if ((dz * dz + dy * dy) + dx * dx > X(25.0f)) continue;  // NaN refuels
        float& money = field<float>(driver, 0x4c);
        const float price = env.update_fuel_price(car);
        X amount = X(f(0x50)) * X(10.0f);
        const float affordable = F(X(money) / price);  // [esp+0xc]
        if (amount > X(affordable)) amount = X(affordable);
        if (amount + f(0x1128) > X(100.0f)) amount = X(100.0f) - f(0x1128);
        if (amount == X(0.0f) || amount != amount) break;  // PUE1: equal or unordered; negative amounts go through
        f(0x1128) = F(amount + f(0x1128));
        money = F(X(money) - X(price) * amount);
        env.update_money_message(car);
        if (f(0x1128) >= 100.0f) {
            f(0x1128) = 100.0f;
            break;
        }
        u8(0x15e) = 1;
    }

    // ---- 16. camera ------------------------------------------------------------
    if (is_player(car)) env.update_camera(car);
}

}  // namespace pux::pue1::vehicle
