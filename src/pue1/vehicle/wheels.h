// 0x437e20: the wheel forces (thiscall, the PhCollidedPolyList* of the world
// contact as its one stack argument, ret 4), ported from the assembly
// operation by operation (vehicle_impl.h has the conventions). Stack slots of
// the original are named @0x.. (offsets from esp after the prologue).
//
// Per wheel, in list order:
//   1. the suspension ray: start S = R·(attach − CoM) + pos, end
//      E = R·(attach − CoM + suspension) + pos (R: the car's slot +0x20,
//      0x4322a0, a CcMatrixRot made from the body's R, ortho-normalised);
//      PhCollidedPolyList::GetCollision(S, E). No hit: the wheel's visual
//      node back to its rest y, the skid mark ended if the wheel was touching,
//      +0x14 = 0, next wheel.
//   2. the contact: D = E − S, its unit vector U, t and the hit normal n from
//      the list, the contact point C = D·t + R·(attach − CoM) (relative to the
//      body's position), V = GetPointVel(C).
//   3. the spring: Fn = sqrt(t)·(V·U)·mass·8 + (1 − t)·rec+0xd8·mass;
//      ApplyForce(−U·Fn, C) at once when Fn > 0 (PUE1: before the materials,
//      so a kill surface does not stop it; PT-BR applies it after them and
//      only without a kill surface); grip G = min(Fn / (3·mass), 1) (0 when Fn
//      is not positive), times every hit polygon's material +0x58 (material
//      +0x54 = 0x0f: the kill flag).
//   4. type 3 (slide only): ApplyForce(−rec+0xb4·mass·G · unit tangent of
//      (V + v), C) when that tangent is long enough. Else:
//   5. forward (R row 2) and side (R row 0) axes, rotated by −steer about
//      R row 1 for steered wheels (types 0, 2), projected onto the contact
//      plane and normalised; spin +0x18 = V·forward / radius, slip peak
//      +0x1c = max(+0x1c, |Δspin|); ApplyForce(∓rec+0xb8·mass·k·G · side)
//      (k = rec+0xc4 if steered, else 1); coasting (+0x158): rolling,
//      rec+0xc0; else braking (+0x159): rec+0xbc, along forward; engine force
//      +0x144 ≠ 0 on driven wheels (types 1, 2): a damping along forward
//      (−(forward·v)·rec+0xc8·mass), then forward rotated again by −steer and
//      ApplyForce(+0x144·mass·G · forward).
//   6. skid marks (visual; PUE1 draws them on a kill surface too, PT-BR not),
//      adding the intensity to +0x14c; every hit ends with +0x14 = 1, car
//      +0x124 = 0.
// PUE1's roundings differ from PT-BR's in B.y, Q.x's order, C, the slide's
// tangent and the axes' projections; its length tests skip on a NaN; its force
// products multiply in its own order (G first). Re-read 2026-12-08 (10.4.5).
// After the wheels: the kill flag requests a restart (0x42b720(driver, 1.0)).
// The original returns !kill in al; its caller (0x437670) ignores it.
//
// The Env members this part calls:
//
//   void env.wheels_suspension(Car& car, Wheel& w, float y)
//       The wheel's visual node: w.node (CcSrtNode) +0x98 = y, then
//       CcSrtNode::NotifyChange (0x439486..0x43948f, 0x43a251..0x43a25d).
//       Called only when w.node is set.
//   void env.wheels_skid(Car& car, Wheel& w, float intensity)
//       A skid-mark point (0x43a140..0x43a185, 0x43a1bf..0x43a211): the car's
//       slot +0x18 (0x432a50: a CcPosition at R·(−CoM) + pos, room +0x123c),
//       w.node->GetWorldRelation(), that position's SetPosAndTracePortals(
//       node world translation (node +0x84), 0), then, if w.skid is set,
//       0x4309c0(w.skid, &position, intensity) (which clamps intensity to
//       0..1). Called whether w.skid is set or not. In the second case
//       (slip peak over 10) the original calls GetWorldRelation even when
//       w.node is 0 (a crash there): the env must cope with w.node == 0.
//   void env.wheels_skid_end(Car& car, Wheel& w)
//       0x430eb0(w.skid): ends the current skid mark. Called only when w.skid
//       is set.
//   void env.restart(Car& car, float mode)
//       0x42b720(car.driver, mode) (shared with update.h); here mode = 1.0:
//       arms the restart countdown (kill surface).
#pragma once

#include "cc/ccphys_impl.h"
#include "cc/mesh.h"
#include "cc/objpoly.h"
#include "cc/ph.h"
#include "vehicle/vehicle.h"

namespace pux::pue1::vehicle {

namespace wheels_detail {
template <class X>
inline X fabsx(X v) {  // fabs
    if constexpr (sizeof(X) > 8)
        return __builtin_fabsl(v);
    else if constexpr (sizeof(X) == 8)
        return __builtin_fabs(v);
    else
        return __builtin_fabsf(v);
}
}  // namespace wheels_detail

template <class X, class Env>
void vehicle_wheels(Car& car, Env& env, PhCollidedPolyList* polys) {
    using pux::cc::F;
    using Fp = pux::cc::Fpu<X>;
    const auto cf = [&car](unsigned off) -> float { return field<float>(car, off); };
    const auto rf = [&car](unsigned off) -> float { return rec<float>(car, off); };
    // .rdata f32 constants
    constexpr float k0 = 0.0f;     // 0x43c500
    constexpr float k1 = 1.0f;     // 0x43c530
    constexpr float k3 = 3.0f;     // 0x43c55c
    constexpr float k8 = 8.0f;     // 0x43c940
    constexpr float k10 = 10.0f;   // 0x43c544
    constexpr float kTiny = 0.001f;  // 0x43ca94
    constexpr float kSkid = 0.1f;  // 0x43c928
    constexpr float kSkidMin = 0.2f;  // 0x43c8f4
    constexpr float kSlip = 0.04f;    // 0x43c904
    // PUE1's length tests (fcom 1.0; test ah, 0x40; jne): equal or unordered skips.
    const auto equ = [](X a, X b) { return a == b || a != a || b != b; };

    bool kill = false;                  // @0x13
    field<uint32_t>(car, 0x14c) = 0;    // skid intensity sum

    for (Wheel* wp = first_wheel(car); wp; wp = next_wheel(car, *wp)) {
        Wheel& w = *wp;
        const auto wf = [&w](unsigned off) -> float& { return field<float>(w, off); };

        // A = attach − CoM (@0xa0), B = A + suspension (@0xb4): x and y of B
        // from the unrounded differences, z from the stored one (@0x2b4).
        const float Ax = F(X(wf(0x2c)) - rf(0x9c));
        const float Ay = F(X(wf(0x30)) - rf(0xa0));
        const float Az = F(X(wf(0x34)) - rf(0xa4));
        const X ax = X(wf(0x2c)) - rf(0x9c);
        const X ay = X(wf(0x30)) - rf(0xa0);
        const float az_s = F(X(wf(0x34)) - rf(0xa4));
        const float Bx = F(ax + wf(0x3c));
        const float By = F(X(Ay) + wf(0x40));  // PUE1: the stored A.y (PT-BR: unrounded)
        const float Bz = F(X(az_s) + wf(0x44));
        (void)ay;

        // Slot +0x20 (0x4322a0): CcMatrixRot = R (+0x11c4), ortho-normalised (@0xd8).
        CcMatrixRot M;
        M = car.body.R;
        const float* m = M.m;

        const float Ry = F((X(m[7]) * Az + X(m[4]) * Ay) + X(m[1]) * Ax);  // @0x14
        const float Rz = F((X(m[8]) * Az + X(m[5]) * Ay) + X(m[2]) * Ax);  // @0x18
        const float Rx = F((X(m[0]) * Ax + X(m[6]) * Az) + X(m[3]) * Ay);  // @0x1a8
        const float Qy = F((X(m[7]) * Bz + X(m[4]) * By) + X(m[1]) * Bx);  // @0xac
        const float Qz = F((X(m[8]) * Bz + X(m[5]) * By) + X(m[2]) * Bx);  // @0xb0
        const X qx = (X(m[6]) * Bz + X(m[3]) * By) + X(m[0]) * Bx;  // PUE1's order
        const float Qx = F(qx);  // @0x238 (fst; E.x uses the unrounded value)

        CcCoord3d E{F(qx + cf(0x1190)), F(X(Qy) + cf(0x1194)), F(X(Qz) + cf(0x1198))};  // @0x214
        CcCoord3d S{F(X(Rx) + cf(0x1190)), F(X(Ry) + cf(0x1194)), F(X(Rz) + cf(0x1198))};  // @0x220

        if (!polys->GetCollision(S, E)) {  // 0x43a24a
            if (wheel_node(w)) env.wheels_suspension(car, w, wf(0x24));
            if (wheel_skid(w) && field<uint8_t>(w, 0x14)) env.wheels_skid_end(car, w);
            field<uint8_t>(w, 0x14) = 0;
            continue;
        }

        // ---- the contact (0x4393cb) ----
        const float Dx = F(X(Qx) - Rx);  // @0x108 (@0x50, @0xc0)
        const float Dy = F(X(Qy) - Ry);  // @0x104 (@0x54, @0xc4)
        const float Dz = F(X(Qz) - Rz);  // @0x5c (@0x58, @0xc8)
        const float t = pux::cc::field<float>(polys, 0x1c);  // @0x40
        const float nx = pux::cc::field<float>(polys, 0x10);  // @0x44
        const float ny = pux::cc::field<float>(polys, 0x14);  // @0x48
        const float nz = pux::cc::field<float>(polys, 0x18);  // @0x4c

        if (wheel_node(w)) {
            const X len = Fp::sqrt((X(Dz) * Dz + X(Dy) * Dy) + X(Dx) * Dx);
            env.wheels_suspension(car, w, F(len * (X(k1) - t) + wf(0x24)));
        }

        float U[3] = {Dx, Dy, Dz};  // @0xc0
        {
            const X l2 = (X(Dz) * Dz + X(Dy) * Dy) + X(Dx) * Dx;
            if (!equ(l2, X(k1))) {
                const X inv = X(k1) / Fp::sqrt(l2);
                U[0] = F(X(Dx) * inv);
                U[1] = F(X(U[1]) * inv);
                U[2] = F(X(U[2]) * inv);
            }
        }

        // C = D·t + R·(attach − CoM) (@0x60); PUE1: x unrounded, y and z through
        // the stored D·t (PT-BR the other way round)
        const X dxt = X(Dx) * t;
        const float dyt = F(X(Dy) * t);
        const float dzt = F(X(Dz) * t);
        CcCoord3d C{F(dxt + Rx), F(X(dyt) + Ry), F(X(dzt) + Rz)};
        const CcCoord3d V = car.body.GetPointVel(C);  // @0x34

        float W[3] = {F(X(Rx) - Qx), F(X(Ry) - Qy), F(X(Rz) - Qz)};  // @0x60 = −D

        // ---- the spring (0x4395e5) ----
        X fs = Fp::sqrt(X(t)) * ((X(V.z) * U[2] + X(V.y) * U[1]) + X(U[0]) * V.x);
        fs = fs * cf(0xe0) * X(k8);
        fs = fs + (X(k1) - t) * rf(0xd8) * cf(0xe0);
        // PUE1 (0x4383b6): the spring force at once when fs > 0 (unrounded, ordered),
        // before the materials (a kill surface does not stop it; PT-BR after them,
        // only without a kill surface).
        const float Fn = F(fs);  // @0x24
        X num = X(k0);
        if (fs > X(k0)) {
            const X l2 = (X(W[2]) * W[2] + X(W[1]) * W[1]) + X(W[0]) * W[0];
            const X k = equ(l2, X(k1)) ? X(Fn) : X(Fn) / Fp::sqrt(l2);
            CcCoord3d f{F(k * W[0]), F(X(W[1]) * k), F(X(W[2]) * k)};  // @0xdc
            car.body.ApplyForce(f, C, 0);
            num = X(Fn);
        }
        const X g = num / (X(cf(0xe0)) * k3);
        float G = F(g);  // @0x18
        if (g > X(k1)) G = 1.0f;

        for (PhCollidedPoly* p = polys->GetNextPoly(nullptr); p; p = polys->GetNextPoly(p)) {
            if (!pux::cc::byte_of(p, 0x80)) continue;
            CcObjPolygon* op = p->poly;
            if (!op) continue;
            CcPolygon* mp = op->GetMeshPoly();
            if (!mp) continue;
            CcMaterial* mat = mp->material;
            if (!mat) continue;
            if (mat->unknown_54 == 0x0f) kill = true;
            G = F(X(G) * mat->unknown_58);
        }


        const int32_t type = field<int32_t>(w, 0x10);
        if (type == 3) {
            // ---- slide only (0x43977d) ----
            const X a = X(V.x) + cf(0x120c);
            const float b = F(X(V.y) + cf(0x1210));  // @0x140 (PUE1 stores it)
            const float c = F(X(V.z) + cf(0x1214));  // @0x144
            const X dn = (X(nz) * c + X(ny) * b) + X(nx) * a;
            const float nxdn = F(X(nx) * dn);  // @0x19c (PUE1 stores it)
            const float nydn = F(X(ny) * dn);  // @0x1dc
            const float nzdn = F(X(nz) * dn);  // @0x1e0
            const float Tx = F(a - X(nxdn));   // @0x90
            const float Ty = F(X(b) - nydn);   // @0x94
            const float Tz = F(X(c) - nzdn);   // @0x80
            float Tn[2] = {Tx, Ty};            // @0xcc, @0xd0
            const X l2 = (X(Tz) * Tz + X(Ty) * Ty) + X(Tx) * Tx;
            if (l2 > X(kTiny)) {
                X tz;
                if (!equ(l2, X(k1))) {
                    const X inv = X(k1) / Fp::sqrt(l2);
                    Tn[0] = F(X(Tx) * inv);
                    Tn[1] = F(X(Tn[1]) * inv);
                    tz = inv * X(Tz);  // not stored back
                } else {
                    tz = X(Tz);
                }
                const X s = Fp::neg(X(G) * rf(0xb4) * cf(0xe0));  // PUE1's order
                CcCoord3d f{F(X(Tn[0]) * s), F(X(Tn[1]) * s), F(tz * s)};  // @0x1b4
                car.body.ApplyForce(f, C, 0);
            }
            field<uint8_t>(w, 0x14) = 1;
            field<int32_t>(car, 0x124) = 0;
            continue;
        }

        // ---- the wheel's axes (0x43993b) ----
        CcCoord3d fw{m[6], m[7], m[8]};  // @0x1c forward
        CcCoord3d sd{m[0], m[1], m[2]};  // @0x28 side
        float ksteer = 1.0f;             // @0x9c
        if (type == 0 || type == 2) {
            ksteer = rf(0xc4);
            fw.RotateByVector(CcCoord3d{m[3], m[4], m[5]}, F(Fp::neg(X(cf(0x154)))));
            sd.RotateByVector(CcCoord3d{m[3], m[4], m[5]}, F(Fp::neg(X(cf(0x154)))));
        }
        {  // fw −= (fw·n) n, sd likewise; PUE1: x and y through the stored n·d, z unrounded
            const X d = (X(fw.z) * nz + X(fw.y) * ny) + X(fw.x) * nx;
            const float nxd = F(d * X(nx));  // @0x228
            const float nyd = F(X(ny) * d);  // @0x22c
            const X nzd = d * X(nz);
            fw.x = F(X(fw.x) - nxd);         // @0x6c
            fw.y = F(X(fw.y) - nyd);         // @0x70
            fw.z = F(X(fw.z) - nzd);         // @0x74
        }
        {
            const X d = (X(sd.z) * nz + X(sd.y) * ny) + X(sd.x) * nx;
            const float nxd = F(d * X(nx));  // @0x24c
            const float nyd = F(X(ny) * d);  // @0x250
            const X nzd = d * X(nz);
            sd.x = F(X(sd.x) - nxd);         // @0x84
            sd.y = F(X(sd.y) - nyd);         // @0x88
            sd.z = F(X(sd.z) - nzd);         // @0x8c
        }
        const auto normalize = [](CcCoord3d& v) {
            const X l2 = (X(v.z) * v.z + X(v.y) * v.y) + X(v.x) * v.x;
            if (!(l2 == X(k1) || l2 != l2)) {  // PUE1: equal or unordered skips
                const X inv = X(k1) / Fp::sqrt(l2);
                v.x = F(X(v.x) * inv);
                v.y = F(X(v.y) * inv);
                v.z = F(X(v.z) * inv);
            }
        };
        normalize(fw);
        normalize(sd);

        // ---- spin and slip peak (0x439c08) ----
        {
            const X spin = ((X(V.z) * fw.z + X(V.y) * fw.y) + X(fw.x) * V.x) / X(wf(0x38));
            const float dspin = F(wheels_detail::fabsx<X>(X(wf(0x18)) - spin));  // @0x5c
            wf(0x18) = F(spin);
            if (dspin > wf(0x1c)) wf(0x1c) = dspin;
        }

        // ---- lateral grip (0x439c4c) ----
        {
            const X d = (X(V.z) * sd.z + X(V.y) * sd.y) + X(sd.x) * V.x;
            X mag = X(ksteer) * rf(0xb8) * G * cf(0xe0);  // PUE1's order
            if (d > X(k0)) mag = Fp::neg(mag);
            CcCoord3d f{F(X(sd.x) * mag), F(X(sd.y) * mag), F(X(sd.z) * mag)};
            car.body.ApplyForce(f, C, 0);
        }

        // ---- rolling (coasting) or braking resistance (0x439d56) ----
        if (field<uint8_t>(car, 0x158) || field<uint8_t>(car, 0x159)) {
            const float coef = field<uint8_t>(car, 0x158) ? rf(0xc0) : rf(0xbc);
            const X d = (X(V.z) * fw.z + X(V.y) * fw.y) + X(fw.x) * V.x;
            X mag = X(G) * coef * cf(0xe0);  // PUE1's order
            if (d > X(k0)) mag = Fp::neg(mag);
            CcCoord3d f{F(X(fw.x) * mag), F(X(fw.y) * mag), F(X(fw.z) * mag)};
            car.body.ApplyForce(f, C, 0);
        }

        // ---- drive (0x438d11): engine force ≠ 0 (PUE1: a NaN skips too), driven wheels ----
        if (!equ(X(cf(0x144)), X(k0)) && (type == 1 || type == 2)) {
            const X q = ((Fp::neg(X(fw.z)) * cf(0x1214) + Fp::neg(X(fw.y)) * cf(0x1210)) +
                         Fp::neg(X(fw.x)) * cf(0x120c)) *
                        rf(0xc8) * cf(0xe0);
            CcCoord3d f{F(X(fw.x) * q), F(X(fw.y) * q), F(X(fw.z) * q)};  // @0x1e4
            car.body.ApplyForce(f, C, 0);
            fw.RotateByVector(CcCoord3d{m[3], m[4], m[5]}, F(Fp::neg(X(cf(0x154)))));
            const X e = X(G) * cf(0x144) * cf(0xe0);  // PUE1's order
            CcCoord3d fe{F(X(fw.x) * e), F(X(fw.y) * e), F(X(fw.z) * e)};  // @0x1fc
            car.body.ApplyForce(fe, C, 0);
        }

        // ---- skid marks (0x438e8b; PUE1: no kill-surface test) ----
        {
            const X d = (X(V.z) * sd.z + X(V.y) * sd.y) + X(sd.x) * V.x;
            float sk = F(wheels_detail::fabsx<X>(d) * X(kSkid));  // @0x14
            bool add = true;
            if (wheel_node(w) && sk > kSkidMin) {
                env.wheels_skid(car, w, sk);
            } else if (wf(0x1c) > k10) {
                sk = F((X(k10) - wf(0x1c)) * X(kSlip));  // negative: lowers +0x14c
                env.wheels_skid(car, w, sk);
            } else {
                if (wheel_skid(w)) env.wheels_skid_end(car, w);
                add = false;
            }
            if (add) field<float>(car, 0x14c) = F(X(sk) + cf(0x14c));
        }
        field<uint8_t>(w, 0x14) = 1;
        field<int32_t>(car, 0x124) = 0;
    }

    if (kill) env.restart(car, 1.0f);
}

}  // namespace pux::pue1::vehicle
