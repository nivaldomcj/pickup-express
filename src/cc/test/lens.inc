// Included by ccdiff.cpp after sprite.inc. CcLensEffect (with its pool),
// CcSplineData, CcCameraData and CcRoom::AddVisibleLights
// (docs/port/cc-replacement.md, "Step 4.5.7.1").
//
// Each case builds what the function reads in the arena: lights (CcLight
// fields by offset; parentless nodes with a world transform for the camera
// relation), their lens flares, effects out of each DLL's own pool, a
// camera (a parentless node, its screen fields, a main screen clip that
// records and answers) and splines. The flare and star quads go to a
// recording polygon process. Both DLLs' lens pools are emptied before each
// case and zeroed after the test. Compared: the arena (pool addresses as
// offsets), the first pool slots, the counter and next slot, the deletes,
// the records, the result.

#include "../camera.h"

namespace lens_test {

using clip_test::fresh;
using projector_test::make_node;

#define LE_OPS(X)                                                                                                \
    X(LE_NEW, "CcLensEffect::operator new", "??2CcLensEffect@@SAPAXI@Z")                                         \
    X(LE_DELETE, "CcLensEffect::operator delete", "??3CcLensEffect@@SAXPAX@Z")                                   \
    X(LE_CTOR0, "CcLensEffect::CcLensEffect", "??0CcLensEffect@@QAE@XZ")                                         \
    X(LE_CTOR1, "CcLensEffect::CcLensEffect(CcLight*)", "??0CcLensEffect@@QAE@PAVCcLight@@@Z")                   \
    X(LE_DTOR, "CcLensEffect::~CcLensEffect", "??1CcLensEffect@@QAE@XZ")                                         \
    X(LE_ASSIGN, "CcLensEffect::operator=", "??4CcLensEffect@@QAEAAV0@ABV0@@Z")                                  \
    X(LE_WBUF, "CcLensEffect::GetWBufferValue", "?GetWBufferValue@CcLensEffect@@QAEXPAVCcCamera@@@Z")            \
    X(LE_FLARE, "CcLensEffect::RenderLensFlare", "?RenderLensFlare@CcLensEffect@@QAEXPAVCcCamera@@@Z")           \
    X(LE_STAR, "CcLensEffect::RenderLensStar", "?RenderLensStar@CcLensEffect@@QAEXPAVCcCamera@@@Z")              \
    X(SP_CTOR, "CcSplineData::CcSplineData", "??0CcSplineData@@QAE@AAVCcCoord3d@@000@Z")                         \
    X(SP_ASSIGN, "CcSplineData::operator=", "??4CcSplineData@@QAEAAV0@ABV0@@Z")                                  \
    X(SP_GETPOS, "CcSplineData::GetPos", "?GetPos@CcSplineData@@QAE?AVCcCoord3d@@M@Z")                           \
    X(CD_CTOR, "CcCameraData::CcCameraData", "??0CcCameraData@@QAE@XZ")                                          \
    X(CD_ASSIGN, "CcCameraData::operator=", "??4CcCameraData@@QAEAAV0@ABV0@@Z")                                  \
    X(R_LIGHTS, "CcRoom::AddVisibleLights", "?AddVisibleLights@CcRoom@@IAEXPAVCcCamera@@PAVCcScreenClip@@@Z")
enum LeOpId {
#define LE_ID(id, label, name) id,
    LE_OPS(LE_ID)
#undef LE_ID
        LE_COUNT
};
static const struct {
    const char* label;
    const char* name;
} kLeOps[LE_COUNT] = {
#define LE_DEF(id, label, name) {label, name},
    LE_OPS(LE_DEF)
#undef LE_DEF
};
static const void* g_fn[2][LE_COUNT];
static u32 g_cov[3];  // quads' triangles; point tests; effects made

static float fs(double a, double b, u32 odds) { return clip_test::maybe_special(uniform(a, b), odds); }

// ---- the pool ------------------------------------------------------------------------

// In the render pools (pool.h): lens effects at 0x5c800, their counter at
// 0xc741c; the next slot is the third of the render next slots.
static const u32 kLensOff = 0x5c800, kCountOff = 0xc741c, kPoolsBytes = 0xc7404 + 0x3c;
// PUE1's Cc.dll (src/cc/release.h): its .data a page later (tools: the instructions
// that use them, in paired functions).
#ifdef PUX_PUE1
static const u32 kOrigNextRva = 0x59088;
#else
static const u32 kOrigNextRva = 0x58088;
#endif
static const int kSlots = 48;
static unsigned char* g_base[2];
static u32* g_counter[2];
static unsigned char** g_next[2];
static bool g_known;
static void reset_pool(unsigned char pattern) {
    for (int d = 0; d < 2; ++d) {
        memset(g_base[d] + kLensOff, pattern, kSlots * 0x2c);
        memset(g_counter[d], 0, 12);
        g_next[d][2] = g_base[d] + kLensOff;
    }
}
static bool find_pool(void* orig, void* ours) {
    if (g_known) return true;
    void* const dll[2] = {orig, ours};
    for (int d = 0; d < 2; ++d) {
        unsigned char* const p = (unsigned char*)((void*(__cdecl*)(unsigned))g_fn[d][LE_NEW])(0x2c);
        ((void(__cdecl*)(void*))g_fn[d][LE_DELETE])(p);
        g_base[d] = p - kLensOff;
        g_counter[d] = (u32*)(g_base[d] + kCountOff);
        const unsigned char* b = (const unsigned char*)dll[d];
        const u32 pe = *(const u32*)(b + 0x3c);
        const unsigned nsec = *(const unsigned short*)(b + pe + 6), opt = *(const unsigned short*)(b + pe + 20);
        g_next[d] = nullptr;
        for (unsigned sct = 0; sct < nsec && !g_next[d]; ++sct) {
            const unsigned char* sh = b + pe + 24 + opt + 40 * sct;
            if (!(*(const u32*)(sh + 36) & 0x80000000u)) continue;
            const u32* w = (const u32*)(b + *(const u32*)(sh + 12));
            const u32 n = *(const u32*)(sh + 8) / 4;
            for (u32 i = 0; i + 3 <= n; ++i)
                if (w[i + 2] == (u32)p && w[i] - (u32)g_base[d] < kPoolsBytes && w[i + 1] - (u32)g_base[d] < kPoolsBytes) {
                    g_next[d] = (unsigned char**)(w + i);
                    break;
                }
        }
        if (!g_next[d]) {
            printf("%-42s the %s next slots not found\n", "CcLensEffect", d ? "our" : "original's");
            return false;
        }
    }
    if ((unsigned char*)g_next[0] != (unsigned char*)orig + kOrigNextRva) {
        printf("%-42s the original's next slots are not at their RVA\n", "CcLensEffect");
        return false;
    }
    g_known = true;
    return true;
}
static u32 token(u32 x) {
    for (int d = 0; d < 2; ++d) {
        const u32 off = x - (u32)g_base[d];
        if (off < kPoolsBytes) return 0x7e000000u + off;
    }
    return x;
}

// ---- records -------------------------------------------------------------------------

static const int kMaxLog = 1 << 14;
static u32 g_log[kMaxLog];
static int g_nlog;
static void log_word(u32 w) {
    if (g_nlog < kMaxLog) g_log[g_nlog++] = w;
}
static u32 hash3(u32 a, u32 b, u32 c) { return (a * 0x9e3779b1u) ^ (b * 0x85ebca77u) ^ (c * 0xc2b2ae3du); }
struct Clip {  // CcScreenClip: slot 0 ProcessPoly (records), slot 3 IsPointVisible
    void process(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c, int stage);
    void s1();
    bool point(CcCoord3d& p);
};
void Clip::process(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c, int stage) {
    ++g_cov[0];
    log_word(0x90000000u | (u32)stage), log_word((u32)this);
    CcPolyVertex* const v[3] = {&a, &b, &c};
    for (CcPolyVertex* p : v) {
        const GtVertex& g = p->gt;
        log_word((u32)g.has_uv | (u32)g.rhw_valid << 8 | (u32)g.projected << 16);
        const float* fl[] = {&g.sx, &g.sy, &g.r, &g.g, &g.b, &g.a, &g.uw, &g.vw, &g.rhw};
        for (const float* q : fl) log_word(bits_of(*q));
    }
}
void Clip::s1() { log_word(0xdead0001u); }
bool Clip::point(CcCoord3d& p) {
    ++g_cov[1];
    log_word(0xc3000000u), log_word((u32)this), log_word(bits_of(p.x)), log_word(bits_of(p.y)), log_word(bits_of(p.z));
    return (hash3(bits_of(p.x), bits_of(p.z), (u32)this) >> 9) % 4 != 0;
}
static u32 g_clip_vft[5];

// ---- fakes ---------------------------------------------------------------------------

static u32* new_clip() {
    u32* c = fresh(0xc);
    c[0] = (u32)g_clip_vft;
    return c;
}
static u32 g_cam_hash;
static u32* new_camera() {
    u32* c = fresh(0x9e4);
    make_node(c, rnd() % 4 ? 1.0f : uniform(0.5, 2), 100);
    g_cam_hash = c[7];
    float* f = (float*)c;
    f[0x908 / 4] = fs(150, 900, 50);
    f[0x928 / 4] = rnd() & 1 ? 1.0f : fs(0.05, 2, 30);
    f[0x92c / 4] = fs(20, 1500, 30);
    f[0x934 / 4] = uniform(100, 500), f[0x938 / 4] = uniform(80, 400);
    f[0x93c / 4] = uniform(0, 100), f[0x944 / 4] = uniform(300, 640);
    c[0x950 / 4] = (u32)new_clip();
    return c;
}
// A light (fields by offset) with a lens flare (or none).
static u32* new_light() {
    u32* l = fresh(0x178);
    make_node(l, uniform(0.5, 2), 200);
    l[5] = rnd() % 4 == 0 ? g_cam_hash : rnd();
    float* f = (float*)l;
    unsigned char* b = (unsigned char*)l;
    if (rnd() % 8) {
        u32* fl = fresh(0x18);
        fl[0x14 / 4] = 0;
        l[0x150 / 4] = (u32)fl;
    } else {
        l[0x150 / 4] = 0;
    }
    b[0x14d] = rnd() % 8 ? 1 : (rnd() & 1 ? 0 : 2);
    b[0x14e] = rnd() % 4 == 0;
    for (int k = 0; k < 3; ++k) f[0x134 / 4 + k] = fs(0, 1, 30);
    f[0x154 / 4] = fs(0, 30, 30), f[0x158 / 4] = rnd() % 4 ? fs(0, 2, 30) : 0.0f;
    f[0x15c / 4] = fs(0, 30, 30), f[0x160 / 4] = rnd() % 4 ? fs(0, 2, 30) : 0.0f;
    for (int k = 0; k < 3; ++k) f[0x164 / 4 + k] = uniform(-1, 1);
    f[0x170 / 4] = rnd() & 1 ? 3.14159274f : fs(0, 2.5, 30);
    f[0x174 / 4] = fs(0, 3.2, 30);
    f[0x114 / 4] = fs(0, 4, 30);
    l[0x108 / 4] = 0;
    return l;
}
// An effect in the arena or from DLL v's pool, its fields random.
static int g_v;
static u32* new_effect(bool pooled) {
    u32* e = pooled ? (u32*)((void*(__cdecl*)(unsigned))g_fn[g_v][LE_NEW])(0x2c) : fresh(0x2c);
    float* f = (float*)e;
    for (int k = 0; k < 11; ++k) e[k] = rnd();
    e[0] = 0;
    e[1] = (u32)new_light();
    for (int k = 0; k < 3; ++k) f[2 + k] = fs(-50, 50, 40);
    f[4] = rnd() % 8 ? uniform(0.5, 1500) : fs(-5, 1, 6);
    f[5] = uniform(0, 640), f[6] = uniform(0, 480);
    f[7] = rnd() % 4 ? fs(0, 1, 30) : 2.0f;
    f[8] = rnd() % 4 ? fs(0, 1, 30) : 1.0f;
    f[9] = fs(0, 1, 30);
    ((unsigned char*)e)[0x28] = (unsigned char)(rnd() % 3);
    return e;
}
static u32* coord() {
    u32* p = fresh(12);
    for (int k = 0; k < 3; ++k) ((float*)p)[k] = fs(-100, 100, 30);
    return p;
}

// ---- a run ---------------------------------------------------------------------------

static int le_run(int v, int op, u32* out, unsigned short cw) {
    arena_reset();
    reset_pool(0xcd);
    g_arena_on = true;
    g_v = v;
    g_nlog = 0;
    set_cw(0x027f);
    void* self = nullptr;
    u32 a[4] = {0, 0, 0, 0};
    int na = 0;
    bool ret_val = false, cdecl_call = false;
    u32 st0[3] = {0, 0, 0};
    switch (op) {
    case LE_NEW: case LE_DELETE: {
        u32* live[6];
        const int n = (int)(rnd() % 6);
        for (int i = 0; i < n; ++i) live[i] = (u32*)((void*(__cdecl*)(unsigned))g_fn[v][LE_NEW])(0x2c);
        cdecl_call = true;
        if (op == LE_NEW) a[0] = 0x2c, ret_val = true;
        else a[0] = n ? (u32)live[(rnd() & 1) ? n - 1 : rnd() % n] : (u32)fresh(0x2c);
        break;
    }
    case LE_CTOR0: self = fresh(0x2c), ret_val = true; break;
    case LE_CTOR1: {  // the light must have a flare (the constructor reads its list unchecked)
        u32* l = new_light();
        if (!l[0x150 / 4]) {
            u32* fl = fresh(0x18);
            fl[0x14 / 4] = rnd() & 1 ? (u32)fresh(0x2c) : 0;
            l[0x150 / 4] = (u32)fl;
        }
        self = fresh(0x2c), a[0] = (u32)l, na = 1, ret_val = true;
        break;
    }
    case LE_ASSIGN: self = fresh(0x2c), a[0] = (u32)fresh(0x2c), na = 1, ret_val = true; break;
    case LE_DTOR: {
        u32* head = nullptr;
        for (int n = 1 + (int)(rnd() % 4); n > 0; --n) {
            u32* e = new_effect(true);
            e[0] = (u32)head;
            head = e;
        }
        self = head;
        break;
    }
    case LE_WBUF: case LE_FLARE: case LE_STAR: {
        u32* c = new_camera();
        self = new_effect(rnd() & 1), a[0] = (u32)c, na = 1;
        break;
    }
    case SP_CTOR: self = fresh(0x30), a[0] = (u32)coord(), a[1] = (u32)coord(), a[2] = (u32)coord(), a[3] = (u32)coord(), na = 4, ret_val = true; break;
    case SP_ASSIGN: self = fresh(0x30), a[0] = (u32)fresh(0x30), na = 1, ret_val = true; break;
    case SP_GETPOS: {
        u32* s = fresh(0x30);
        for (int k = 0; k < 12; ++k) ((float*)s)[k] = fs(-100, 100, 40);
        self = s, a[0] = (u32)fresh(12), a[1] = bits_of(rnd() % 8 ? uniform(0, 1) : fs(-2, 3, 10)), na = 2, ret_val = true;
        break;
    }
    case CD_CTOR: self = fresh(0x870), ret_val = true; break;
    case CD_ASSIGN: self = fresh(0x870), a[0] = (u32)fresh(0x870), na = 1, ret_val = true; break;
    case R_LIGHTS: {
        u32* c = new_camera();
        u32* r = fresh(0x60);
        u32* head = nullptr;
        for (int n = (int)(rnd() % 6); n > 0; --n) {
            u32* l = new_light();
            l[0x108 / 4] = (u32)head;
            head = l;
        }
        r[0x30 / 4] = (u32)head;
        self = r, a[0] = (u32)c, a[1] = rnd() & 1 ? c[0x950 / 4] : (u32)new_clip(), na = 2;
        break;
    }
    default: break;
    }
    (void)st0;
    set_cw(cw);
    srt_test::paint_stack();
    u32 ret;
    if (cdecl_call) ret = ((u32(__cdecl*)(u32))g_fn[v][op])(a[0]);
    else ret = call_thiscall(g_fn[v][op], self, a, na, nullptr);
    const bool leak = fpu_tags() != 0xffff;
    if (leak) fpu_reset(cw);
    if (!ret_val) ret = 0;
    g_arena_on = false;
    if (v == 0 && op == R_LIGHTS) g_cov[2] += g_counter[0][0];
    int k = 0;
    const u32* w = (const u32*)g_arena;
    for (u32 i = 0; i < g_arena_used / 4; ++i) out[k++] = token(w[i]);
    for (int i = 0; i < kSlots * 11; ++i) out[k++] = token(((const u32*)(g_base[v] + kLensOff))[i]);
    for (int i = 0; i < 3; ++i) out[k++] = g_counter[v][i];
    out[k++] = token((u32)g_next[v][2]);
    out[k++] = (u32)g_ndel;
    for (int i = 0; i < g_ndel; ++i) out[k++] = g_dels[i];
    out[k++] = token(ret);
    out[k++] = leak;
    out[k++] = (u32)g_nlog;
    for (int i = 0; i < g_nlog; ++i) out[k++] = g_log[i];
    return k;
}

static int run_lens(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < LE_COUNT; ++op) {
        g_fn[0][op] = GetProcAddress(orig, kLeOps[op].name);
        g_fn[1][op] = GetProcAddress(ours, kLeOps[op].name);
        if (!g_fn[0][op] || !g_fn[1][op]) {
            printf("%-42s missing export\n", kLeOps[op].label);
            return 1;
        }
        if (g_fn[0][op] != g_fn[1][op] && (!filter || filter_hit(kLeOps[op].label, filter))) any = true;
    }
    if (!any) return 0;
    {
        void (Clip::*c0)(CcPolyVertex&, CcPolyVertex&, CcPolyVertex&, int) = &Clip::process;
        void (Clip::*c1)() = &Clip::s1;
        bool (Clip::*c3)(CcCoord3d&) = &Clip::point;
        for (u32& s : g_clip_vft) memcpy(&s, &c1, 4);
        memcpy(&g_clip_vft[0], &c0, 4);
        memcpy(&g_clip_vft[3], &c3, 4);
    }
    if (!find_pool(orig, ours)) return 1;
    if (!hook_heap(orig, ours)) {
        printf("%-42s imports not found: skipped\n", "CcLensEffect");
        return 1;
    }
    int failures = 0;
    for (int op = 0; op < LE_COUNT; ++op) {
        if (filter && !filter_hit(kLeOps[op].label, filter)) continue;
        if (g_fn[0][op] == g_fn[1][op]) continue;
        printf("%-42s ", kLeOps[op].label);
        fflush(nullptr);
        Stat sd = {};
        int shown = 0;
        for (u32& c : g_cov) c = 0;
        const bool big = op == LE_FLARE || op == LE_STAR || op == LE_WBUF || op == SP_CTOR || op == SP_GETPOS || op == R_LIGHTS;
        const int n = big ? iterations : iterations / 10;
        for (int it = 0; it < n; ++it) {
            static u32 wa[1 << 16], wb[1 << 16];
            const u64 seed = 0x1e45u ^ cw ^ ((u64)op << 36) ^ ((u64)it << 12);
            g_rng = seed;
            int na = 0;
            if (!guard_orig([&] { na = le_run(0, op, wa, cw); })) continue;
            u32 keep[3];
            memcpy(keep, g_cov, sizeof keep);
            g_rng = seed;
            int nb = 0;
            guard_ours([&] { nb = le_run(1, op, wb, cw); });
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
        printf("%8u %12s %22s %22s", sd.n, ok ? "exact" : "DIFF", "(arena, pool)", "");
        if (op == LE_FLARE || op == LE_STAR) printf("  (%u triangles)", g_cov[0]);
        if (op == R_LIGHTS) printf("  (%u point tests, %u effects)", g_cov[1], g_cov[2]);
        printf("\n");
        fflush(nullptr);
    }
    reset_pool(0);
    return failures;
}

}  // namespace lens_test
using lens_test::run_lens;
