// Included by ccdiff.cpp after projector.inc. CcSprite, CcTempSprite,
// CcSpriteTemplate and CcRoom::AddVisibleSpritesToRenderList
// (docs/port/cc-replacement.md, "Step 4.5.6").
//
// Each case builds what the function reads in the arena: fake rooms (list of
// sprites at +0x14) and worlds (templates +0x68, materials +0x60), sprites
// and templates made by the original's constructors (the same for both runs)
// and given random fields, a camera as a parentless node with a world
// transform. PostSort draws into a recording device and polygon chain (the
// fields the original sets: screen position, uv x rhw, rhw, colour, flags);
// AddVisibleSpritesToRenderList asks a recording clip. The stack is painted
// first (the template's material copies a stack material's padding).
// Compared: the used arena (the sprites' vftables as tokens), the deletes
// and frees, the records, the result.

#include "../sprite.h"

namespace sprite_test {

using clip_test::fresh;
using projector_test::make_node;

#define SP_OPS(X)                                                                                                   \
    X(ST_CTOR, "CcSpriteTemplate::CcSpriteTemplate", "??0CcSpriteTemplate@@QAE@PAVCcWorld@@@Z")                     \
    X(ST_DTOR, "CcSpriteTemplate::~CcSpriteTemplate", "??1CcSpriteTemplate@@QAE@XZ")                                \
    X(ST_ASSIGN, "CcSpriteTemplate::operator=", "??4CcSpriteTemplate@@QAEAAV0@ABV0@@Z")                             \
    X(ST_SETTEX, "CcSpriteTemplate::SetTexture", "?SetTexture@CcSpriteTemplate@@QAEXPAVGtTexture@@@Z")              \
    X(ST_GETTEX, "CcSpriteTemplate::GetTexture", "?GetTexture@CcSpriteTemplate@@QAEPAVGtTexture@@XZ")               \
    X(ST_ALPHA, "CcSpriteTemplate::SetAlphaMode", "?SetAlphaMode@CcSpriteTemplate@@QAEXW4GT_ALPHA@@@Z")             \
    X(S_CTOR, "CcSprite::CcSprite", "??0CcSprite@@QAE@XZ")                                                          \
    X(S_COPY, "CcSprite::CcSprite(const&)", "??0CcSprite@@QAE@ABV0@@Z")                                             \
    X(S_DTOR, "CcSprite::~CcSprite", "??1CcSprite@@QAE@XZ")                                                         \
    X(S_ASSIGN, "CcSprite::operator=", "??4CcSprite@@QAEAAV0@ABV0@@Z")                                              \
    X(S_RESET, "CcSprite::ResetMembers", "?ResetMembers@CcSprite@@IAEXXZ")                                          \
    X(S_DESTROY, "CcSprite::DestroyMembers", "?DestroyMembers@CcSprite@@IAEXXZ")                                    \
    X(S_DETACH, "CcSprite::DetachFromRoom", "?DetachFromRoom@CcSprite@@IAEXXZ")                                     \
    X(S_GETROOM, "CcSprite::GetRoom", "?GetRoom@CcSprite@@QAEPAVCcRoom@@XZ")                                        \
    X(S_SETROOM, "CcSprite::SetRoom", "?SetRoom@CcSprite@@QAEXPAVCcRoom@@@Z")                                       \
    X(S_SETTMPL, "CcSprite::SetTemplate", "?SetTemplate@CcSprite@@QAEXPAVCcSpriteTemplate@@@Z")                     \
    X(S_SETSIZE, "CcSprite::SetSize", "?SetSize@CcSprite@@QAEXMM@Z")                                                \
    X(S_ADD, "CcSprite::AddToRoom", "?AddToRoom@CcSprite@@QAEPAV1@PAVCcRoom@@@Z")                                   \
    X(S_ATTACH, "CcSprite::AttachToRoom", "?AttachToRoom@CcSprite@@QAEXPAVCcRoom@@@Z")                              \
    X(S_POSTSORT, "CcSprite::PostSort", "?PostSort@CcSprite@@MAEXPAX@Z")                                            \
    X(T_CTOR, "CcTempSprite::CcTempSprite", "??0CcTempSprite@@QAE@AAPAV0@PAVCcRoom@@@Z")                            \
    X(T_COPY, "CcTempSprite::CcTempSprite(const&)", "??0CcTempSprite@@QAE@ABV0@@Z")                                 \
    X(T_DTOR, "CcTempSprite::~CcTempSprite", "??1CcTempSprite@@QAE@XZ")                                             \
    X(T_ASSIGN, "CcTempSprite::operator=", "??4CcTempSprite@@QAEAAV0@ABV0@@Z")                                      \
    X(R_SPRITES, "CcRoom::AddVisibleSpritesToRenderList",                                                           \
      "?AddVisibleSpritesToRenderList@CcRoom@@IAEXPAVCcCamera@@AAVCcRenderList@@PAVCcSprite@@@Z")
enum SpOpId {
#define SP_ID(id, label, name) id,
    SP_OPS(SP_ID)
#undef SP_ID
        SP_COUNT
};
static const struct {
    const char* label;
    const char* name;
} kSpOps[SP_COUNT] = {
#define SP_DEF(id, label, name) {label, name},
    SP_OPS(SP_DEF)
#undef SP_DEF
};
static const void* g_fn[2][SP_COUNT];
static u32 g_vft[2][3];  // CcSprite, CcTempSprite, CcSortObject (orig, ours)
static u32 g_cov[3];     // PostSort: quads drawn; AddVisibleSprites: clip calls, sprites sorted

static u32 orig(int op, void* self, const u32* a, int n) {
    srt_test::paint_stack();
    return call_thiscall(g_fn[0][op], self, a, n, nullptr);
}
static float fs(double a, double b, u32 odds) { return clip_test::maybe_special(uniform(a, b), odds); }

// ---- records -------------------------------------------------------------------------

static const int kMaxLog = 1 << 13;
static u32 g_log[kMaxLog];
static int g_nlog;
static void log_word(u32 w) {
    if (g_nlog < kMaxLog) g_log[g_nlog++] = w;
}
static u32 hash3(u32 a, u32 b, u32 c) { return (a * 0x9e3779b1u) ^ (b * 0x85ebca77u) ^ (c * 0xc2b2ae3du); }

struct Device {  // GtDevice slots 16 (Begin) and 17 (End)
    void s0();
    void begin(void* m, int a, int b);
    void end();
};
void Device::s0() { log_word(0xdead0001u); }
void Device::begin(void* m, int a, int b) { log_word(0xb0000000u), log_word((u32)m), log_word((u32)a), log_word((u32)b); }
void Device::end() { log_word(0xe0000000u); }
struct Sink {  // CcPolyProcess slot 0
    void process(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c, int stage);
};
void Sink::process(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c, int stage) {
    ++g_cov[0];
    log_word(0x90000000u | (u32)stage);
    CcPolyVertex* const v[3] = {&a, &b, &c};
    for (CcPolyVertex* p : v) {
        const GtVertex& g = p->gt;
        log_word((u32)g.has_uv | (u32)g.rhw_valid << 8 | (u32)g.projected << 16);
        const float* fl[] = {&g.sx, &g.sy, &g.r, &g.g, &g.b, &g.a, &g.uw, &g.vw, &g.rhw};
        for (const float* q : fl) log_word(bits_of(*q));
    }
}
struct Clip {  // CcScreenClip slot 2
    void s0();
    bool visible(CcCoord3d& c, float r);
};
void Clip::s0() { log_word(0xdead0002u); }
bool Clip::visible(CcCoord3d& c, float r) {
    ++g_cov[1];
    log_word(0xc1000000u), log_word(bits_of(c.x)), log_word(bits_of(c.y)), log_word(bits_of(c.z)), log_word(bits_of(r));
    return (hash3(bits_of(c.x), bits_of(c.z), bits_of(r)) >> 9) % 5 != 0;
}
static u32 g_dev_vft[18], g_sink_vft[2], g_clip_vft[3];

// ---- fakes ---------------------------------------------------------------------------

static u32 g_tex[3] = {0x7a001000u, 0x7a002000u, 0x7a003000u};
static u32* new_world() {
    u32* w = fresh(0x80);
    w[0x60 / 4] = 0, w[0x68 / 4] = 0;
    return w;
}
static u32* new_room(u32* w) {
    u32* r = fresh(0x60);
    r[0x14 / 4] = 0;
    r[0x2c / 4] = (u32)(w ? w : new_world());
    return r;
}
static u32* new_template(u32* w) {
    u32* t = fresh(0x10);
    const u32 a = (u32)w;
    orig(ST_CTOR, t, &a, 1);
    return t;
}
// A sprite by the original's constructor, its fields random, in room r (the
// original's AttachToRoom) or not.
static u32* new_sprite(u32* r, bool temp = false, u32** list = nullptr) {
    u32* s = fresh(temp ? 0x84 : 0x80);
    if (temp) {
        const u32 a[2] = {(u32)list, (u32)(r ? r : new_room(nullptr))};
        orig(T_CTOR, s, a, 2);
    } else {
        orig(S_CTOR, s, nullptr, 0);
        if (r) {
            const u32 a = (u32)r;
            orig(S_ATTACH, s, &a, 1);
        }
    }
    float* f = (float*)s;
    unsigned char* b = (unsigned char*)s;
    s[1] = rnd(), s[2] = rnd();
    for (int k = 0; k < 3; ++k) f[0x18 / 4 + k] = fs(-50, 50, 40);  // the node's result
    f[0x20 / 4] = rnd() % 8 ? uniform(0.5, 300) : fs(-20, 0, 6);
    for (int k = 0; k < 3; ++k) f[0x24 / 4 + k] = fs(-50, 50, 40);
    s[0x3c / 4] = rnd() % 6 ? (u32)new_template(new_world()) : 0;
    if (rnd() & 1) {
        const float hw = fs(0.1, 10, 30), hh = fs(0.1, 10, 30);
        f[0x44 / 4] = hw, f[0x48 / 4] = hh;
        f[0x40 / 4] = (float)__builtin_sqrt((double)hw * hw + (double)hh * hh);
    }
    for (int k = 0; k < 3; ++k) s[0x50 / 4 + k] = rnd();
    b[0x5c] = (unsigned char)rnd();
    if (rnd() % 6 == 0) b[0x5d] = rnd() & 1 ? 0 : 2;
    if (rnd() % 8 == 0) b[0x4c] = (unsigned char)(rnd() % 3);  // detached, whatever the room
    for (int k = 0; k < 4; ++k) f[0x6c / 4 + k] = fs(0, 1, 30);
    f[0x7c / 4] = rnd() & 1 ? 0.0f : fs(-7, 7, 30);
    return s;
}
// Sprites in a room (0-3 more around the one under test).
static u32* sprite_in_room(u32* r) {
    for (int n = (int)(rnd() % 3); n > 0; --n) new_sprite(r);
    u32* s = new_sprite(r);
    for (int n = (int)(rnd() % 2); n > 0; --n) new_sprite(r);
    return s;
}
// PostSort's camera data: the camera's +0xf8 onwards (device first).
static u32* camera_data() {
    u32* cd = fresh(0x900);
    float* f = (float*)cd;
    u32* dev = fresh(4);
    dev[0] = (u32)g_dev_vft;
    cd[0] = (u32)dev;
    f[0x810 / 4] = fs(100, 900, 50);
    f[0x82c / 4] = rnd() & 1 ? 0.0f : fs(-7, 7, 30);
    f[0x830 / 4] = rnd() & 1 ? 1.0f : fs(0.05, 2, 30);
    f[0x83c / 4] = uniform(100, 500), f[0x840 / 4] = uniform(80, 400);
    u32* sink = fresh(12);
    sink[0] = (u32)g_sink_vft;
    u32* chain = fresh(12);
    chain[1] = (u32)sink;
    cd[0x85c / 4] = (u32)chain;
    return cd;
}

// ---- a run ---------------------------------------------------------------------------

static u32 token(u32 x) {
    for (int d = 0; d < 2; ++d)
        for (int c = 0; c < 3; ++c)
            if (x == g_vft[d][c]) return 0x7ff7e000u + (u32)c;
    return x;
}

static int sp_run(int v, int op, u32* out, unsigned short cw) {
    arena_reset();
    g_arena_on = true;
    g_nlog = 0;
    set_cw(0x027f);
    void* self = nullptr;
    u32 a[3] = {0, 0, 0};
    int na = 0;
    bool ret_val = false;
    switch (op) {
    case ST_CTOR: {
        u32* w = new_world();
        for (int n = (int)(rnd() % 3); n > 0; --n) new_template(w);
        self = fresh(0x10), a[0] = (u32)w, na = 1, ret_val = true;
        break;
    }
    case ST_DTOR: {
        u32* w = new_world();
        u32* t[4];
        const int n = 1 + (int)(rnd() % 4);
        for (int i = 0; i < n; ++i) t[i] = new_template(w);
        u32* s = t[rnd() % (u32)n];
        if (rnd() % 6 == 0) s[3] = 0;
        self = s;
        break;
    }
    case ST_ASSIGN: self = fresh(0x10), a[0] = (u32)fresh(0x10), na = 1, ret_val = true; break;
    case ST_SETTEX: case ST_GETTEX: case ST_ALPHA: {
        u32* t = fresh(0x10);
        t[3] = (u32)fresh(0x60);
        self = t;
        if (op == ST_GETTEX) ret_val = true;
        else a[0] = op == ST_SETTEX ? g_tex[rnd() % 3] : rnd() % 5, na = 1;
        break;
    }
    case S_CTOR: self = fresh(0x80), ret_val = true; break;
    case T_CTOR: {
        u32* r = new_room(nullptr);
        u32** list = (u32**)fresh(4);
        *list = nullptr;
        for (int n = (int)(rnd() % 3); n > 0; --n) new_sprite(r, true, list);
        if (rnd() & 1) new_sprite(r);
        self = fresh(0x84), a[0] = (u32)list, a[1] = (u32)r, na = 2, ret_val = true;
        break;
    }
    case S_COPY: case S_ASSIGN: case T_COPY: case T_ASSIGN: {
        const bool t = op == T_COPY || op == T_ASSIGN;
        self = fresh(t ? 0x84 : 0x80), a[0] = (u32)fresh(t ? 0x84 : 0x80), na = 1, ret_val = true;
        break;
    }
    case T_DTOR: {
        u32* r = new_room(nullptr);
        u32** list = (u32**)fresh(4);
        *list = nullptr;
        for (int n = 1 + (int)(rnd() % 4); n > 0; --n) new_sprite(rnd() & 1 ? r : new_room(nullptr), true, list);
        self = *list;
        break;
    }
    case S_DTOR: case S_RESET: case S_DESTROY: case S_DETACH: case S_GETROOM: case S_SETTMPL: case S_SETROOM:
    case S_ADD: case S_ATTACH: {
        u32* r = new_room(nullptr);
        u32* s = rnd() % 4 ? sprite_in_room(r) : new_sprite(nullptr);
        self = s;
        if (op == S_GETROOM) ret_val = true;
        if (op == S_SETTMPL) a[0] = (u32)fresh(0x10), na = 1;
        if (op == S_SETROOM || op == S_ADD || op == S_ATTACH) {
            const u32 k = rnd() % 5;
            u32* t = k == 0 && op == S_SETROOM ? nullptr : k == 1 ? r : new_room(nullptr);
            if (t && t != r && (rnd() & 1)) new_sprite(t);
            a[0] = (u32)t, na = 1;
            if (op == S_ADD) ret_val = true, ((unsigned char*)s)[0x4c] = rnd() % 3 ? 1 : 0;
        }
        break;
    }
    case S_SETSIZE: self = new_sprite(nullptr), a[0] = bits_of(fs(0, 30, 20)), a[1] = bits_of(fs(0, 30, 20)), na = 2; break;
    case S_POSTSORT: self = new_sprite(nullptr), a[0] = (u32)camera_data(), na = 1; break;
    case R_SPRITES: {
        u32* c = fresh(0x9e4);
        make_node(c, rnd() % 4 ? 1.0f : uniform(0.5, 2), 100);
        float* cf = (float*)c;
        cf[0x92c / 4] = rnd() % 6 ? uniform(20, 400) : fs(0, 50, 4);
        cf[0x914 / 4] = fs(1e-4, 1e-2, 40);
        u32* r = new_room(nullptr);
        for (int n = (int)(rnd() % 8); n > 0; --n) {
            u32* s = new_sprite(r);
            s[0xc / 4] = 0;  // no parent node: the result is the local position in the camera's space
            s[0x10 / 4] = rnd() % 4 ? rnd() : (u32)c[7];  // the relation cached, or not
        }
        u32* l = fresh(0x28);
        for (int k = 0; k < 10; ++k) l[k] = 0;
        u32* clip = fresh(4);
        clip[0] = (u32)g_clip_vft;
        l[7] = (u32)clip;
        if (rnd() & 1) {
            u32* e = fresh(0xc);
            e[1] = 0;
            l[6] = (u32)e;
        }
        self = r, a[0] = (u32)c, a[1] = (u32)l, a[2] = r[0x14 / 4], na = 3;
        break;
    }
    default: break;
    }
    set_cw(cw);
    srt_test::paint_stack();
    u32 ret = call_thiscall(g_fn[v][op], self, a, na, nullptr);
    const bool leak = fpu_tags() != 0xffff;
    if (leak) fpu_reset(cw);
    if (!ret_val) ret = 0;
    g_arena_on = false;
    if (op == R_SPRITES && v == 0)
        for (u32 p = ((u32*)a[1])[6]; p; p = *(u32*)(p + 4)) ++g_cov[2];
    int k = 0;
    const u32* w = (const u32*)g_arena;
    for (u32 i = 0; i < g_arena_used / 4; ++i) out[k++] = token(w[i]);
    out[k++] = (u32)g_ndel;
    for (int i = 0; i < g_ndel; ++i) out[k++] = g_dels[i];
    out[k++] = token(ret);
    out[k++] = leak;
    out[k++] = (u32)g_nlog;
    for (int i = 0; i < g_nlog; ++i) out[k++] = g_log[i];
    return k;
}

static int run_sprites(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < SP_COUNT; ++op) {
        g_fn[0][op] = GetProcAddress(orig, kSpOps[op].name);
        g_fn[1][op] = GetProcAddress(ours, kSpOps[op].name);
        if (!g_fn[0][op] || !g_fn[1][op]) {
            printf("%-42s missing export\n", kSpOps[op].label);
            return 1;
        }
        if (g_fn[0][op] != g_fn[1][op] && (!filter || filter_hit(kSpOps[op].label, filter))) any = true;
    }
    if (!any) return 0;
    static const char* const vft[3] = {"??_7CcSprite@@6B@", "??_7CcTempSprite@@6B@", "??_7CcSortObject@@6B@"};
    for (int d = 0; d < 2; ++d)
        for (int c = 0; c < 3; ++c) g_vft[d][c] = (u32)GetProcAddress(d ? ours : orig, vft[c]);
    {
        void (Device::*d0)() = &Device::s0;
        void (Device::*d16)(void*, int, int) = &Device::begin;
        void (Device::*d17)() = &Device::end;
        for (u32& s : g_dev_vft) memcpy(&s, &d0, 4);
        memcpy(&g_dev_vft[16], &d16, 4);
        memcpy(&g_dev_vft[17], &d17, 4);
        void (Sink::*p0)(CcPolyVertex&, CcPolyVertex&, CcPolyVertex&, int) = &Sink::process;
        for (u32& s : g_sink_vft) memcpy(&s, &p0, 4);
        void (Clip::*c0)() = &Clip::s0;
        bool (Clip::*c2)(CcCoord3d&, float) = &Clip::visible;
        for (u32& s : g_clip_vft) memcpy(&s, &c0, 4);
        memcpy(&g_clip_vft[2], &c2, 4);
    }
    if (!hook_heap(orig, ours) || !hook_strings(orig, ours)) {
        printf("%-42s imports not found: skipped\n", "CcSprite");
        return 1;
    }
    int failures = 0;
    for (int op = 0; op < SP_COUNT; ++op) {
        if (filter && !filter_hit(kSpOps[op].label, filter)) continue;
        if (g_fn[0][op] == g_fn[1][op]) continue;
        printf("%-42s ", kSpOps[op].label);
        fflush(nullptr);
        Stat sd = {};
        int shown = 0;
        for (u32& c : g_cov) c = 0;
        const bool big = op == S_POSTSORT || op == R_SPRITES || op == S_SETSIZE;
        const int n = big ? iterations : iterations / 10;
        for (int it = 0; it < n; ++it) {
            static u32 wa[1 << 16], wb[1 << 16];
            const u64 seed = 0x5b17u ^ cw ^ ((u64)op << 36) ^ ((u64)it << 12);
            g_rng = seed;
            int na = 0;
            if (!guard_orig([&] { na = sp_run(0, op, wa, cw); })) continue;
            u32 keep[3];
            memcpy(keep, g_cov, sizeof keep);
            g_rng = seed;
            int nb = 0;
            guard_ours([&] { nb = sp_run(1, op, wb, cw); });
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
        if (op == S_POSTSORT) printf("  (%u triangles drawn)", g_cov[0]);
        if (op == R_SPRITES) printf("  (%u clip calls, %u sprites sorted)", g_cov[1], g_cov[2]);
        printf("\n");
        fflush(nullptr);
    }
    return failures;
}

}  // namespace sprite_test
using sprite_test::run_sprites;
