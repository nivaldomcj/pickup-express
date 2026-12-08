// Included by ccdiff.cpp after shape.inc. The polygon paints (docs/port/cc-replacement.md,
// "Step 4.5.3"): CcPolyPaint, CcPolyPaintFlat, CcPolyPaintTri, CcPolyPaintTriF.
//
// Each case puts random colours (bytes, floats in and around [0, 1], now and
// then NaN, infinities and huge values, which _ftol turns into 0x80000000),
// paints and device vertices in the arena, and runs one function. Compared:
// the used arena (vftables as tokens) and the result.

namespace polypaint_test {

using clip_test::fresh;

#define PAINT_OPS(X)                                                                                                   \
    X(P_CTOR, "CcPolyPaint::CcPolyPaint", "??0CcPolyPaint@@QAE@XZ")                                                    \
    X(P_COPY, "CcPolyPaint::CcPolyPaint(const&)", "??0CcPolyPaint@@QAE@ABV0@@Z")                                       \
    X(P_ASSIGN, "CcPolyPaint::operator=", "??4CcPolyPaint@@QAEAAV0@ABV0@@Z")                                           \
    X(F_FLT, "CcPolyPaintFlat::CcPolyPaintFlat(CcColorFlt&)", "??0CcPolyPaintFlat@@QAE@AAVCcColorFlt@@@Z")             \
    X(F_INT, "CcPolyPaintFlat::CcPolyPaintFlat(CcColorInt&)", "??0CcPolyPaintFlat@@QAE@AAVCcColorInt@@@Z")             \
    X(F_COPY, "CcPolyPaintFlat::CcPolyPaintFlat(const&)", "??0CcPolyPaintFlat@@QAE@ABV0@@Z")                           \
    X(F_ASSIGN, "CcPolyPaintFlat::operator=", "??4CcPolyPaintFlat@@QAEAAV0@ABV0@@Z")                                   \
    X(F_PAINT, "CcPolyPaintFlat::PaintPoly", "?PaintPoly@CcPolyPaintFlat@@UAEXAAVCcPolyVertex@@00@Z")                  \
    X(F_PAINTA, "CcPolyPaintFlat::PaintPolyA", "?PaintPolyA@CcPolyPaintFlat@@UAEXAAVCcPolyVertex@@00@Z")               \
    X(F_TYPE, "CcPolyPaintFlat::GetPaintType", "?GetPaintType@CcPolyPaintFlat@@UAEHXZ")                                \
    X(T_INT, "CcPolyPaintTri::CcPolyPaintTri(CcColorInt&)", "??0CcPolyPaintTri@@QAE@AAVCcColorInt@@00@Z")              \
    X(T_FLT, "CcPolyPaintTri::CcPolyPaintTri(CcColorFlt&)", "??0CcPolyPaintTri@@QAE@AAVCcColorFlt@@00@Z")              \
    X(T_FLTA, "CcPolyPaintTri::CcPolyPaintTri(CcColorFltA&)", "??0CcPolyPaintTri@@QAE@AAVCcColorFltA@@00@Z")           \
    X(T_COPY, "CcPolyPaintTri::CcPolyPaintTri(const&)", "??0CcPolyPaintTri@@QAE@ABV0@@Z")                              \
    X(T_ASSIGN, "CcPolyPaintTri::operator=", "??4CcPolyPaintTri@@QAEAAV0@ABV0@@Z")                                     \
    X(T_PAINT, "CcPolyPaintTri::PaintPoly", "?PaintPoly@CcPolyPaintTri@@UAEXAAVCcPolyVertex@@00@Z")                    \
    X(T_PAINTA, "CcPolyPaintTri::PaintPolyA", "?PaintPolyA@CcPolyPaintTri@@UAEXAAVCcPolyVertex@@00@Z")                 \
    X(T_TYPE, "CcPolyPaintTri::GetPaintType", "?GetPaintType@CcPolyPaintTri@@UAEHXZ")                                  \
    X(Q_INT, "CcPolyPaintTriF::CcPolyPaintTriF(CcColorInt&)", "??0CcPolyPaintTriF@@QAE@AAVCcColorInt@@00@Z")           \
    X(Q_FLT, "CcPolyPaintTriF::CcPolyPaintTriF(CcColorFlt&)", "??0CcPolyPaintTriF@@QAE@AAVCcColorFlt@@00@Z")           \
    X(Q_FLTA, "CcPolyPaintTriF::CcPolyPaintTriF(CcColorFltA&)", "??0CcPolyPaintTriF@@QAE@AAVCcColorFltA@@00@Z")        \
    X(Q_COPY, "CcPolyPaintTriF::CcPolyPaintTriF(const&)", "??0CcPolyPaintTriF@@QAE@ABV0@@Z")                           \
    X(Q_ASSIGN, "CcPolyPaintTriF::operator=", "??4CcPolyPaintTriF@@QAEAAV0@ABV0@@Z")                                   \
    X(Q_PAINT, "CcPolyPaintTriF::PaintPoly", "?PaintPoly@CcPolyPaintTriF@@UAEXAAVCcPolyVertex@@00@Z")                  \
    X(Q_PAINTA, "CcPolyPaintTriF::PaintPolyA", "?PaintPolyA@CcPolyPaintTriF@@UAEXAAVCcPolyVertex@@00@Z")               \
    X(Q_TYPE, "CcPolyPaintTriF::GetPaintType", "?GetPaintType@CcPolyPaintTriF@@UAEHXZ")
enum PaintOpId {
#define PAINT_ID(id, label, name) id,
    PAINT_OPS(PAINT_ID)
#undef PAINT_ID
        PAINT_COUNT
};
static const struct {
    const char* label;
    const char* name;
} kPaintOps[PAINT_COUNT] = {
#define PAINT_DEF(id, label, name) {label, name},
    PAINT_OPS(PAINT_DEF)
#undef PAINT_DEF
};
static const void* g_fn[2][PAINT_COUNT];
static const int kVft = 4;
static const char* const kPaintVft[kVft] = {"??_7CcPolyPaint@@6B@", "??_7CcPolyPaintFlat@@6B@", "??_7CcPolyPaintTri@@6B@",
                                            "??_7CcPolyPaintTriF@@6B@"};
static u32 g_vft[2][kVft];

static float channel() {
    const u32 r = rnd() % 100;
    if (r < 80) return uniform(0, 1);
    if (r < 90) return (float)(rnd() % 256) / 255.0f;  // on a byte
    if (r < 97) return uniform(-2, 3);
    return special();
}
static u32* colours(bool floats) {
    u32* c = fresh(16 * 3);
    if (floats)
        for (int k = 0; k < 12; ++k) ((float*)c)[k] = channel();
    return c;
}

static int paint_run(int v, int op, u32* out, unsigned short cw) {
    arena_reset();
    g_arena_on = true;
    set_cw(0x027f);
    u32* self = fresh(0x34);
    u32 a[3] = {0, 0, 0};
    int na = 0;
    bool ret_val = false;
    switch (op) {
    case P_CTOR: case F_TYPE: case T_TYPE: case Q_TYPE: ret_val = true; break;
    case P_COPY: case P_ASSIGN: case F_COPY: case F_ASSIGN: case T_COPY: case T_ASSIGN: case Q_COPY: case Q_ASSIGN:
        a[0] = (u32)fresh(0x34), na = 1, ret_val = true;
        break;
    case F_FLT: case F_INT: a[0] = (u32)colours(op == F_FLT), na = 1, ret_val = true; break;
    case T_INT: case T_FLT: case T_FLTA: case Q_INT: case Q_FLT: case Q_FLTA: {
        const bool fl = op != T_INT && op != Q_INT;
        for (int k = 0; k < 3; ++k) a[k] = (u32)colours(fl);
        na = 3, ret_val = true;
        break;
    }
    default:  // the painters: three device vertices
        for (int k = 0; k < 3; ++k) a[k] = (u32)fresh(0x58);
        if (op == Q_PAINT || op == Q_PAINTA)
            for (int k = 1; k < 13; ++k) ((float*)self)[k] = channel();
        na = 3;
        break;
    }
    set_cw(cw);
    srt_test::paint_stack();
    u32 ret = call_thiscall(g_fn[v][op], self, a, na, nullptr);
    const bool leak = fpu_tags() != 0xffff;
    if (leak) fpu_reset(cw);
    if (!ret_val) ret = 0;
    g_arena_on = false;
    int k = 0;
    const u32* w = (const u32*)g_arena;
    for (u32 i = 0; i < g_arena_used / 4; ++i) {
        u32 x = w[i];
        for (int d = 0; d < 2; ++d)
            for (int c = 0; c < kVft; ++c)
                if (x == g_vft[d][c]) x = 0x7ff7c000u + (u32)c;
        out[k++] = x;
    }
    out[k++] = ret;
    out[k++] = leak;
    return k;
}

static int run_paints(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < PAINT_COUNT; ++op) {
        g_fn[0][op] = GetProcAddress(orig, kPaintOps[op].name);
        g_fn[1][op] = GetProcAddress(ours, kPaintOps[op].name);
        if (!g_fn[0][op] || !g_fn[1][op]) {
            printf("%-42s missing export\n", kPaintOps[op].label);
            return 1;
        }
        if (g_fn[0][op] != g_fn[1][op] && (!filter || filter_hit(kPaintOps[op].label, filter))) any = true;
    }
    if (!any) return 0;
    for (int d = 0; d < 2; ++d)
        for (int c = 0; c < kVft; ++c) g_vft[d][c] = (u32)GetProcAddress(d ? ours : orig, kPaintVft[c]);
    if (!hook_heap(orig, ours)) return 1;
    int failures = 0;
    for (int op = 0; op < PAINT_COUNT; ++op) {
        if (filter && !filter_hit(kPaintOps[op].label, filter)) continue;
        if (g_fn[0][op] == g_fn[1][op]) continue;
        printf("%-42s ", kPaintOps[op].label);
        fflush(nullptr);
        Stat sd = {};
        int shown = 0;
        const int n = iterations / 10;
        for (int it = 0; it < n; ++it) {
            static u32 wa[4096], wb[4096];
            const u64 seed = 0x9a17u ^ cw ^ ((u64)op << 36) ^ ((u64)it << 12);
            g_rng = seed;
            int na = 0;
            if (!guard_orig([&] { na = paint_run(0, op, wa, cw); })) continue;
            g_rng = seed;
            int nb = 0;
            guard_ours([&] { nb = paint_run(1, op, wb, cw); });
            arena_reset();
            const Diff dd = con_diff(wa, na, wb, nb);
            add(sd, dd);
            if (!dd.exact && shown < examples) {
                ++shown;
                printf("\n  mismatch %d (%d vs %d words):\n", it, na, nb);
                for (int i = 0, mm = 0; i < na && i < nb && mm < 8; ++i)
                    if (wa[i] != wb[i]) printf("    word %d (+0x%x): %08x vs %08x\n", i, i * 4, wa[i], wb[i]), ++mm;
            }
        }
        const bool ok = sd.exact == sd.n;
        if (!ok) ++failures;
        printf("%8u %12s %22s\n", sd.n, ok ? "exact" : "DIFF", "(arena)");
        fflush(nullptr);
    }
    return failures;
}

}  // namespace polypaint_test
using polypaint_test::run_paints;
