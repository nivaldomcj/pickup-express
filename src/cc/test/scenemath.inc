// Included by ccdiff.cpp. The scene classes' arithmetic (scene_impl.h and
// the others templated on the value type) in the portable variants, against
// its x87 instance: the oracle of decision B (docs/port/cc-replacement.md, "x87 vs
// SSE"). The functions around this arithmetic (walking the hierarchy, the
// hashes) do not depend on the value type, and their x87 instance, in our
// Cc.dll, is compared with the original by the class tests (srtnode.inc
// and others). So "dll" here is our x87 instance at the mode's precision, and
// the double and float columns say how often the portable ones give the same
// bits.

#include "../scene_impl.h"
#include "../x87mem.h"

namespace scene_test {

enum SceneOp {
    M_TOLOCAL, M_TOWORLD, M_NODEREL, M_RETNODE, M_RETWORLD, M_HALFBOX, M_BOXWIDEN,
    M_PORTAL, M_VLEN, M_FACENORMAL, M_VNORMAL, M_COUNT
};
static const char* const kSceneLabels[M_COUNT] = {
    "Scene: world to node (to_local)",       "Scene: node to world (GetWorldRel.)",
    "Scene: node to node (GetNodeRel.)",     "Scene: RetNodeRelation (via node)",
    "Scene: RetNodeRelation (from world)",   "Scene: CcSrtNode::CalcBox(half)",
    "Scene: CcObject::CalcBox (vertices)",   "Scene: CcRoom::ClearPosFromPortals",
    "Scene: CcMesh vertex length (radius)",  "Scene: CcMesh face normal",
    "Scene: CcMesh vertex normal (sum)",
};

struct SceneCase {
    CcSRT a, b;
    float p[3];
    CcCoord3d mx, mn;
    float v[8][3];  // mesh vertices (in the portal case: v[0..2] the portal triangle)
    int nv;
    float radius;
};

// A node's world transform: a rotation times a scale (mostly 1, as most of
// the game's nodes), a translation in town-sized coordinates.
static void gen_srt(CcSRT& s) {
    const u32 r = rnd() % 100;
    const float sc = r < 60 ? 1.0f : r < 92 ? uniform(0.05, 6) : gen_float();
    gen_rotation(s.m, sc);
    s.scale = sc;
    s.inv_scale2 = (float)(1.0 / ((double)sc * sc));
    float* t = &s.t.x;
    for (int k = 0; k < 3; ++k) t[k] = rnd() % 4 ? uniform(-2000, 2000) : gen_float();
}
static void gen_point(float* p) {
    for (int k = 0; k < 3; ++k) p[k] = rnd() % 3 ? uniform(-300, 300) : gen_float();
}
static void gen_scene_case(SceneCase& c) {
    gen_srt(c.a), gen_srt(c.b);
    gen_point(c.p);
    float a[3], b[3];
    gen_point(a), gen_point(b);
    for (int k = 0; k < 3; ++k) {
        const float hi = a[k] > b[k] ? a[k] : b[k], lo = a[k] > b[k] ? b[k] : a[k];
        (&c.mx.x)[k] = (&c.b.t.x)[k] + hi, (&c.mn.x)[k] = (&c.b.t.x)[k] + lo;
    }
    if (rnd() % 20 == 0) c.mx = {-3.40282347e38f, -3.40282347e38f, -3.40282347e38f};  // CalcBox of nothing
    // a small mesh: vertices within a few metres, sometimes exact small values
    c.nv = 1 + (int)(rnd() % 8);
    for (int i = 0; i < 8; ++i)
        for (int k = 0; k < 3; ++k) c.v[i][k] = rnd() % 5 ? uniform(-8, 8) : gen_float();
    c.radius = rnd() % 4 ? uniform(0, 12) : gen_float();
    if (rnd() % 2) {  // the portal case: p near the plane of a portal with transform b
        const double l[3] = {uniform(-3, 3), uniform(-3, 3), uniform(-2.5, 0.5)};
        const float* m = c.b.m;
        for (int k = 0; k < 3; ++k)  // world = l M + t (rows of M are the axes)
            c.p[k] = (float)(l[0] * m[k] + l[1] * m[3 + k] + l[2] * m[6 + k] + (&c.b.t.x)[k]);
        if (rnd() % 30 == 0) c.p[rnd() % 3] = gen_float();
        c.radius = rnd() % 10 ? uniform(0.2, 3) : gen_float();
    }
}

template <class X>
static int scene_run(SceneOp op, const SceneCase& c, u32* out) {
    using SM = pux::cc::SceneMath<X>;
    float r[8];
    int n = 3;
    switch (op) {
    case M_TOLOCAL: {
        CcCoord3d q = {c.p[0], c.p[1], c.p[2]};
        SM::to_local(q, c.b);
        r[0] = q.x, r[1] = q.y, r[2] = q.z;
        break;
    }
    case M_TOWORLD: SM::to_world_a(r, c.p, c.a); break;
    case M_NODEREL: {
        CcCoord3d q = {c.p[0], c.p[1], c.p[2]};
        SM::node_relation(q, c.a, c.b);
        r[0] = q.x, r[1] = q.y, r[2] = q.z;
        break;
    }
    case M_RETNODE: SM::ret_node_relation(r, c.p, &c.a, c.b); break;
    case M_RETWORLD: SM::ret_node_relation(r, c.p, nullptr, c.b); break;
    case M_HALFBOX: {
        CcCoord3d h;
        SM::calc_box_half(h, c.mx, c.mn, c.b.t);
        r[0] = h.x, r[1] = h.y, r[2] = h.z;
        break;
    }
    case M_BOXWIDEN: {
        CcCoord3d mx = c.mx, mn = c.mn;
        for (int i = 0; i < c.nv; ++i) SM::box_widen(mx, mn, c.v[i], c.a);
        r[0] = mx.x, r[1] = mx.y, r[2] = mx.z, r[3] = mn.x, r[4] = mn.y, r[5] = mn.z;
        n = 6;
        break;
    }
    case M_PORTAL: {  // one portal object of three triangles, as ClearPosFromPortals walks it
        CcCoord3d p = {c.p[0], c.p[1], c.p[2]};
        float l[3], rr = 0;
        u32 path = 0;
        if (SM::portal_near(l, rr, p, c.radius, c.b)) {
            path = 1;
            for (int t = 0; t < 3; ++t)
                if (SM::portal_inside(l, c.v[t], c.v[t + 1], c.v[t + 2])) {
                    SM::portal_push(p, l, rr, c.b);
                    path = 2 + t;
                    break;
                }
        }
        r[0] = p.x, r[1] = p.y, r[2] = p.z;
        memcpy(&r[3], &path, 4);
        n = 4;
        break;
    }
    case M_VLEN: {  // AddVertex: the radius grows to F(len) when len > radius
        float radius = c.radius;
        for (int i = 0; i < c.nv; ++i) {
            const X len = SM::vertex_length(c.v[i]);
            if (len > X(radius)) radius = pux::cc::F(len);
        }
        r[0] = radius;
        n = 1;
        break;
    }
    case M_FACENORMAL: SM::face_normal(r, c.v[0], c.v[1], c.v[2]); break;
    default: {  // the vertex shared by nv - 2 fan triangles
        float vn[3], f[3];
        SM::face_normal(vn, c.v[0], c.v[1], c.v[2]);
        for (int i = 3; i < c.nv; ++i) SM::face_normal(f, c.v[0], c.v[i - 1], c.v[i]), SM::normal_add(vn, f);
        SM::normal_finish(vn);
        r[0] = vn[0], r[1] = vn[1], r[2] = vn[2];
        break;
    }
    }
    memcpy(out, r, (size_t)n * 4);
    return n;
}

static int run_scenemath(unsigned short cw, int iterations, const char* filter, int examples) {
    for (int op = 0; op < M_COUNT; ++op) {
        if (filter && !filter_hit(kSceneLabels[op], filter)) continue;
        printf("%-42s ", kSceneLabels[op]);
        fflush(nullptr);
        g_rng = 0x5ce4u ^ cw ^ ((u64)op << 40);
        Stat s2 = {}, s1 = {};
        int shown = 0;
        for (int it = 0; it < iterations; ++it) {
            static SceneCase c;
            gen_scene_case(c);
            u32 wa[16], wx[16], wy[16];
            set_cw(cw);
            const int na = scene_run<long double>((SceneOp)op, c, wa);
            const int nx = scene_run<double>((SceneOp)op, c, wx);
            const int ny = scene_run<float>((SceneOp)op, c, wy);
            const Diff df = con_diff(wa, na, wy, ny);
            add(s2, con_diff(wa, na, wx, nx));
            add(s1, df);
            if (!df.exact && shown < examples && cw == 0x007f) {
                ++shown;
                printf("\n  float variant miss %d: x87 %08x %08x %08x, float %08x %08x %08x", it, wa[0], wa[1], wa[2],
                       wy[0], wy[1], wy[2]);
            }
        }
        if (shown) printf("\n%-42s ", "");
        printf("%8u %12s %9.4f%% %6u %6I64d %9.4f%% %6u %6I64d\n", s1.n, "(x87 port)", 100.0 * s2.exact / s2.n, s2.over1,
               s2.max_ulp, 100.0 * s1.exact / s1.n, s1.over1, s1.max_ulp);
        fflush(nullptr);
    }
    return 0;  // a measurement, not a regression: the DLL's own tests decide pass or fail
}

// ---- the portable helpers of the display side (x87mem.h, ptrig.h) --------------
// against the x87 code they replace in our Cc.dll, at the mode's precision.

extern void* const sm_imp_ftol __asm__("__imp___ftol");
extern void* const sm_imp_ciacos __asm__("__imp___CIacos");
static int x87_ftol(long double v) {
    int r;
    __asm__ volatile("call *%1" : "=a"(r) : "m"(sm_imp_ftol), "t"(v) : "edx", "ecx", "st", "memory");
    return r;
}
static long double x87_acos(long double v) {
    long double r;
    __asm__ volatile("call *%1" : "=t"(r) : "m"(sm_imp_ciacos), "0"(v) : "eax", "ecx", "edx", "memory");
    return r;
}
static float x87_copy(const float& s) {
    float r;
    __asm__ volatile("flds %1\n\tfstps %0" : "=m"(r) : "m"(s));
    return r;
}
static long double x87_tan(long double v) {
    long double r;
    __asm__("fptan\n\tfstp %%st(0)" : "=t"(r) : "0"(v));
    return r;
}

enum HelperOp { H_FTOL, H_QUIET, H_ACOS, H_TAN, H_COUNT };
static const char* const kHelperLabels[H_COUNT] = {
    "Portable: _ftol (float to int)", "Portable: fld/fstp copy (quiet NaN)",
    "Portable: msvcrt acos (CcLensEffect)", "Portable: fptan (CcCamera)",
};

static float gen_helper_input(HelperOp op) {
    const u32 r = rnd() % 100;
    switch (op) {
    case H_FTOL:  // screen and texel coordinates, colours, and the out-of-range cases
        if (r < 50) return uniform(-1000, 1000);
        if (r < 70) return uniform(-3e9, 3e9);
        if (r < 80) return uniform(-1e19, 1e19);
        if (r < 85) return (float)((int)(rnd() % 65) - 32) * 0.5f;
        return rnd() % 2 ? gen_float() : __builtin_bit_cast(float, (u32)rnd());
    case H_QUIET: return rnd() % 2 ? gen_float() : __builtin_bit_cast(float, (u32)rnd());  // NaNs of every kind
    case H_ACOS: return r < 85 ? uniform(-1, 1) : r < 92 ? (rnd() % 2 ? 1.0f : -1.0f) : gen_float();
    default: return r < 85 ? uniform(-1.5, 1.5) : gen_float();  // fields of view, half angles
    }
}

static int run_helpers(unsigned short cw, int iterations, const char* filter) {
    for (int op = 0; op < H_COUNT; ++op) {
        if (filter && !filter_hit(kHelperLabels[op], filter)) continue;
        printf("%-42s ", kHelperLabels[op]);
        fflush(nullptr);
        g_rng = 0x4e1fu ^ cw ^ ((u64)op << 40);
        Stat s1 = {};
        for (int it = 0; it < iterations; ++it) {
            const float v = gen_helper_input((HelperOp)op);
            u32 a, b;
            set_cw(cw);
            switch (op) {
            case H_FTOL: a = (u32)x87_ftol(v), b = (u32)pux::cc::x87::ftol_portable(v); break;
            case H_QUIET: a = bits_of(x87_copy(v)), b = bits_of(pux::cc::x87::quiet(v)); break;
            case H_ACOS: a = bits_of((float)x87_acos(v)), b = bits_of((float)pux::cc::ptrig::acos_pc24(v)); break;
            default: a = bits_of((float)x87_tan(v)), b = bits_of((float)pux::cc::x87::tan_portable(v)); break;
            }
            set_cw(cw);
            add(s1, con_diff(&a, 1, &b, 1));
        }
        printf("%8u %12s %22s %9.4f%% %6u %6I64d\n", s1.n, "(x87 code)", "", 100.0 * s1.exact / s1.n, s1.over1, s1.max_ulp);
        fflush(nullptr);
    }
    return 0;
}

}  // namespace scene_test
using scene_test::run_scenemath;
using scene_test::run_helpers;
