// Included by ccdiff.cpp. Multi-step rigid-body simulations: the same body
// and the same per-step forces and contacts, stepped through the original
// Cc.dll, ours (must stay bit-identical for every step) and the SSE variants
// (how far a portable port drifts). Each step, as a game frame would:
// ResetForceAndTorque, gravity at the centre (ApplyForce, world), a thrust at
// a body point (ApplyForce, local), EulerODE or RungeODE, CalcAuxiliary,
// every third step StaticCollision at a wheel-like contact point, and
// GetPointVel there.

static const int kSimSteps = 200, kSims = 20;

struct SimStep {
    float dt;
    CcCoord3d f_local, p_local;
    CcCoord3d cp, cn;
    float e;
    int collide;
};
static SimStep g_steps[kSimSteps];
static float g_body0[64];
static float g_gravity;

static void gen_sim() {
    float* o = g_body0;
    memset(o, 0, sizeof g_body0);
    const int count = 13, offset = 0x40;
    memcpy(&o[1], &count, 4);
    memcpy(&o[2], &offset, 4);
    const double mass = 800 + 1500 * unit();
    memcpy(&o[4], &mass, 8);
    const double a = 4.0, b = 1.5, c = 2.0;  // a car-sized box: inverse inertia
    o[6] = (float)(12 / (mass * (b * b + c * c)));
    o[10] = (float)(12 / (mass * (a * a + c * c)));
    o[14] = (float)(12 / (mass * (a * a + b * b)));
    o[15] = 0.3f;
    o[16] = uniform(-100, 100), o[17] = 2, o[18] = uniform(-100, 100);
    unit_quat(&o[19]);
    o[23] = (float)(mass * uniform(-20, 20)), o[24] = (float)(mass * uniform(-2, 2)),
    o[25] = (float)(mass * uniform(-20, 20));
    for (int i = 26; i < 29; ++i) o[i] = uniform(-3000, 3000);
    gen_rotation(&o[29], 1);
    g_gravity = (float)(-9.81 * mass);
    for (SimStep& s : g_steps) {
        s.dt = uniform(0.01, 0.03);
        s.f_local = {uniform(-5e3, 5e3), uniform(-1e3, 1e3), uniform(-1e4, 1e4)};
        s.p_local = {uniform(-2, 2), uniform(-0.7, 0.7), uniform(-1, 1)};
        s.cp = {(rnd() & 1) ? 1.8f : -1.8f, -0.7f, (rnd() & 1) ? 1.0f : -1.0f};
        double n[3] = {unit() * 0.2 - 0.1, 1, unit() * 0.2 - 0.1}, len = 0;
        for (double v : n) len += v * v;
        len = __builtin_sqrt(len);
        s.cn = {(float)(n[0] / len), (float)(n[1] / len), (float)(n[2] / len)};
        s.e = uniform(0, 0.5);
        s.collide = (rnd() % 3) == 0;
    }
}

struct SimApi {
    const void *reset, *force, *euler, *runge, *aux, *collide, *pointvel;
    bool load(void* dll) {
        reset = GetProcAddress(dll, "?ResetForceAndTorque@CcRigidBody@@QAEXXZ");
        force = GetProcAddress(dll, "?ApplyForce@CcRigidBody@@QAEXAAVCcCoord3d@@0H@Z");
        euler = GetProcAddress(dll, "?EulerODE@CcODE@@QAEXM@Z");
        runge = GetProcAddress(dll, "?RungeODE@CcODE@@QAEXM@Z");
        aux = GetProcAddress(dll, "?CalcAuxiliary@CcRigidBody@@QAEXXZ");
        collide = GetProcAddress(dll, "?StaticCollision@CcRigidBody@@QAEXAAVCcCoord3d@@0M@Z");
        pointvel = GetProcAddress(dll, "?GetPointVel@CcRigidBody@@QAE?AVCcCoord3d@@AAV2@@Z");
        return reset && force && euler && runge && aux && collide && pointvel;
    }
};

static void sim_dll(const SimApi& api, u32 vft, float* rb, float* vel, bool runge) {
    memcpy(rb, g_body0, sizeof g_body0);
    memcpy(rb, &vft, 4);
    for (const SimStep& s : g_steps) {
        call_thiscall(api.reset, rb, nullptr, 0, nullptr);
        CcCoord3d g = {0, g_gravity, 0}, gp = {0, 0, 0};
        u32 args[4] = {(u32)&g, (u32)&gp, 0};
        call_thiscall(api.force, rb, args, 3, nullptr);
        CcCoord3d f = s.f_local, p = s.p_local;
        u32 args2[3] = {(u32)&f, (u32)&p, 1};
        call_thiscall(api.force, rb, args2, 3, nullptr);
        u32 dt = bits_of(s.dt);
        call_thiscall(runge ? api.runge : api.euler, rb, &dt, 1, nullptr);
        call_thiscall(api.aux, rb, nullptr, 0, nullptr);
        if (s.collide) {
            CcCoord3d cp = s.cp, cn = s.cn;
            u32 args3[3] = {(u32)&cp, (u32)&cn, bits_of(s.e)};
            call_thiscall(api.collide, rb, args3, 3, nullptr);
        }
        CcCoord3d cp = s.cp;
        u32 args4[2] = {(u32)vel, (u32)&cp};
        call_thiscall(api.pointvel, rb, args4, 2, nullptr);
    }
}

template <class X>
static void sim_port(float* rbw, float* vel, bool runge) {
    using PP = Phys<X>;
    memcpy(rbw, g_body0, sizeof g_body0);
    memcpy(rbw, &kTokenRb, 4);
    CcRigidBody& b = *reinterpret_cast<CcRigidBody*>(rbw);
    for (const SimStep& s : g_steps) {
        PP::rb_reset_force(b);
        CcCoord3d g = {0, g_gravity, 0}, gp = {0, 0, 0};
        PP::rb_force(b, g, gp, 0);
        CcCoord3d f = s.f_local, p = s.p_local;
        PP::rb_force(b, f, p, 1);
        if (runge)
            rb_runge<X>(b, s.dt);
        else
            rb_euler<X>(b, s.dt);
        PP::rb_calc_aux(b);
        if (s.collide) {
            CcCoord3d cp = s.cp, cn = s.cn;
            rb_collide<X>(b, cp, cn, s.e);
        }
        CcCoord3d cp = s.cp;
        const CcCoord3d v = PP::rb_point_vel(b, cp);
        memcpy(vel, &v, 12);
    }
}

// Largest float-step distance over the body and the last point velocity, and
// the position error in metres.
static void sim_compare(const float* a, const float* va, const float* b, const float* vb, i64& max_ulp,
                        double& pos_err, bool& exact) {
    max_ulp = 0;
    exact = true;
    for (int k = 0; k < 63; ++k) {
        const u32 p = bits_of(k < 60 ? a[k] : va[k - 60]), q = bits_of(k < 60 ? b[k] : vb[k - 60]);
        if (k == 3 || p == q) continue;  // +0xc: padding, never written
        exact = false;
        const i64 u = ulp(p, q);
        if (u > max_ulp) max_ulp = u;
    }
    pos_err = 0;
    for (int k = 16; k < 19; ++k) pos_err += ((double)a[k] - b[k]) * ((double)a[k] - b[k]);
    pos_err = __builtin_sqrt(pos_err);
}

static int run_simulations(void* orig, void* ours, unsigned short cw) {
    SimApi ao, an;
    if (!ao.load(orig) || !an.load(ours)) return 0;
    if (an.euler == ao.euler) return 0;  // not ours yet
    int failures = 0;
    for (int runge = 0; runge < 2; ++runge) {
        printf("%-42s ", runge ? "simulation: RungeODE, 20 x 200 steps" : "simulation: EulerODE, 20 x 200 steps");
        fflush(nullptr);
        g_rng = 0x51a1u ^ cw ^ ((u64)runge << 40);
        int diffs = 0;
        i64 ulp2 = 0, ulp1 = 0;
        double err2 = 0, err1 = 0;
        int exact2 = 0, exact1 = 0;
        for (int sim = 0; sim < kSims; ++sim) {
            gen_sim();
            alignas(16) float a[64], b[64], x[64], y[64], va[4], vb[4], vx[4], vy[4];
            set_cw(cw);
            sim_dll(ao, g_vft[0][1], a, va, runge);
            sim_dll(an, g_vft[1][1], b, vb, runge);
            set_cw(cw);
            sim_port<double>(x, vx, runge);
            sim_port<float>(y, vy, runge);
            set_cw(cw);
            memcpy(a, &kTokenRb, 4);
            memcpy(b, &kTokenRb, 4);
            i64 u;
            double e;
            bool ex;
            sim_compare(a, va, b, vb, u, e, ex);
            if (!ex) ++diffs;
            sim_compare(a, va, x, vx, u, e, ex);
            exact2 += ex, ulp2 = u > ulp2 ? u : ulp2, err2 = e > err2 ? e : err2;
            sim_compare(a, va, y, vy, u, e, ex);
            exact1 += ex, ulp1 = u > ulp1 ? u : ulp1, err1 = e > err1 ? e : err1;
        }
        if (diffs) ++failures;
        printf("%8d %12s  double: %2d/%d exact, pos error <= %.3g m   float: %2d/%d exact, pos error <= %.3g m\n",
               kSims, diffs ? "DIFF" : "exact", exact2, kSims, err2, exact1, kSims, err1);
        fflush(nullptr);
    }
    return failures;
}
