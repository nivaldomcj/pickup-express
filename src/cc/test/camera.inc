// Included by ccdiff.cpp after lens.inc. CcCamera (docs/port/cc-replacement.md,
// "Step 4.5.7.2"); RenderLayerPolys is tested in objpoly.inc.
//
// Arena cases: cameras made by the original's constructor (the same for
// both runs), their node, projection, window, this and last frame's
// transforms random; a recording device (slots 0, 15, 16, 17, 19); render
// lists, rooms and splines for the temporary sprites (sizes kept above a
// 40th of the step, so that the halving ends soon).
//
// Scene cases (the town of line.inc, loaded once by the original):
// SetPosAndTracePortals from a point of a room to another; Render and
// RenderRoom from a camera in a room, looking anywhere. Before each run the
// scene's relation hashes and material stamps are cleared, so that both
// DLLs start from the same state; RenderRoom's lens effects go back to the
// running DLL's pool after it. Compared: the arena (vftables as tokens),
// the deletes, the result, the device record (its first words, its length
// and a hash of all of it) and a hash of the scene's nodes, lights and
// materials afterwards.

#include "../camera.h"

namespace camera_test {

using clip_test::fresh;

#define CAM_OPS(X)                                                                                                     \
    X(C_CTOR, "CcCamera::CcCamera", "??0CcCamera@@QAE@XZ")                                                             \
    X(C_COPY, "CcCamera::CcCamera(const&)", "??0CcCamera@@QAE@ABV0@@Z")                                                \
    X(C_DTOR, "CcCamera::~CcCamera", "??1CcCamera@@UAE@XZ")                                                            \
    X(C_ASSIGN, "CcCamera::operator=", "??4CcCamera@@QAEAAV0@ABV0@@Z")                                                 \
    X(C_RESET, "CcCamera::Reset", "?Reset@CcCamera@@QAEXXZ")                                                           \
    X(C_SETROOM, "CcCamera::SetRoom", "?SetRoom@CcCamera@@QAEXPAVCcRoom@@@Z")                                          \
    X(C_SETWORLD, "CcCamera::SetWorld", "?SetWorld@CcCamera@@QAEXPAVCcWorld@@@Z")                                      \
    X(C_POINTAT, "CcCamera::PointAt", "?PointAt@CcCamera@@QAEXAAVCcCoord3d@@M@Z")                                      \
    X(C_CLIPDIST, "CcCamera::SetClippingDist", "?SetClippingDist@CcCamera@@QAEXMM@Z")                                  \
    X(C_FOV, "CcCamera::SetFov", "?SetFov@CcCamera@@QAEXM@Z")                                                          \
    X(C_CENTRE, "CcCamera::SetCentre", "?SetCentre@CcCamera@@QAEHMM@Z")                                                \
    X(C_WINDOW, "CcCamera::SetWindow", "?SetWindow@CcCamera@@QAEHMMMM@Z")                                              \
    X(C_AMBIENT, "CcCamera::SetAmbient", "?SetAmbient@CcCamera@@QAEXAAVCcColorFlt@@@Z")                                \
    X(C_DATA, "CcCamera::GetCameraData", "?GetCameraData@CcCamera@@QAEPAVCcCameraData@@XZ")                            \
    X(C_SCALE, "CcCamera::ScalePoint", "?ScalePoint@CcCamera@@QAEHAAVCcCoord3d@@PAM@Z")                                \
    X(C_CLIPLINE, "CcCamera::ClipLineToRect", "?ClipLineToRect@CcCamera@@IAEHAAVCcCoord3d@@0@Z")                       \
    X(C_LINE, "CcCamera::RenderLine", "?RenderLine@CcCamera@@QAEXAAVCcCoord3d@@0HH_N1@Z")                              \
    X(C_POINTMB, "CcCamera::RenderPointMB", "?RenderPointMB@CcCamera@@QAEXAAVCcCoord3d@@H@Z")                          \
    X(C_TEMP, "CcCamera::CreateTempSprite",                                                                            \
      "?CreateTempSprite@CcCamera@@IAEXAAVCcRenderList@@PAVCcRoom@@PAVCcSpriteTemplate@@AAVCcCoord3d@@V5@AAVCcColorFltA@@V6@MM@Z") \
    X(C_TEMPS, "CcCamera::CreateTempSprite(spline)",                                                                   \
      "?CreateTempSprite@CcCamera@@IAE_NAAVCcRenderList@@PAVCcRoom@@PAVCcSpriteTemplate@@AAVCcSplineData@@AAVCcCoord3d@@MMAAVCcColorFltA@@V7@MMH@Z") \
    X(C_TRACE, "CcCamera::SetPosAndTracePortals", "?SetPosAndTracePortals@CcCamera@@QAE_NAAVCcCoord3d@@M@Z")           \
    X(C_ROOM, "CcCamera::RenderRoom", "?RenderRoom@CcCamera@@IAEXPAVCcRoom@@PAVCcScreenClip@@HH@Z")                    \
    X(C_RENDER, "CcCamera::Render", "?Render@CcCamera@@QAEX_N@Z")
enum CamOpId {
#define CAM_ID(id, label, name) id,
    CAM_OPS(CAM_ID)
#undef CAM_ID
        CAM_COUNT
};
static const struct {
    const char* label;
    const char* name;
} kCamOps[CAM_COUNT] = {
#define CAM_DEF(id, label, name) {label, name},
    CAM_OPS(CAM_DEF)
#undef CAM_DEF
};
static const void* g_fn[2][CAM_COUNT];
static const int kVft = 9;
static const char* const kCamVft[kVft] = {"??_7CcCamera@@6B@",      "??_7CcSrtNode@@6B@",    "??_7CcClippingRect@@6B@",
                                          "??_7CcDistClip@@6B@",    "??_7CcTempSprite@@6B@", "??_7CcSprite@@6B@",
                                          "??_7CcSortObject@@6B@",  "??_7CcRectBuilder@@6B@", "??_7CcPolyCounter@@6B@"};
static u32 g_vft[2][kVft];
static const void* g_lens_dtor[2];
static const void* g_lens_delete[2];
static const void* g_spline_getpos;
static u32 g_cov[6];  // device triangles; lines; sprites made; portals crossed (trace); begins; scene runs with lens effects

static u32 orig(int op, void* self, const u32* a, int n) {
    srt_test::paint_stack();
    return call_thiscall(g_fn[0][op], self, a, n, nullptr);
}
static float fs(double a, double b, u32 odds) { return clip_test::maybe_special(uniform(a, b), odds); }

// ---- the device ----------------------------------------------------------------------

static const int kMaxLog = 1 << 14;
static u32 g_log[kMaxLog];
static int g_nlog;
static u32 g_hash;
static void log_word(u32 w) {
    if (g_nlog < kMaxLog) g_log[g_nlog] = w;
    ++g_nlog;
    g_hash = (g_hash ^ w) * 16777619u;
}
// The thread's stack (the TIB's limit and base).
static bool on_stack(const void* p) {
    u32 base, limit;
    __asm__("movl %%fs:4, %0\n\tmovl %%fs:8, %1" : "=r"(base), "=r"(limit));
    return (u32)p >= limit && (u32)p < base;
}
static void log_vertex(const GtVertex& g) {
    log_word((u32)g.gouraud | (u32)g.alpha << 8 | (u32)g.has_uv << 16 | (u32)g.rhw_valid << 24);
    log_word(g.projected);
    log_word(bits_of(g.sx)), log_word(bits_of(g.sy)), log_word(bits_of(g.rhw));
    log_word(bits_of(g.r)), log_word(bits_of(g.g)), log_word(bits_of(g.b)), log_word(bits_of(g.a));
    if (g.has_uv) log_word(bits_of(g.uw)), log_word(bits_of(g.vw));
}
struct Device {
    void process(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c, int stage);
    void other();
    void z_range(float n, float f);
    void begin(void* m, int z, int prim);
    void end();
    void line(GtVertex* a, GtVertex* b);
};
void Device::process(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c, int stage) {
    ++g_cov[0];
    log_word(0x90000000u | (u32)stage);
    log_vertex(a.gt), log_vertex(b.gt), log_vertex(c.gt);
}
void Device::other() { log_word(0xdead0000u); }
void Device::z_range(float n, float f) { log_word(0x2a000000u), log_word(bits_of(n)), log_word(bits_of(f)); }
void Device::begin(void* m, int z, int prim) {
    ++g_cov[4];
    log_word(0xb0000000u);
    if (on_stack(m)) {  // RenderLine's own material: its flag and three dwords
        const unsigned char* b = (const unsigned char*)m;
        log_word(0x5ac0000u | b[0]), log_word(((u32*)m)[1]), log_word(((u32*)m)[2]), log_word(((u32*)m)[3]);
    } else {
        log_word((u32)m);
    }
    log_word((u32)z), log_word((u32)prim);
}
void Device::end() { log_word(0xe0000000u); }
void Device::line(GtVertex* a, GtVertex* b) {
    ++g_cov[1];
    log_word(0x11000000u);
    log_vertex(*a), log_vertex(*b);
}
static u32 g_dev_vft[20];
static u32* new_device() {
    u32* d = fresh(4);
    d[0] = (u32)g_dev_vft;
    return d;
}

// ---- cameras -----------------------------------------------------------------------

// A rotation from three angles, times s (nine floats).
static void rotation(float* m, double a, double b, double c, double s) {
    const double ca = __builtin_cos(a), sa = __builtin_sin(a), cb = __builtin_cos(b), sb = __builtin_sin(b);
    const double cc = __builtin_cos(c), sc = __builtin_sin(c);
    const double r[9] = {cb * cc, cb * sc, -sb, sa * sb * cc - ca * sc, sa * sb * sc + ca * cc, sa * cb,
                         ca * sb * cc + sa * sc, ca * sb * sc - sa * cc, ca * cb};
    for (int i = 0; i < 9; ++i) m[i] = (float)(r[i] * s);
}
// An SRT block (14 floats): rotation, scale, 1 / scale^2-ish, position.
static void srt(float* s, float range) {
    const double sc = rnd() % 3 ? 1.0 : uniform(0.5, 2);
    rotation(s, uniform(-3.2, 3.2), uniform(-1.6, 1.6), uniform(-3.2, 3.2), sc);
    s[9] = (float)sc;
    s[10] = rnd() % 3 ? (float)(1.0 / sc) : fs(0.3, 3, 30);
    for (int k = 0; k < 3; ++k) s[11 + k] = fs(-range, range, 60);
}
// A camera by the original's constructor, its fields random.
static u32* new_camera() {
    u32* c = fresh(0x9e4);
    orig(C_CTOR, c, nullptr, 0);
    float* f = (float*)c;
    unsigned char* b = (unsigned char*)c;
    srt(f + 0x58 / 4, 100);
    srt(f + 0x9a8 / 4, 100);
    srt(f + 0x970 / 4, 100);
    for (int k = 0; k < 3; ++k) f[0x94 / 4 + k] = fs(-50, 50, 40);
    if (rnd() % 5 == 0) c[0x90 / 4] = rnd() % 3;
    for (int k = 0; k < 3; ++k) f[0xd0 / 4 + k] = fs(-3, 3, 40);
    f[0x928 / 4] = rnd() & 1 ? 1.0f : fs(0.05, 5, 30);
    f[0x92c / 4] = fs(20, 2000, 30);
    f[0x908 / 4] = fs(150, 900, 50);
    f[0x934 / 4] = fs(100, 500, 50), f[0x938 / 4] = fs(80, 400, 50);
    if (rnd() % 4) {
        f[0x93c / 4] = uniform(0, 100), f[0x940 / 4] = uniform(0, 80);
        f[0x944 / 4] = uniform(300, 640), f[0x948 / 4] = uniform(240, 480);
    } else {
        for (int k = 0; k < 4; ++k) f[0x93c / 4 + k] = fs(-50, 700, 30);
    }
    b[0x96e] = rnd() % 4 != 0;
    c[0xf8 / 4] = (u32)new_device();
    return c;
}
static u32* coord(float lo, float hi, u32 odds) {
    u32* p = fresh(12);
    for (int k = 0; k < 3; ++k) ((float*)p)[k] = fs(lo, hi, odds);
    return p;
}

// ---- the scene ---------------------------------------------------------------------

static bool g_scene;
static void scene_lists(CcRoom* r, void (*fn)(unsigned char*)) {
    static const unsigned kLists[] = {8, 0xc, 0x10, 0x18, 0x30};
    for (unsigned off : kLists) {
        const unsigned next = off == 0x30 ? 0x108 : 0x104;
        for (unsigned char* n = *(unsigned char**)((unsigned char*)r + off); n; n = *(unsigned char**)(n + next)) fn(n);
    }
}
static void clear_node(unsigned char* n) { *(u32*)(n + 0x14) = 0; }
static void reset_scene() {
    for (int i = 0; i < g_nrooms; ++i) scene_lists(g_rooms[i].room, clear_node);
    CcRoom* const w = g_rooms[0].room;
    for (unsigned char* m = *(unsigned char**)((unsigned char*)w + 0x60); m; m = *(unsigned char**)(m + 0x14)) {
        *(u32*)(m + 0x20) = 0;
        if (unsigned char* const tex = *(unsigned char**)(m + 8)) *(u32*)(tex + 0x80) = 0;
    }
}
static u32 g_digest;
static void digest_node(unsigned char* n) {
    for (unsigned o = 0x14; o < 0x58; o += 4) g_digest = (g_digest ^ *(u32*)(n + o)) * 16777619u;
}
static u32 scene_digest() {
    g_digest = 2166136261u;
    for (int i = 0; i < g_nrooms; ++i) {
        scene_lists(g_rooms[i].room, digest_node);
        for (unsigned char* l = *(unsigned char**)((unsigned char*)g_rooms[i].room + 0x30); l; l = *(unsigned char**)(l + 0x108))
            for (unsigned o = 0x100; o < 0x178; o += 4) g_digest = (g_digest ^ *(u32*)(l + o)) * 16777619u;
    }
    CcRoom* const w = g_rooms[0].room;
    for (unsigned char* m = *(unsigned char**)((unsigned char*)w + 0x60); m; m = *(unsigned char**)(m + 0x14))
        g_digest = (g_digest ^ *(u32*)(m + 0x20)) * 16777619u;
    return g_digest;
}
// A point in room i's box (shrunk a little).
static void in_room(int i, float* p) {
    const SceneRoom& r = g_rooms[i];
    for (int k = 0; k < 3; ++k) {
        const double lo = r.lo[k], hi = r.hi[k], m = (hi - lo) * 0.05;
        p[k] = (float)uniform(lo + m, hi - m);
    }
}
static int scene_room() { return g_room_with_nodes[rnd() % (u32)g_nrwn]; }
// A camera for the scene: in room i, looking anywhere, a 640 x 480 window.
static u32* scene_camera(int i) {
    u32* c = new_camera();
    float* f = (float*)c;
    unsigned char* b = (unsigned char*)c;
    c[0x90 / 4] = 1;
    in_room(i, f + 0x94 / 4);
    f[0xd0 / 4] = (float)uniform(-0.6, 0.6), f[0xd4 / 4] = (float)uniform(-3.2, 3.2), f[0xd8 / 4] = rnd() % 3 ? 0.0f : (float)uniform(-0.5, 0.5);
    c[0x1c / 4] = 0, c[0x14 / 4] = 0;
    c[0xf4 / 4] = (u32)g_rooms[i].room;
    f[0x928 / 4] = (float)uniform(0.5, 5), f[0x92c / 4] = (float)uniform(150, 3000), f[0x930 / 4] = (float)uniform(40, 120);
    if (rnd() % 10 == 0) f[0x930 / 4] = fs(-10, 300, 3);
    f[0x93c / 4] = 0, f[0x940 / 4] = 0, f[0x944 / 4] = 640, f[0x948 / 4] = 480;
    f[0x934 / 4] = 320, f[0x938 / 4] = 240;
    b[0x96c] = b[0x96d] = 1;
    c[0x94c / 4] = rnd() % 1000;
    b[0x9e0] = rnd() % 4 != 0;
    return c;
}
// The town has no lens flare: for these tests one in the world (the
// original's constructor, its star and flare materials), and half of the
// lights with it and with star and flare intensities; restored afterwards.
struct SavedLight {
    unsigned char* light;
    u32 w[5];
    unsigned char enabled;
};
static SavedLight g_saved[1024];
static int g_nsaved;
static u32 g_saved_flares;
// No disc has a mirror (docs/engine/engine-scene.md): a third of the portals with
// a target room become one (type 1) for these tests.
static unsigned char* g_mirror[512];
static u32 g_mirror_type[512];
static int g_nmirror;
static void add_flare(void* orig_dll) {
    const void* ctor = GetProcAddress(orig_dll, "??0CcLensFlare@@QAE@PAVCcWorld@@@Z");
    if (!ctor) return;
    unsigned char* const w = (unsigned char*)g_rooms[0].room;
    g_saved_flares = *(u32*)(w + 0x64);
    void* const lf = cc_new(0x18);
    const u32 a = (u32)w;
    call_thiscall(ctor, lf, &a, 1, nullptr);
    g_nsaved = 0;
    int n = 0;
    for (int i = 0; i < g_nrooms; ++i)
        for (unsigned char* l = *(unsigned char**)((unsigned char*)g_rooms[i].room + 0x30); l && g_nsaved < 1024;
             l = *(unsigned char**)(l + 0x108)) {
            if (n++ & 1) continue;
            SavedLight& sl = g_saved[g_nsaved++];
            sl.light = l;
            memcpy(sl.w, l + 0x150, 20);
            sl.enabled = l[0x14d];
            float* f = (float*)(l + 0x154);
            *(void**)(l + 0x150) = lf;
            f[0] = (float)uniform(0.5, 4), f[1] = (float)uniform(0.2, 1), f[2] = (float)uniform(0.5, 3), f[3] = (float)uniform(0.2, 1);
            l[0x14d] = 1;
        }
    g_nmirror = 0;
    n = 0;
    for (int i = 0; i < g_nrooms; ++i)
        for (unsigned char* o = *(unsigned char**)((unsigned char*)g_rooms[i].room + 0x10); o && g_nmirror < 512;
             o = *(unsigned char**)(o + 0x104)) {
            if (!*(void**)(o + 0x12c) || n++ % 3) continue;
            g_mirror[g_nmirror] = o;
            g_mirror_type[g_nmirror++] = *(u32*)(o + 0x130);
            *(u32*)(o + 0x130) = 1;
        }
}
static void remove_flare() {
    for (int i = 0; i < g_nsaved; ++i) {
        memcpy(g_saved[i].light + 0x150, g_saved[i].w, 20);
        g_saved[i].light[0x14d] = g_saved[i].enabled;
    }
    g_nsaved = 0;
    *(u32*)((unsigned char*)g_rooms[0].room + 0x64) = g_saved_flares;
    for (int i = 0; i < g_nmirror; ++i) *(u32*)(g_mirror[i] + 0x130) = g_mirror_type[i];
    g_nmirror = 0;
}
// RenderRoom's lens effects back to DLL v's pool.
static void free_lens(int v) {
    CcRoom* const w = g_rooms[0].room;
    for (unsigned char* lf = *(unsigned char**)((unsigned char*)w + 0x64); lf; lf = *(unsigned char**)lf) {
        void* const e = *(void**)(lf + 0x14);
        if (e) {
            ++g_cov[5];
            call_thiscall(g_lens_dtor[v], e, nullptr, 0, nullptr);
            ((void(__cdecl*)(void*))g_lens_delete[v])(e);
        }
        *(void**)(lf + 0x14) = nullptr;
    }
}

// ---- a run ---------------------------------------------------------------------------

static u32 token(u32 x) {
    for (int d = 0; d < 2; ++d)
        for (int c = 0; c < kVft; ++c)
            if (x == g_vft[d][c]) return 0x7ff7b000u + (u32)c;
    if (on_stack((const void*)x)) return 0x7ff7a5acu;  // the render list, a clip's next: each DLL's own frames
    return x;
}

static int cam_run(int v, int op, u32* out, unsigned short cw) {
    arena_reset();
    g_arena_on = true;
    g_nlog = 0;
    g_hash = 2166136261u;
    set_cw(0x027f);
    void* self = nullptr;
    u32 a[16] = {};
    int na = 0;
    bool ret_val = false;
    u32 ret_mask = 0xffffffffu;
    bool scene = false;
    switch (op) {
    case C_CTOR: self = fresh(0x9e4), ret_val = true; break;
    case C_COPY: self = fresh(0x9e4), a[0] = (u32)new_camera(), na = 1, ret_val = true; break;
    case C_ASSIGN: self = new_camera(), a[0] = (u32)new_camera(), na = 1, ret_val = true; break;
    case C_DTOR: case C_RESET: self = new_camera(); break;
    case C_SETROOM: case C_SETWORLD: {
        u32* r = fresh(0x80);
        r[0x2c / 4] = rnd() % 4 ? (u32)fresh(0x80) : 0;
        self = new_camera(), a[0] = rnd() % 6 ? (u32)r : 0, na = 1;
        break;
    }
    case C_POINTAT: self = new_camera(), a[0] = (u32)coord(-80, 80, 40), a[1] = bits_of(fs(-3, 3, 30)), na = 2; break;
    case C_CLIPDIST: self = new_camera(), a[0] = bits_of(fs(0, 5, 20)), a[1] = bits_of(fs(10, 1000, 20)), na = 2; break;
    case C_FOV: self = new_camera(), a[0] = bits_of(fs(1, 179, 20)), na = 1; break;
    case C_CENTRE: self = new_camera(), a[0] = rnd(), a[1] = rnd(), na = 2, ret_val = true; break;
    case C_WINDOW: {
        self = new_camera();
        for (int k = 0; k < 4; ++k) a[k] = bits_of(fs(0, 640, 20));
        if (rnd() & 1) a[2] = bits_of(__builtin_bit_cast(float, a[0]) + 10), a[3] = bits_of(__builtin_bit_cast(float, a[1]) + 10);
        na = 4, ret_val = true;
        break;
    }
    case C_AMBIENT: self = new_camera(), a[0] = (u32)coord(0, 1, 20), na = 1; break;
    case C_DATA: self = rnd() % 8 ? new_camera() : nullptr, ret_val = true; break;
    case C_SCALE: {
        u32* c = new_camera();
        float* p = (float*)fresh(12);
        const float* w = (float*)c + 0x58 / 4;
        for (int k = 0; k < 3; ++k) p[k] = w[11 + k] + fs(-300, 300, 40);
        self = c, a[0] = (u32)p, a[1] = rnd() % 4 ? (u32)fresh(4) : 0, na = 2, ret_val = true;
        break;
    }
    case C_CLIPLINE: self = new_camera(), a[0] = (u32)coord(-200, 900, 30), a[1] = (u32)coord(-200, 900, 30), na = 2, ret_val = true; break;
    case C_LINE: {
        u32* c = new_camera();
        const bool transform = rnd() & 1, project = rnd() % 4 != 0;
        float* p[2];
        for (int e = 0; e < 2; ++e) {
            p[e] = (float*)fresh(12);
            if (transform) {
                const float* s = (float*)c + 0x9a8 / 4;
                for (int k = 0; k < 3; ++k) p[e][k] = s[11 + k] + fs(-300, 300, 40);
            } else if (project) {
                p[e][0] = fs(-200, 200, 40), p[e][1] = fs(-200, 200, 40), p[e][2] = fs(-5, 2500, 40);
            } else {
                p[e][0] = fs(-200, 900, 40), p[e][1] = fs(-200, 700, 40), p[e][2] = fs(0, 2, 40);
            }
        }
        self = c, a[0] = (u32)p[0], a[1] = (u32)p[1], a[2] = rnd(), a[3] = rnd(), a[4] = project, a[5] = transform, na = 6;
        break;
    }
    case C_POINTMB: {
        u32* c = new_camera();
        float* p = (float*)fresh(12);
        const float* s = (float*)c + 0x9a8 / 4;
        for (int k = 0; k < 3; ++k) p[k] = s[11 + k] + fs(-300, 300, 40);
        self = c, a[0] = (u32)p, a[1] = rnd(), na = 2;
        break;
    }
    case C_TEMP: case C_TEMPS: {
        u32* c = new_camera();
        float* w = (float*)c + 0x58 / 4;
        for (int k = 0; k < 3; ++k) w[11 + k] = (float)uniform(-100, 100);  // a huge one never ends the halving
        u32* list = fresh(0x28);
        list[9] = 0;
        if (rnd() % 3 == 0) {
            u32* const old = fresh(0x84);
            old[0x80 / 4] = 0;
            list[9] = (u32)old;
        }
        u32* room = fresh(0x60);
        room[0x14 / 4] = 0;
        u32* tmpl = fresh(0x10);
        float* col = (float*)fresh(16);
        for (int k = 0; k < 4; ++k) col[k] = fs(0, 1, 40);
        u32 dc[4];
        for (u32& x : dc) x = bits_of(fs(-0.5, 0.5, 40));
        double dir[3] = {uniform(-1, 1), uniform(-1, 1), uniform(-1, 1)};
        const double dist = uniform(5, 80);
        float* p = (float*)fresh(12);
        for (int k = 0; k < 3; ++k) p[k] = (float)(w[11 + k] + dir[k] * dist);
        if (op == C_TEMP) {
            double d[3], len = 0;
            for (double& x : d) x = uniform(-6, 6), len += x * x;
            len = __builtin_sqrt(len) + 0.1;
            const float size = (float)(len * uniform(1.0 / 40, 1.5));  // (a size crossing 0 never ends the halving)
            a[0] = (u32)list, a[1] = (u32)room, a[2] = (u32)tmpl, a[3] = (u32)p;
            for (int k = 0; k < 3; ++k) a[4 + k] = bits_of((float)d[k]);
            a[7] = (u32)col;
            for (int k = 0; k < 4; ++k) a[8 + k] = dc[k];
            a[12] = bits_of(size), a[13] = bits_of((float)(len * uniform(0, 0.5)));
            na = 14;
        } else {
            float* s = (float*)fresh(0x30);
            for (int k = 0; k < 3; ++k) s[k] = p[k];
            double len = 0;
            for (int k = 3; k < 12; ++k) s[k] = (float)uniform(-6, 6), len += (double)s[k] * s[k];
            len = __builtin_sqrt(len) + 0.1;
            const float t0 = rnd() & 1 ? 0.0f : (float)uniform(0, 0.8), dt = (float)uniform(0.05, 1);
            float* q = (float*)fresh(12);
            const u32 ga = bits_of(t0);
            float tmp[3];
            {
                const u32 args[2] = {(u32)tmp, ga};
                call_thiscall(g_spline_getpos, s, args, 2, nullptr);
            }
            for (int k = 0; k < 3; ++k) q[k] = tmp[k];
            const float size = (float)(len * dt * uniform(1.0 / 40, 1.5));
            a[0] = (u32)list, a[1] = (u32)room, a[2] = (u32)tmpl, a[3] = (u32)s, a[4] = (u32)q;
            a[5] = ga, a[6] = bits_of(dt), a[7] = (u32)col;
            for (int k = 0; k < 4; ++k) a[8 + k] = dc[k];
            a[12] = bits_of(size), a[13] = bits_of((float)(len * dt * uniform(0, 0.5))), a[14] = rnd();
            na = 15, ret_val = true, ret_mask = 0xff;
        }
        self = c;
        break;
    }
    case C_TRACE: {
        const int i = scene_room();
        u32* c = new_camera();
        float* f = (float*)c;
        c[0x90 / 4] = 0;
        in_room(i, f + 0x94 / 4);
        c[0x1c / 4] = 0, c[0x14 / 4] = 0;
        c[0xf4 / 4] = rnd() % 10 ? (u32)g_rooms[i].room : 0;
        float* p = (float*)fresh(12);
        in_room(rnd() % 3 ? i : scene_room(), p);
        self = c, a[0] = (u32)p, a[1] = rnd(), na = 2, ret_val = true, ret_mask = 0xff;
        scene = true;
        break;
    }
    case C_ROOM: case C_RENDER: {
        const int i = scene_room();
        u32* c = scene_camera(i);
        self = c;
        if (op == C_RENDER) {
            a[0] = rnd() & 1, na = 1;
        } else {
            // A frame by the original's Render first (the same for both
            // runs: projection, window clip, the camera's own relation),
            // then the scene cleared again and the record emptied.
            const u32 with = rnd() & 1;
            set_cw(cw);  // the scene's caches at the precision of the call
            reset_scene();  // (the last run's stamps would hide batches from this frame)
            orig(C_RENDER, c, &with, 1);
            set_cw(0x027f);
            unsigned char* b = (unsigned char*)c;
            b[0x91f] = rnd() & 1, b[0x91c] = rnd() % 5 == 0, b[0x91d] = 0, b[0x91e] = 0;
            g_nlog = 0;
            g_hash = 2166136261u;
            a[0] = (u32)g_rooms[i].room, a[1] = c[0x950 / 4], a[2] = rnd() % 3 != 0, a[3] = rnd() % 8 ? 0 : 1 + rnd() % 5, na = 4;
        }
        scene = true;
        break;
    }
    default: break;
    }
    if (scene) reset_scene();
    set_cw(cw);
    srt_test::paint_stack();
    u32 ret = call_thiscall(g_fn[v][op], self, a, na, nullptr);
    const bool leak = fpu_tags() != 0xffff;
    if (leak) fpu_reset(cw);
    ret = ret_val ? ret & ret_mask : 0;
    if (op == C_ROOM) free_lens(v);
    g_arena_on = false;
    int k = 0;
    const u32* w = (const u32*)g_arena;
    for (u32 i = 0; i < g_arena_used / 4; ++i) out[k++] = token(w[i]);
    out[k++] = (u32)g_ndel;
    for (int i = 0; i < g_ndel; ++i) out[k++] = g_dels[i];
    out[k++] = token(ret);
    out[k++] = leak;
    out[k++] = (u32)g_nlog;
    out[k++] = g_hash;
    for (int i = 0; i < g_nlog && i < 2048; ++i) out[k++] = g_log[i];
    if (scene) out[k++] = scene_digest();
    if (op == C_TRACE && v == 0 && ret) ++g_cov[3];
    if ((op == C_TEMP || op == C_TEMPS) && v == 0) {
        int n = 0;
        for (u32* s = (u32*)((u32*)a[0])[9]; s && n < 100000; s = (u32*)s[0x80 / 4]) ++n;
        g_cov[2] += (u32)n;
    }
    return k;
}

static int run_camera(void* orig_dll, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < CAM_COUNT; ++op) {
        g_fn[0][op] = GetProcAddress(orig_dll, kCamOps[op].name);
        g_fn[1][op] = GetProcAddress(ours, kCamOps[op].name);
        if (!g_fn[0][op] || !g_fn[1][op]) {
            printf("%-42s missing export\n", kCamOps[op].label);
            return 1;
        }
        if (g_fn[0][op] != g_fn[1][op] && (!filter || filter_hit(kCamOps[op].label, filter))) any = true;
    }
    if (!any) return 0;
    for (int d = 0; d < 2; ++d) {
        void* const dll = d ? ours : orig_dll;
        for (int c = 0; c < kVft; ++c) g_vft[d][c] = (u32)GetProcAddress(dll, kCamVft[c]);
        g_lens_dtor[d] = GetProcAddress(dll, "??1CcLensEffect@@QAE@XZ");
        g_lens_delete[d] = GetProcAddress(dll, "??3CcLensEffect@@SAXPAX@Z");
    }
    g_spline_getpos = GetProcAddress(orig_dll, "?GetPos@CcSplineData@@QAE?AVCcCoord3d@@M@Z");
    {
        void (Device::*p)(CcPolyVertex&, CcPolyVertex&, CcPolyVertex&, int) = &Device::process;
        void (Device::*o)() = &Device::other;
        void (Device::*z)(float, float) = &Device::z_range;
        void (Device::*b)(void*, int, int) = &Device::begin;
        void (Device::*e)() = &Device::end;
        void (Device::*l)(GtVertex*, GtVertex*) = &Device::line;
        for (u32& s : g_dev_vft) memcpy(&s, &o, 4);
        memcpy(&g_dev_vft[0], &p, 4);
        memcpy(&g_dev_vft[15], &z, 4);
        memcpy(&g_dev_vft[16], &b, 4);
        memcpy(&g_dev_vft[17], &e, 4);
        memcpy(&g_dev_vft[19], &l, 4);
    }
    g_scene = load_scene(orig_dll);
    if (!hook_heap(orig_dll, ours)) {
        printf("%-42s imports not found: skipped\n", "CcCamera");
        return 1;
    }
    if (g_scene) add_flare(orig_dll);
    int failures = 0;
    for (int op = 0; op < CAM_COUNT; ++op) {
        if (filter && !filter_hit(kCamOps[op].label, filter)) continue;
        if (g_fn[0][op] == g_fn[1][op]) continue;
        const bool scene = op == C_TRACE || op == C_ROOM || op == C_RENDER;
        if (scene && !g_scene) {
            printf("%-42s no scene: skipped\n", kCamOps[op].label);
            continue;
        }
        printf("%-42s ", kCamOps[op].label);
        fflush(nullptr);
        Stat sd = {};
        int shown = 0;
        for (u32& c : g_cov) c = 0;
        const bool big = op == C_SCALE || op == C_CLIPLINE || op == C_LINE || op == C_POINTMB || op == C_TEMP ||
                         op == C_TEMPS || op == C_TRACE || op == C_POINTAT;
        const int n = op == C_ROOM || op == C_RENDER ? iterations / 40 : big ? iterations : iterations / 10;
        for (int it = 0; it < n; ++it) {
            static u32 wa[1 << 17], wb[1 << 17];
            const u64 seed = 0xca3eu ^ cw ^ ((u64)op << 36) ^ ((u64)it << 12);
            g_rng = seed;
            int na = 0;
            if (!guard_orig([&] { na = cam_run(0, op, wa, cw); })) continue;
            u32 keep[6];
            memcpy(keep, g_cov, sizeof keep);
            g_rng = seed;
            int nb = 0;
            guard_ours([&] { nb = cam_run(1, op, wb, cw); });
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
        printf("%8u %12s %22s %22s", sd.n, ok ? "exact" : "DIFF", scene ? "(arena, scene)" : "(arena)", "");
        if (op == C_LINE || op == C_POINTMB) printf("  (%u lines drawn)", g_cov[1]);
        if (op == C_TEMP || op == C_TEMPS) printf("  (%u sprites made)", g_cov[2]);
        if (op == C_TRACE) printf("  (%u portals crossed)", g_cov[3]);
        if (op == C_ROOM) printf("  (%u triangles, %u batches; %u lens lists freed)", g_cov[0], g_cov[4], g_cov[5]);
        if (op == C_RENDER) printf("  (%u triangles, %u batches)", g_cov[0], g_cov[4]);
        printf("\n");
        fflush(nullptr);
    }
    if (g_scene) remove_flare();
    return failures;
}

}  // namespace camera_test
using camera_test::run_camera;
