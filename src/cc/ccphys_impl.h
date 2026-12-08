// Cc.dll's rigid-body integrator, following the original x87 code operation by
// operation (docs/port/cc-replacement.md, "Step 3.1"; addresses are the original
// Cc.dll's). Same conventions as ccmath_impl.h: X is the type of values the
// original keeps on the x87 stack, F() rounds where it stores a float, D()
// where it stores a double (the mass).
#pragma once

#include "ccmath_impl.h"
#include "ccphys.h"

namespace pux::cc {

inline double D(long double v) {
    volatile double d = (double)v;
    return d;
}
inline double D(double v) { return v; }
inline double D(float v) { return v; }

template <class X>
struct Phys {
    using M = Math<X>;
    using Fp = Fpu<X>;

    // The 13 state floats: position, quaternion, momentum, angular momentum.
    struct State {
        CcCoord3d pos;
        CcQuaternion rot;
        CcCoord3d momentum;
        CcCoord3d ang_momentum;
    };

    static float* state(CcODE& o) { return reinterpret_cast<float*>(reinterpret_cast<char*>(&o) + o.state_offset); }

    // 0x10025170: y += dt * Derive(y), then PostODE. The scratch array comes
    // from operator new, as in the original.
    template <class DeriveFn, class PostFn>
    static void euler(CcODE& o, float dt, DeriveFn derive, PostFn post) {
        if (o.count == 0) return;
        float* k = static_cast<float*>(::operator new(o.count * 4u));
        float* y = state(o);
        derive(y, k);
        for (int i = 0; i < o.count; ++i) y[i] = F(X(dt) * k[i] + y[i]);
        post();
        ::operator delete(k);
    }

    // 0x100251e0: four Derive calls, as the original: k1..k3 are stored
    // (rounded) as dt * f; each next stage uses the unrounded product; the
    // third stage is y + k3 * dt (not y + k3), and the sum is
    // y + (k1 + dt f4) / 6 + (k2 + k3) / 3.
    template <class DeriveFn, class PostFn>
    static void runge(CcODE& o, float dt, DeriveFn derive, PostFn post) {
        if (o.count == 0) return;
        float* y = state(o);
        float* k1 = static_cast<float*>(::operator new(o.count * 4u));
        float* k2 = static_cast<float*>(::operator new(o.count * 4u));
        float* k3 = static_cast<float*>(::operator new(o.count * 4u));
        float* k4 = static_cast<float*>(::operator new(o.count * 4u));
        float* t = static_cast<float*>(::operator new(o.count * 4u));
        derive(y, k1);
        for (int i = 0; i < o.count; ++i) {
            const X k = X(dt) * k1[i];
            k1[i] = F(k);
            t[i] = F(k * X(0.5f) + y[i]);
        }
        derive(t, k2);
        for (int i = 0; i < o.count; ++i) {
            const X k = X(dt) * k2[i];
            k2[i] = F(k);
            t[i] = F(k * X(0.5f) + y[i]);
        }
        derive(t, k3);
        for (int i = 0; i < o.count; ++i) {
            const X k = X(dt) * k3[i];
            k3[i] = F(k);
            t[i] = F(k * X(dt) + y[i]);
        }
        derive(t, k4);
        ::operator delete(t);
        for (int i = 0; i < o.count; ++i)
            y[i] = F(((X(dt) * k4[i] + k1[i]) * X(1.0f / 6.0f) + (X(k2[i]) + k3[i]) * X(1.0f / 3.0f)) + y[i]);
        post();
        ::operator delete(k1);
        ::operator delete(k2);
        ::operator delete(k3);
        ::operator delete(k4);
    }

    // ---- CcRigidBody ----------------------------------------------------

    // 0x100253f0: the quaternion, the auxiliaries and +0xec are not set.
    static void rb_construct(CcRigidBody& b) {
        b.count = 13;
        b.state_offset = 0x40 + pux::cc::kVptrExtra;  // pos (past the 64-bit vtable pointer's extra bytes)
        b.mass = 0;
        for (float& v : b.inertia.m) v = 0;
        b.angular_damping = 0;
        b.pos = {0, 0, 0};
        for (int k = 0; k < 9; ++k) b.R.m[k] = (k % 4 == 0) ? 1.0f : 0.0f;
        b.momentum = {0, 0, 0};
        b.ang_momentum = {0, 0, 0};
    }

    // 0x10001b00 (copy constructor), 0x10001c70 (operator=): every field
    // from +4 on except the padding at +0xc.
    static void rb_copy(CcRigidBody& d, const CcRigidBody& s) {
        auto* dw = reinterpret_cast<unsigned*>(&d);
        auto* sw = reinterpret_cast<const unsigned*>(&s);
        for (int i = 1; i < 0xf0 / 4; ++i)
            if (i != 3) dw[i] = sw[i];
    }

    static void rb_reset_force(CcRigidBody& b) {
        b.force = {0, 0, 0};
        b.torque = {0, 0, 0};
    }

    // 0x100254b0: a solid box of the given size (inertia m (a^2 + b^2) / 12).
    static void rb_add_block(CcRigidBody& b, const CcCoord3d& s, float m) {
        b.mass = D(X(m) + b.mass);
        float* I = b.inertia.m;
        const X k = X(1.0f / 12.0f);
        I[0] = F(((X(s.y) * s.y + X(s.z) * s.z) * m) * k + I[0]);
        I[4] = F(((X(s.x) * s.x + X(s.z) * s.z) * m) * k + I[4]);
        I[8] = F(((X(s.x) * s.x + X(s.y) * s.y) * m) * k + I[8]);
    }

    // 0x10025530: a point mass at (x, y, z).
    static void rb_add_particle(CcRigidBody& b, float x, float y, float z, float m) {
        b.mass = D(X(m) + b.mass);
        float* I = b.inertia.m;
        const X yy = X(y) * y;
        const X zz = X(z) * z;
        I[0] = F((zz + yy) * m + I[0]);
        const X xym = (X(x) * y) * m;
        I[1] = F(X(I[1]) - xym);
        const float xzm = F((X(x) * z) * m);
        I[2] = F(X(I[2]) - xzm);
        I[3] = F(X(I[3]) - xym);
        const X xx = X(x) * x;
        const float xxf = F(xx);  // the original keeps x*x rounded in x's slot for I[8]
        I[4] = F((xx + zz) * m + I[4]);
        const X yzm = (X(y) * z) * m;
        I[5] = F(X(I[5]) - yzm);
        I[6] = F(X(I[6]) - xzm);
        I[7] = F(X(I[7]) - yzm);
        I[8] = F((X(xxf) + yy) * m + I[8]);
    }

    // R = q's matrix, then the world inverse-inertia R * inertia * R^T, as
    // Derive, CalcAuxiliary and StaticCollision compute it.
    static void rb_world_inertia(CcRigidBody& b) {
        Cc3Matrix Rt;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) Rt.m[3 * i + j] = b.R.m[3 * j + i];
        const Cc3Matrix t = M::mat3_mul(b.R, b.inertia);
        copy_dwords(b.inv_inertia, M::mat3_mul(t, Rt));
    }
    static void rb_velocity(CcRigidBody& b, const CcCoord3d& P) {
        const X inv_mass = X(1.0) / b.mass;
        b.vel.x = F(inv_mass * P.x);
        b.vel.y = F(inv_mass * P.y);
        b.vel.z = F(inv_mass * P.z);
    }

    // 0x10026a80 (internal): the pure quaternion (0, w) times q.
    static CcQuaternion omega_times(const CcCoord3d& w, const CcQuaternion& qq) {
        const float* q = qq.q;
        CcQuaternion r;
        r.q[0] = F(Fp::neg((X(q[2]) * w.y + X(q[3]) * w.z) + X(q[1]) * w.x));
        const X A = X(q[3]) * w.y - X(w.z) * q[2];
        const X B = F1(X(w.z) * q[1] - X(q[3]) * w.x);  // PUE1 0x10026fc0 stores it
        const float C = F(X(q[2]) * w.x - X(q[1]) * w.y);
        const X q0w0 = F1(X(q[0]) * w.x);  // and this
        const float D1 = F(X(q[0]) * w.y);
        const float D2 = F(X(q[0]) * w.z);
        r.q[1] = F(q0w0 + A);
        r.q[2] = F(X(D1) + B);
        r.q[3] = F(X(D2) + C);
        return r;
    }

    // 0x10025650 (virtual): y' for the state at y; also updates R, the world
    // inverse inertia, velocity and angular velocity in the body. Fields are
    // read at y - state_offset + (field offset), as the original does.
    static void rb_derive(CcRigidBody& b, float* y, float* ydot) {
        const State& s = *reinterpret_cast<const State*>(reinterpret_cast<char*>(y) - b.state_offset + (0x40 + pux::cc::kVptrExtra));
        State& d = *reinterpret_cast<State*>(reinterpret_cast<char*>(ydot) - b.state_offset + (0x40 + pux::cc::kVptrExtra));
        copy_dwords(b.R, M::quat_to_matrix(s.rot));
        rb_velocity(b, s.momentum);
        rb_world_inertia(b);
        const float* I = b.inv_inertia.m;
        const CcCoord3d& L = s.ang_momentum;
        b.omega.x = F((X(I[2]) * L.z + X(I[1]) * L.y) + X(I[0]) * L.x);
        b.omega.y = F((X(I[3]) * L.x + X(I[5]) * L.z) + X(I[4]) * L.y);
        b.omega.z = F((X(I[6]) * L.x + X(I[8]) * L.z) + X(I[7]) * L.y);
        d.pos = b.vel;
        copy_dwords(d.rot, M::quat_scaled(omega_times(b.omega, s.rot), 0.5f));
        d.momentum = b.force;
        const float k = b.angular_damping;
        const CcCoord3d kl = {F(X(k) * L.x), F(X(k) * L.y), F(X(k) * L.z)};
        d.ang_momentum = {F(X(b.torque.x) - kl.x), F(X(b.torque.y) - kl.y), F(X(b.torque.z) - kl.z)};
    }

    // 0x100255f0 (virtual): renormalise the quaternion.
    static void rb_post(CcRigidBody& b) { M::quat_normalize(b.rot); }

    // 0x10025990: R, velocity, world inverse inertia and angular velocity
    // from the current state.
    static void rb_calc_aux(CcRigidBody& b) {
        copy_dwords(b.R, M::quat_to_matrix(b.rot));
        rb_velocity(b, b.momentum);
        rb_world_inertia(b);
        const float* I = b.inv_inertia.m;
        const CcCoord3d& L = b.ang_momentum;
        b.omega.x = F((X(I[1]) * L.y + X(I[2]) * L.z) + X(I[0]) * L.x);
        b.omega.y = F((X(I[3]) * L.x + X(I[4]) * L.y) + X(I[5]) * L.z);
        b.omega.z = F((X(I[6]) * L.x + X(I[7]) * L.y) + X(I[8]) * L.z);
    }

    // R * v in place, as the Apply* functions rotate a local vector.
    static void rotate_local(const CcRigidBody& b, CcCoord3d& v) {
        const float* R = b.R.m;
        const float x = F((X(R[2]) * v.z + X(R[1]) * v.y) + X(v.x) * R[0]);
        const float y = F((X(R[5]) * v.z + X(R[4]) * v.y) + X(R[3]) * v.x);
        const float z = F((X(R[8]) * v.z + X(R[7]) * v.y) + X(R[6]) * v.x);
        v = {x, y, z};
    }

    // 0x10025bb0
    static void rb_force_only(CcRigidBody& b, CcCoord3d& f, int local) {
        if (local) rotate_local(b, f);
        b.force.x = F(X(f.x) + b.force.x);
        b.force.y = F(X(f.y) + b.force.y);
        b.force.z = F(X(f.z) + b.force.z);
    }

    // 0x10025c70
    static void rb_torque_only(CcRigidBody& b, const CcCoord3d& t) {
        b.torque.x = F(X(b.torque.x) + t.x);
        b.torque.y = F(X(t.y) + b.torque.y);
        b.torque.z = F(X(t.z) + b.torque.z);
    }

    // 0x10025cb0: force f at point p (relative to the centre): force += f,
    // torque += p x f. With `local`, p and f are first rotated by R in place
    // (the caller's vectors change).
    static void rb_force(CcRigidBody& b, CcCoord3d& f, CcCoord3d& p, int local) {
        if (local) {
            rotate_local(b, p);
            rotate_local(b, f);
        }
        b.force.x = F(X(f.x) + b.force.x);
        b.force.y = F(X(f.y) + b.force.y);
        b.force.z = F(X(b.force.z) + f.z);
        const X a = X(p.y) * f.z - X(f.y) * p.z;
        const X c1 = F1(X(p.z) * f.x - X(p.x) * f.z);  // PUE1 0x100261d0 stores it
        const float c2 = F(X(f.y) * p.x - X(p.y) * f.x);
        b.torque.x = F(a + b.torque.x);
        b.torque.y = F(c1 + b.torque.y);
        b.torque.z = F(X(c2) + b.torque.z);
    }

    // 0x10025e40: impulse j at point p: momentum += j, angular momentum +=
    // p x j. With `local` the original rotates p by R in place and then
    // replaces j (in place) by R * force, the accumulated force, not R * j
    // (reproduced as is; the game always passes 0).
    static void rb_impulse(CcRigidBody& b, CcCoord3d& j, CcCoord3d& p, int local) {
        if (local) {
            rotate_local(b, p);
            CcCoord3d f = b.force;
            rotate_local(b, f);
            j = f;
        }
        b.momentum.x = F(X(j.x) + b.momentum.x);
        b.momentum.y = F(X(j.y) + b.momentum.y);
        b.momentum.z = F(X(j.z) + b.momentum.z);
        const X a = X(p.y) * j.z - X(p.z) * j.y;
        const X c1 = F1(X(p.z) * j.x - X(p.x) * j.z);  // PUE1 0x10026360 stores it
        const float c2 = F(X(j.y) * p.x - X(p.y) * j.x);
        b.ang_momentum.x = F(a + b.ang_momentum.x);
        b.ang_momentum.y = F(c1 + b.ang_momentum.y);
        b.ang_momentum.z = F(X(c2) + b.ang_momentum.z);
    }

    // 0x10025fd0: velocity of the body point r (relative to the centre).
    static CcCoord3d rb_point_vel(const CcRigidBody& b, const CcCoord3d& r) {
        const CcCoord3d& w = b.omega;
        const X a = X(r.z) * w.y - X(r.y) * w.z;
        const X c1 = F1(X(r.x) * w.z - X(w.x) * r.z);  // PUE1 0x100264f0 stores it
        const float c2 = F(X(w.x) * r.y - X(w.y) * r.x);
        return {F(a + b.vel.x), F(c1 + b.vel.y), F(X(c2) + b.vel.z)};
    }

    // 0x10026060: contact at point p (relative to the centre) with a static
    // surface of normal n: when the contact approaches (v . n < 0, or NaN),
    // apply the impulse j n, j = -(1 + e) v.n / (1/m + n . ((I^-1 (p x n)) x p)).
    template <class ImpulseFn>
    static void rb_static_collision(CcRigidBody& b, CcCoord3d& p, CcCoord3d& n, float e, ImpulseFn impulse) {
        copy_dwords(b.R, M::quat_to_matrix(b.rot));
        rb_velocity(b, b.momentum);
        rb_world_inertia(b);
        copy_dwords(b.omega, M::mat3_mul_vec(b.inv_inertia, b.ang_momentum));
        const CcCoord3d& w = b.omega;
        const X a = X(p.z) * w.y - X(p.y) * w.z;
        const X c1 = X(p.x) * w.z - X(w.x) * p.z;
        const float c2 = F(X(w.x) * p.y - X(w.y) * p.x);
        X d;
        if (pue1()) {
            // PUE1 0x10026580: v.x kept at 80 bits, p x w's y stored, the sum's
            // order z, y, x
            const X vx = a + b.vel.x;
            const X vy = X(F(c1)) + b.vel.y;
            const X vz = X(c2) + b.vel.z;
            d = (vz * n.z + vy * n.y) + vx * n.x;
        } else {
            const float vx = F(a + b.vel.x);
            const X vy = c1 + b.vel.y;
            const X vz = X(c2) + b.vel.z;
            d = (vz * n.z + X(vx) * n.x) + vy * n.y;
        }
        if (d >= X(0.0)) return;
        const X u0 = X(p.y) * n.z - X(p.z) * n.y;
        const X u1 = X(p.z) * n.x - X(n.z) * p.x;
        const X u2 = X(p.x) * n.y - X(p.y) * n.x;
        const float* I = b.inv_inertia.m;
        const float s0 = F((u2 * I[2] + u1 * I[1]) + u0 * I[0]);
        const float s1 = F((u2 * I[5] + u1 * I[4]) + u0 * I[3]);
        const X s2 = (u2 * I[8] + u1 * I[7]) + u0 * I[6];
        const float k0 = F(X(s1) * p.z - s2 * p.y);
        const X k1 = s2 * p.x - X(s0) * p.z;
        const X k2 = X(s0) * p.y - X(s1) * p.x;
        const X num = Fp::neg(d * (X(e) + X(1.0)));
        const X den = (pue1() ? (k1 * n.y + X(k0) * n.x) + k2 * n.z : (k2 * n.z + X(k0) * n.x) + k1 * n.y) + X(1.0) / b.mass;
        const X j = num / den;
        CcCoord3d J = {F(j * n.x), F(j * n.y), F(j * n.z)};
        impulse(J, p);
    }

    // ---- CcConstraint ---------------------------------------------------

    // 0x10020140 (~CcConstraint and ClearPlanes): unlink and delete each
    // plane; the unlink goes through the plane's owner, as in the original.
    static void con_clear(CcConstraint& c) {
        while (CcConstraintPlane* p = c.head) {
            if (p->next) p->next->prev = p->prev;
            if (p->prev)
                p->prev->next = p->next;
            else
                p->owner->head = p->next;
            ::operator delete(p);
        }
    }

    // 0x10020180: a new plane at the head of the list, unless one with
    // almost the same normal (dot > 0.999) is already there.
    static void con_add_plane(CcConstraint& c, const CcCoord3d& n) {
        for (CcConstraintPlane* p = c.head; p; p = p->next)
            if ((X(p->n.y) * n.y + X(p->n.z) * n.z) + X(p->n.x) * n.x > X(0.999)) return;
        auto* p = static_cast<CcConstraintPlane*>(::operator new(sizeof(CcConstraintPlane)));
        if (p) plane_link(p, &c);
        p->n = n;
    }

    // 0x10020670 (CcConstraintPlane's constructor, inlined in AddPlane).
    static void plane_link(CcConstraintPlane* p, CcConstraint* c) {
        p->owner = c;
        p->next = c->head;
        if (p->next) p->next->prev = p;
        p->prev = nullptr;
        c->head = p;
    }

    // 0x100206a0
    static void plane_unlink(CcConstraintPlane* p) {
        if (p->next) p->next->prev = p->prev;
        if (p->prev)
            p->prev->next = p->next;
        else
            p->owner->head = p->next;
    }

    // a . b as the original sums it (0x10005230 and the inlined copies).
    static X dot3(const CcCoord3d& a, const CcCoord3d& b) { return (X(a.z) * b.z + X(a.y) * b.y) + X(a.x) * b.x; }

    // v - (p . v) p, every step rounded to float (0x10019280, 0x10019230).
    static CcCoord3d project(const CcCoord3d& p, const CcCoord3d& v) {
        const float d = F(dot3(v, p));
        const CcCoord3d t = {F(X(d) * p.x), F(X(d) * p.y), F(X(d) * p.z)};
        return {F(X(v.x) - t.x), F(X(v.y) - t.y), F(X(v.z) - t.z)};
    }
    // Does moving by v projected onto plane `on` still go into plane `into`?
    static bool blocks(const CcConstraintPlane* into, const CcConstraintPlane* on, const CcCoord3d& v) {
        return nf::lt(dot3(project(on->n, v), into->n), X(0.0f));  // PUE1 0x10020800: NaN blocks
    }

    // 0x10020200: the move v clipped by the planes it goes into (n . v < 0,
    // chained through active_next, last one first): projected onto one plane,
    // slid along the crease of two that block each other, or zero when three
    // do (or the crease is degenerate, |n1 x n2|^2 < 0.0001).
    static CcCoord3d con_attempt_move(CcConstraint& c, CcCoord3d v) {
        CcConstraintPlane* active = nullptr;
        for (CcConstraintPlane* p = c.head; p; p = p->next)
            if (nf::lt(dot3(v, p->n), X(0.0f))) p->active_next = active, active = p;  // PUE1 0x10020800
        if (!active) return v;
        CcConstraintPlane* base = active;
        CcConstraintPlane* best = nullptr;
        for (CcConstraintPlane* q = active->active_next; q; q = q->active_next) {
            const bool q_after_base = blocks(q, base, v);
            const bool base_after_q = blocks(base, q, v);
            if (!q_after_base) continue;
            if (base_after_q) {
                if (!best) {
                    best = q;
                    continue;
                }
                const bool q_after_best = blocks(q, best, v);
                const bool best_after_q = blocks(best, q, v);
                if (!q_after_best) continue;
                if (best_after_q) return {0, 0, 0};
                best = q;
            } else {
                base = q;
                if (!best) continue;
                const bool q_after_best = blocks(q, best, v);
                const bool best_after_q = blocks(best, q, v);
                if (q_after_best && !best_after_q) best = nullptr;
            }
        }
        if (!best) return project(base->n, v);
        const CcCoord3d& b = base->n;
        const CcCoord3d& e = best->n;
        float cx = F(X(b.y) * e.z - X(b.z) * e.y);
        float cy = F(X(e.x) * b.z - X(b.x) * e.z);
        const float cz = F(X(b.x) * e.y - X(e.x) * b.y);
        const X n2 = (X(cz) * cz + X(cy) * cy) + X(cx) * cx;
        if (nf::lt(n2, X(0.0001))) return {0, 0, 0};
        X czx = cz;
        if (nf::ne(n2, X(1.0f))) {
            const X inv = X(1.0f) / Fp::sqrt(n2);
            cx = F(X(cx) * inv);
            cy = F(X(cy) * inv);
            czx = X(cz) * inv;
        }
        const X t = (X(v.z) * czx + X(cy) * v.y) + X(v.x) * cx;
        return {F(X(cx) * t), F(X(cy) * t), F(czx * t)};
    }

    // 0x100206d0: v projected onto `other`'s plane, then tested against this
    // plane: true if it still goes into it.
    static bool plane_overrides(const CcConstraintPlane& self, const CcConstraintPlane& o, const CcCoord3d& v) {
        const X d = (X(o.n.x) * v.x + X(o.n.y) * v.y) + X(v.z) * o.n.z;
        if (pue1()) {  // PUE1 0x10020cd0: a, b and the x and y differences stored, c kept
            const float a1 = F(d * o.n.x), b1 = F(d * o.n.y);
            const X c1 = d * o.n.z;
            const X s1 = ((X(v.z) - c1) * self.n.z + X(F(X(v.y) - b1)) * self.n.y) + X(F(X(v.x) - a1)) * self.n.x;
            return nf::lt(s1, X(0.0f));
        }
        const X a = d * o.n.x;
        const float b = F(d * o.n.y);
        const float c = F(d * o.n.z);
        const X s = ((X(v.z) - c) * self.n.z + (X(v.y) - b) * self.n.y) + (X(v.x) - a) * self.n.x;
        return s < X(0.0f);
    }
};

}  // namespace pux::cc
