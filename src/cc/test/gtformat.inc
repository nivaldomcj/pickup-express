// Included by ccdiff.cpp after camera.inc. Pixel formats, GtConvert,
// GtVertex and the small Gt value classes (docs/port/cc-replacement.md,
// "Step 4.6.1").
//
// GtConvert: random source pixels in every format with a pixel size (and
// the same format now and then, a straight copy), sizes 1-12, pitches with
// padding, the destination prefilled; compared: the destination buffer and
// that the source is unchanged. ClipFrom: random vertices (special values,
// flags 0, 1 or 2), this aliasing a or b now and then. GtGetFormatName's
// result is compared as the string it points to.

#include "../gt.h"

namespace gtformat_test {

using clip_test::fresh;

#define GF_OPS(X)                                                                                         \
    X(G_CONVERT, "GtConvert", "?GtConvert@@YAXPAXW4GT_FMT@@HHH01HHH@Z")                                   \
    X(G_PIXSIZE, "GtGetPixelSize", "?GtGetPixelSize@@YAHW4GT_FMT@@@Z")                                    \
    X(G_FMTNAME, "GtGetFormatName", "?GtGetFormatName@@YAPADW4GT_FMT@@@Z")                                \
    X(V_CTOR, "GtVertex::GtVertex", "??0GtVertex@@QAE@XZ")                                                \
    X(V_ASSIGN, "GtVertex::operator=", "??4GtVertex@@QAEAAV0@ABV0@@Z")                                    \
    X(V_CLIP, "GtVertex::ClipFrom", "?ClipFrom@GtVertex@@QAEXAAV1@0M@Z")                                  \
    X(M_ASSIGN, "GtMaterial::operator=", "??4GtMaterial@@QAEAAV0@ABV0@@Z")                                \
    X(MC_ASSIGN, "GtMappingCoord::operator=", "??4GtMappingCoord@@QAEAAV0@ABV0@@Z")                       \
    X(FC_CTOR, "GtFontChar::GtFontChar", "??0GtFontChar@@IAE@XZ")                                         \
    X(FC_ASSIGN, "GtFontChar::operator=", "??4GtFontChar@@QAEAAV0@ABV0@@Z")                               \
    X(C_SETDEV, "CcCamera::SetDevice", "?SetDevice@CcCamera@@QAEXPAVGtDevice@@@Z")
enum GfOpId {
#define GF_ID(id, label, name) id,
    GF_OPS(GF_ID)
#undef GF_ID
        GF_COUNT
};
static const struct {
    const char* label;
    const char* name;
} kGfOps[GF_COUNT] = {
#define GF_DEF(id, label, name) {label, name},
    GF_OPS(GF_DEF)
#undef GF_DEF
};
static const void* g_fn[2][GF_COUNT];
static u32 g_cov[2];  // conversions between formats; straight copies

// The formats GtConvert can take (a pixel size of 1-4 bytes).
static const int kConvertible[] = {2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 18, 19, 20, 21, 22, 23, 24,
                                   25, 26, 27, 28, 29, 30, 31, 32, 33};
static int fmt() { return kConvertible[rnd() % (sizeof kConvertible / sizeof kConvertible[0])]; }
static int bytes_of(int f) {  // the format table's pixel sizes
    static const signed char kBytes[34] = {0, 0, 1, 1, 2, 2, 2, 3, 4, 1, 2, 2, 2, 0, 0, 0, 0,
                                           0, 2, 2, 3, 4, 1, 2, 2, 2, 2, 4, 2, 2, 2, 4, 2, 2};
    return kBytes[f];
}

static u32* vertex() {
    u32* v = fresh(0x48);
    unsigned char* b = (unsigned char*)v;
    for (int k = 0; k < 5; ++k) b[k] = (unsigned char)(rnd() % 4 ? rnd() % 2 : 2);
    for (int k = 2; k < 0x12; ++k) v[k] = bits_of(clip_test::maybe_special(uniform(-2, 2), 30));
    return v;
}

static int gf_run(int v, int op, u32* out, unsigned short cw) {
    arena_reset();
    g_arena_on = true;
    set_cw(0x027f);
    void* self = nullptr;
    u32 a[10] = {};
    int na = 0;
    bool ret_val = false, cdecl_call = false, ret_string = false;
    switch (op) {
    case G_CONVERT: {
        const int sf = fmt(), df = rnd() % 5 ? fmt() : sf;
        const int sw = 1 + (int)(rnd() % 12), sh = 1 + (int)(rnd() % 12);
        const int dw = rnd() % 3 ? sw : 1 + (int)(rnd() % 12), dh = rnd() % 3 ? sh : 1 + (int)(rnd() % 12);
        const int sp = sw * bytes_of(sf) + (int)(rnd() % 3) * 4, dp = dw * bytes_of(df) + (int)(rnd() % 3) * 4;
        unsigned char* s = (unsigned char*)fresh((u32)(sp * sh + 4));
        unsigned char* d = (unsigned char*)fresh((u32)(dp * dh + 4));
        for (int i = 0; i < sp * sh; ++i) s[i] = (unsigned char)rnd();
        if (v == 0) ++g_cov[sf == df ? 1 : 0];
        a[0] = (u32)s, a[1] = (u32)sf, a[2] = (u32)sw, a[3] = (u32)sh, a[4] = (u32)sp;
        a[5] = (u32)d, a[6] = (u32)df, a[7] = (u32)dw, a[8] = (u32)dh, a[9] = (u32)dp;
        na = 10, cdecl_call = true;
        break;
    }
    case G_PIXSIZE: a[0] = rnd() % 34, na = 1, cdecl_call = true, ret_val = true; break;
    case G_FMTNAME: a[0] = rnd() % 34, na = 1, cdecl_call = true, ret_string = true; break;
    case V_CTOR: self = fresh(0x48), ret_val = true; break;
    case V_ASSIGN: self = fresh(0x48), a[0] = (u32)vertex(), na = 1, ret_val = true; break;
    case V_CLIP: {
        u32* va = vertex();
        u32* vb = vertex();
        u32* t = vertex();
        const int alias = (int)(rnd() % 6);
        self = alias == 0 ? va : alias == 1 ? vb : t;
        a[0] = (u32)va, a[1] = (u32)vb, a[2] = bits_of(rnd() % 4 ? (float)uniform(0, 1) : clip_test::maybe_special(uniform(-1, 2), 4));
        na = 3;
        break;
    }
    case M_ASSIGN: case MC_ASSIGN: {
        u32* src = fresh(0x10);
        for (int k = 0; k < 4; ++k) src[k] = rnd();
        self = fresh(0x10), a[0] = (u32)src, na = 1, ret_val = true;
        break;
    }
    case FC_CTOR: self = fresh(0x14), ret_val = true; break;
    case FC_ASSIGN: {
        u32* src = fresh(0x14);
        for (int k = 0; k < 5; ++k) src[k] = rnd();
        self = fresh(0x14), a[0] = (u32)src, na = 1, ret_val = true;
        break;
    }
    case C_SETDEV: self = fresh(0x9e4), a[0] = rnd(), na = 1; break;
    default: break;
    }
    set_cw(cw);
    srt_test::paint_stack();
    u32 ret;
    if (cdecl_call) {
        typedef u32(__cdecl * F10)(u32, u32, u32, u32, u32, u32, u32, u32, u32, u32);
        ret = ((F10)g_fn[v][op])(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9]);
    } else {
        ret = call_thiscall(g_fn[v][op], self, a, na, nullptr);
    }
    const bool leak = fpu_tags() != 0xffff;
    if (leak) fpu_reset(cw);
    g_arena_on = false;
    int k = 0;
    const u32* w = (const u32*)g_arena;
    for (u32 i = 0; i < g_arena_used / 4; ++i) out[k++] = w[i];
    if (ret_string) {
        const char* s = (const char*)ret;
        for (int i = 0; i < 32; ++i) {
            out[k++] = (u32)(unsigned char)s[i];
            if (!s[i]) break;
        }
    } else {
        out[k++] = ret_val ? ret : 0;
    }
    out[k++] = leak;
    return k;
}

static int run_gtformat(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < GF_COUNT; ++op) {
        g_fn[0][op] = GetProcAddress(orig, kGfOps[op].name);
        g_fn[1][op] = GetProcAddress(ours, kGfOps[op].name);
        if (!g_fn[0][op] || !g_fn[1][op]) {
            printf("%-42s missing export\n", kGfOps[op].label);
            return 1;
        }
        if (g_fn[0][op] != g_fn[1][op] && (!filter || filter_hit(kGfOps[op].label, filter))) any = true;
    }
    if (!any) return 0;
    if (!hook_heap(orig, ours)) {  // (also fills the arena with its pattern)
        printf("%-42s imports not found: skipped\n", "GtConvert");
        return 1;
    }
    int failures = 0;
    for (int op = 0; op < GF_COUNT; ++op) {
        if (filter && !filter_hit(kGfOps[op].label, filter)) continue;
        if (g_fn[0][op] == g_fn[1][op]) continue;
        printf("%-42s ", kGfOps[op].label);
        fflush(nullptr);
        Stat sd = {};
        int shown = 0;
        for (u32& c : g_cov) c = 0;
        const bool big = op == G_CONVERT || op == V_CLIP;
        const int n = big ? iterations : iterations / 10;
        for (int it = 0; it < n; ++it) {
            static u32 wa[1 << 15], wb[1 << 15];
            const u64 seed = 0x6f37u ^ cw ^ ((u64)op << 36) ^ ((u64)it << 12);
            g_rng = seed;
            int na = 0;
            if (!guard_orig([&] { na = gf_run(0, op, wa, cw); })) continue;
            u32 keep[2];
            memcpy(keep, g_cov, sizeof keep);
            g_rng = seed;
            int nb = 0;
            guard_ours([&] { nb = gf_run(1, op, wb, cw); });
            memcpy(g_cov, keep, sizeof keep);
            arena_reset();
            const Diff dd = con_diff(wa, na, wb, nb);
            add(sd, dd);
            if (!dd.exact && shown < examples) {
                ++shown;
                printf("\n  mismatch %d (%d vs %d words):\n", it, na, nb);
                for (int i = 0, mm = 0; i < na && i < nb && mm < 8; ++i)
                    if (wa[i] != wb[i]) printf("    word %d (from the end %d): %08x vs %08x\n", i, na - i, wa[i], wb[i]), ++mm;
            }
        }
        const bool ok = sd.exact == sd.n;
        if (!ok) ++failures;
        printf("%8u %12s %22s %22s", sd.n, ok ? "exact" : "DIFF", "(arena)", "");
        if (op == G_CONVERT) printf("  (%u conversions, %u straight copies)", g_cov[0], g_cov[1]);
        printf("\n");
        fflush(nullptr);
    }
    return failures;
}

}  // namespace gtformat_test
using gtformat_test::run_gtformat;
