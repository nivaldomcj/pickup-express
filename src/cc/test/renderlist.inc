// Included by ccdiff.cpp after objpoly.inc. The render list (docs/port/cc-replacement.md,
// "Step 4.5.4.2"): CcRenderList, CcLinkSort, CcAffectingLight, CcAffectingProjector
// with their pools, and the render functions of CcObject and CcRoom.
//
// Each case builds what the function reads in the arena: a camera, objects,
// lights and custom objects as scene nodes without a parent and with a world
// transform (random rotations and scales; GetWorldRelation keeps them), so
// their camera relations go through each DLL's own GetNodeRelation; meshes
// with vertices and polygons, materials and textures (some already stamped
// this frame), projectors, rooms; affecting lists out of the DLL's pools.
// The clip, the custom objects, the sort objects and the polygon lists the
// render list frees are the test's (each records its calls and answers by a
// hash of its arguments). Both DLLs' pools are emptied first and zeroed at
// the end (the original destroys the slots at exit). Compared: the used arena
// (pool addresses as offsets), the first pool slots, the counters and next
// slots, the deletes, the result and the records.

#include "../renderlist.h"

namespace renderlist_test {

using clip_test::fresh;

#define RL_OPS(X)                                                                                                       \
    X(AL_NEW, "CcAffectingLight::operator new", "??2CcAffectingLight@@KAPAXI@Z")                                        \
    X(AL_DELETE, "CcAffectingLight::operator delete", "??3CcAffectingLight@@KAXPAX@Z")                                  \
    X(AL_CTOR0, "CcAffectingLight::CcAffectingLight", "??0CcAffectingLight@@QAE@XZ")                                    \
    X(AL_CTOR2, "CcAffectingLight::CcAffectingLight(CcLight*,next)", "??0CcAffectingLight@@IAE@PAVCcLight@@PAV0@@Z")    \
    X(AL_DTOR, "CcAffectingLight::~CcAffectingLight", "??1CcAffectingLight@@IAE@XZ")                                    \
    X(AL_ASSIGN, "CcAffectingLight::operator=", "??4CcAffectingLight@@QAEAAV0@ABV0@@Z")                                 \
    X(AP_NEW, "CcAffectingProjector::operator new", "??2CcAffectingProjector@@KAPAXI@Z")                                \
    X(AP_DELETE, "CcAffectingProjector::operator delete", "??3CcAffectingProjector@@KAXPAX@Z")                          \
    X(AP_CTOR0, "CcAffectingProjector::CcAffectingProjector", "??0CcAffectingProjector@@QAE@XZ")                        \
    X(AP_CTOR2, "CcAffectingProjector::CcAffectingProjector(p,next)",                                                   \
      "??0CcAffectingProjector@@IAE@PAVCcProjector@@PAV0@@Z")                                                           \
    X(AP_DTOR, "CcAffectingProjector::~CcAffectingProjector", "??1CcAffectingProjector@@IAE@XZ")                        \
    X(AP_ASSIGN, "CcAffectingProjector::operator=", "??4CcAffectingProjector@@QAEAAV0@ABV0@@Z")                         \
    X(RL_CTOR, "CcRenderList::CcRenderList", "??0CcRenderList@@QAE@XZ")                                                 \
    X(RL_DTOR, "CcRenderList::~CcRenderList", "??1CcRenderList@@QAE@XZ")                                                \
    X(RL_ASSIGN, "CcRenderList::operator=", "??4CcRenderList@@QAEAAV0@ABV0@@Z")                                         \
    X(LS_ASSIGN, "CcLinkSort::operator=", "??4CcLinkSort@@QAEAAV0@ABV0@@Z")                                             \
    X(LS_SORT, "CcLinkSort::Sort", "?Sort@CcLinkSort@@QAEXPAVCcSortObject@@@Z")                                         \
    X(LS_POSTSORT, "CcLinkSort::PostSort", "?PostSort@CcLinkSort@@QAEXPAX@Z")                                           \
    X(OB_POLYS, "CcObject::AddVisiblePolygonsToRenderList",                                                             \
      "?AddVisiblePolygonsToRenderList@CcObject@@IAEXPAVCcCamera@@AAVCcRenderList@@_N@Z")                               \
    X(OB_LIGHTS, "CcObject::AddAffectingLights", "?AddAffectingLights@CcObject@@IAEXPAVCcLight@@PAVCcCamera@@@Z")       \
    X(OB_PROJ, "CcObject::AddAffectingProjectors",                                                                      \
      "?AddAffectingProjectors@CcObject@@IAEXPAVCcProjector@@PAVCcCamera@@@Z")                                          \
    X(RM_OBJECTS, "CcRoom::AddVisibleObjectsToRenderList",                                                              \
      "?AddVisibleObjectsToRenderList@CcRoom@@IAEXPAVCcCamera@@AAVCcRenderList@@PAVCcObject@@@Z")                       \
    X(RM_CUSTOM, "CcRoom::AddVisibleCusObjectsToRenderList",                                                            \
      "?AddVisibleCusObjectsToRenderList@CcRoom@@IAEXPAVCcCamera@@AAVCcRenderList@@PAVCcCustomObject@@@Z")              \
    X(RM_INIT, "CcRoom::InitializeForRendering", "?InitializeForRendering@CcRoom@@IAEXXZ")
enum RlOpId {
#define RL_ID(id, label, name) id,
    RL_OPS(RL_ID)
#undef RL_ID
        RL_COUNT
};
static const struct {
    const char* label;
    const char* name;
} kRlOps[RL_COUNT] = {
#define RL_DEF(id, label, name) {label, name},
    RL_OPS(RL_DEF)
#undef RL_DEF
};
static const void* g_fn[2][RL_COUNT];

// ---- the pools ---------------------------------------------------------------------

// In the render pools' struct (pool.h): affecting lights at 0x54000,
// projectors at 0x5c000 (0x100 slots), the counters at 0xc7428 and 0xc7434.
static const u32 kLightOff = 0x54000, kProjOff = 0x5c000, kCountOff = 0xc7428, kPoolsBytes = 0xc7404 + 0x3c;
// PUE1's Cc.dll (src/cc/release.h): its .data a page later (tools: the instructions
// that use them, in paired functions).
#ifdef PUX_PUE1
static const u32 kOrigNextRva = 0x5910c;
#else
static const u32 kOrigNextRva = 0x5810c;
#endif
static const int kSlots = 48;
static unsigned char* g_base[2];  // each DLL's render pools
static u32* g_counters[2];        // 6 words
static unsigned char** g_next[2]; // light, projector
static bool g_known;

static void reset_pools(unsigned char pattern) {
    for (int d = 0; d < 2; ++d) {
        memset(g_base[d] + kLightOff, pattern, kSlots * 8);
        memset(g_base[d] + kProjOff, pattern, kSlots * 8);
        memset(g_counters[d], 0, 6 * 4);
        g_next[d][0] = g_base[d] + kLightOff;
        g_next[d][1] = g_base[d] + kProjOff;
    }
}
static bool find_pools(void* orig, void* ours) {
    if (g_known) return true;
    void* const dll[2] = {orig, ours};
    for (int d = 0; d < 2; ++d) {
        auto take = [&](int nw, int del) {
            void* const p = ((void*(__cdecl*)(unsigned))g_fn[d][nw])(8);
            ((void(__cdecl*)(void*))g_fn[d][del])(p);
            return (unsigned char*)p;
        };
        unsigned char* const l = take(AL_NEW, AL_DELETE);
        unsigned char* const p = take(AP_NEW, AP_DELETE);
        if (p != l - kLightOff + kProjOff) {
            printf("%-42s the %s pools are not laid out as the original's\n", "CcAffectingLight", d ? "our" : "original's");
            return false;
        }
        g_base[d] = l - kLightOff;
        g_counters[d] = (u32*)(g_base[d] + kCountOff);
        const unsigned char* b = (const unsigned char*)dll[d];
        const u32 pe = *(const u32*)(b + 0x3c);
        const unsigned nsec = *(const unsigned short*)(b + pe + 6), opt = *(const unsigned short*)(b + pe + 20);
        g_next[d] = nullptr;
        for (unsigned sct = 0; sct < nsec && !g_next[d]; ++sct) {
            const unsigned char* sh = b + pe + 24 + opt + 40 * sct;
            if (!(*(const u32*)(sh + 36) & 0x80000000u)) continue;
            const u32* w = (const u32*)(b + *(const u32*)(sh + 12));
            const u32 n = *(const u32*)(sh + 8) / 4;
            for (u32 i = 0; i + 2 <= n; ++i)
                if (w[i] == (u32)l && w[i + 1] == (u32)p) {
                    g_next[d] = (unsigned char**)(w + i);
                    break;
                }
        }
        if (!g_next[d]) {
            printf("%-42s the %s next slots not found\n", "CcAffectingLight", d ? "our" : "original's");
            return false;
        }
    }
    if ((unsigned char*)g_next[0] != (unsigned char*)orig + kOrigNextRva) {
        printf("%-42s the original's next slots are not at their RVA\n", "CcAffectingLight");
        return false;
    }
    g_known = true;
    return true;
}
static u32 g_sprite_vft[2][2];  // CcSprite, CcTempSprite (orig, ours): ~CcRenderList's temporary sprites
static u32 token(u32 x) {
    for (int d = 0; d < 2; ++d) {
        const u32 off = x - (u32)g_base[d];
        if (off < kPoolsBytes) return 0x7e000000u + off;
    }
    for (int d = 0; d < 2; ++d)
        for (int c = 0; c < 2; ++c)
            if (x == g_sprite_vft[d][c]) return 0x7ff7e000u + (u32)c;
    return x;
}

// ---- the test's objects ------------------------------------------------------------

static const int kMaxLog = 1 << 14;
static u32 g_log[kMaxLog];
static int g_nlog;
static void log_word(u32 w) {
    if (g_nlog < kMaxLog) g_log[g_nlog++] = w;
}
static u32 g_cov[6];  // clip calls; objects listed; sorted (polygons, custom objects); polygons batched; lights; projectors
static u32* g_list;   // the case's render list
static int chain(u32 p, unsigned next_off) {
    int n = 0;
    for (; p && n < 100000; p = *(u32*)(p + next_off)) ++n;
    return n;
}
static u32 hash3(u32 a, u32 b, u32 c) { return (a * 0x9e3779b1u) ^ (b * 0x85ebca77u) ^ (c * 0xc2b2ae3du); }

struct Clip {  // CcScreenClip slot 2
    void s0();
    bool is_object_visible(CcCoord3d& c, float r);
};
void Clip::s0() { log_word(0xdead0001u); }
bool Clip::is_object_visible(CcCoord3d& c, float r) {
    ++g_cov[0];
    log_word(0xc1000000u), log_word(bits_of(c.x)), log_word(bits_of(c.y)), log_word(bits_of(c.z)), log_word(bits_of(r));
    return (hash3(bits_of(c.x), bits_of(c.z), bits_of(r)) >> 9) % 5 != 0;
}
struct Custom {  // CcCustomObject slot 18
    void s0();
    int is_visible(void* cam, void* clip);
};
void Custom::s0() { log_word(0xdead0002u); }
int Custom::is_visible(void* cam, void* clip) {
    const float* t = (const float*)((char*)this + 0x4c);
    log_word(0xc5000000u), log_word((u32)cam), log_word((u32)clip);
    log_word(bits_of(t[0])), log_word(bits_of(t[1])), log_word(bits_of(t[2]));
    const u32 h = hash3(bits_of(t[0]), bits_of(t[1]), bits_of(t[2]));
    return (h >> 7) % 3 ? (int)(h | 0x100) : 0;  // non-zero above the low byte too
}
struct Sorted {  // CcSortObject slot 0
    void post_sort(void* cd);
};
void Sorted::post_sort(void* cd) { log_word(0x50000000u), log_word((u32)this), log_word((u32)cd); }
struct Polys {  // CcProjectorPoly slots 0, 1
    void s0();
    void delete_all();
};
void Polys::s0() { log_word(0xdead0003u); }
void Polys::delete_all() { log_word(0xda000000u), log_word((u32)this); }
static u32 g_clip_vft[3], g_custom_vft[19], g_sorted_vft[1], g_polys_vft[2];

// ---- scenes ------------------------------------------------------------------------

static int g_v;
static float fs(double a, double b, u32 odds) { return clip_test::maybe_special(uniform(a, b), odds); }

// A rotation (rows) times s.
static void rotation(float* m, float s) {
    const double a = unit() * 6.2831853, b = unit() * 6.2831853, c = unit() * 6.2831853;
    const double ca = __builtin_cos(a), sa = __builtin_sin(a), cb = __builtin_cos(b), sb = __builtin_sin(b),
                 cc = __builtin_cos(c), sc = __builtin_sin(c);
    const double r[9] = {cb * cc, cb * sc, -sb, sa * sb * cc - ca * sc, sa * sb * sc + ca * cc, sa * cb,
                         ca * sb * cc + sa * sc, ca * sb * sc - sa * cc, ca * cb};
    for (int k = 0; k < 9; ++k) m[k] = (float)(r[k] * s);
}
static u32 g_cam_hash;
static float g_cam_rot[9], g_cam_pos[3];
// A scene node (CcSrtNode part) at camera-space p: no parent, world hash
// set, the world transform (rotation, scale, translation); its relation to
// the camera cached now and then.
static void make_node(u32* n, const float* p, float scale) {
    n[1] = 0;  // parent
    n[7] = rnd() | 1;  // world hash
    n[5] = (rnd() % 4 == 0) ? g_cam_hash : rnd();  // rel_hash: the camera's (cached) or not
    float* w = (float*)(n + 0x58 / 4);
    rotation(w, scale);
    w[9] = scale, w[10] = 1.0f / (scale * scale);
    for (int k = 0; k < 3; ++k)
        w[11 + k] = g_cam_pos[k] + p[0] * g_cam_rot[k] + p[1] * g_cam_rot[3 + k] + p[2] * g_cam_rot[6 + k];
}
static CcCamera* new_camera() {
    clip_test::gen_camera();
    u32* c = (u32*)clip_test::new_camera();
    unsigned char* b = (unsigned char*)c;
    c[1] = 0;
    g_cam_hash = c[7] = rnd() | 1;
    float* w = (float*)(c + 0x58 / 4);
    if (rnd() & 1) rotation(w, 1.0f);
    else for (int k = 0; k < 9; ++k) w[k] = k % 4 == 0 ? 1.0f : 0.0f;
    w[9] = 1.0f, w[10] = 1.0f;
    for (int k = 0; k < 3; ++k) w[11 + k] = uniform(-100, 100);
    memcpy(g_cam_rot, w, 36), memcpy(g_cam_pos, w + 11, 12);
    ((float*)c)[0x8fc / 4] = rnd() % 4 ? clip_test::g_cc.far * uniform(0.5, 1.5) : fs(0, 50, 50);
    ((float*)c)[0x914 / 4] = fs(1e-4, 1e-2, 50);
    b[0x91c] = rnd() % 4 == 0;
    b[0x91e] = rnd() & 1;
    c[0x94c / 4] = rnd() % 4;
    b[0x9e0] = rnd() % 3 == 0;
    return (CcCamera*)c;
}
static void camera_space(float* p, float zlo, float zhi) {
    p[2] = rnd() % 10 ? uniform(zlo, zhi) : uniform(-50, 0);
    const float zz = p[2] > 1 ? p[2] : 1;
    p[0] = fs(-zz, zz, 200), p[1] = fs(-zz, zz, 200);
}

// A light at camera-space position (fields by offset; CcLight is step 4.5.5).
static u32* new_light() {
    u32* L = fresh(0x180);
    float p[3];
    camera_space(p, 1, 300);
    make_node(L, p, uniform(0.5, 2));
    float* f = (float*)L;
    unsigned char* b = (unsigned char*)L;
    L[0x108 / 4] = 0;
    L[0x130 / 4] = rnd() % 4 == 0 ? 1 + rnd() % 3 : 0;
    f[0x140 / 4] = rnd() % 8 ? fs(0.01, 2, 40) : (rnd() & 1 ? 0.0f : -0.5f);
    f[0x144 / 4] = fs(0, 20, 60);
    f[0x148 / 4] = rnd() % 5 ? fs(1, 200, 60) : 3.40282347e38f;
    b[0x14c] = rnd() % 4 == 0, b[0x14d] = rnd() % 8 != 0;
    for (int k = 0; k < 3; ++k) f[0x164 / 4 + k] = uniform(-1, 1);
    f[0x170 / 4] = rnd() & 1 ? fs(0.1, 1.5, 40) : 3.14159274f;
    f[0x174 / 4] = rnd() & 1 ? fs(0.2, 3, 40) : 3.14159274f;
    return L;
}
static u32* new_lights(int n) {
    u32* head = nullptr;
    for (int i = 0; i < n; ++i) {
        u32* L = new_light();
        L[0x108 / 4] = (u32)head;
        head = L;
    }
    return head;
}
// A projector in camera space (the relation already made, or not).
static u32* new_projector() {
    u32* p = fresh(0xd0);
    float* f = (float*)p;
    unsigned char* b = (unsigned char*)p;
    p[0] = 0;
    b[0x50] = rnd() % 6 != 0, b[0x6d] = rnd() % 6 != 0;
    float o[3];
    camera_space(o, 1, 200);
    f[0x18 / 4] = fs(0.5, 30, 50);
    for (int k = 0; k < 3; ++k) f[7 + k] = o[k];
    for (int k = 10; k < 19; ++k) f[k] = uniform(-1, 1);
    p[0x4c / 4] = 0;
    return p;
}
static u32* new_projectors(int n) {
    u32* head = nullptr;
    for (int i = 0; i < n; ++i) {
        u32* p = new_projector();
        p[0] = (u32)head;
        head = p;
    }
    return head;
}
// An affecting list of n nodes from DLL v's pool.
static u32 affecting_list(bool projector, int n, u32 target) {
    u32 head = 0;
    for (int i = 0; i < n; ++i) {
        void* const m = ((void*(__cdecl*)(unsigned))g_fn[g_v][projector ? AP_NEW : AL_NEW])(8);
        const u32 a[2] = {target ? target : (u32)fresh(4), head};
        call_thiscall(g_fn[g_v][projector ? AP_CTOR2 : AL_CTOR2], m, a, 2, nullptr);
        head = (u32)m;
    }
    return head;
}
static u32* new_mesh(bool portal_ok) {
    u32* m = fresh(0x130);
    unsigned char* b = (unsigned char*)m;
    b[0x109] = rnd() % 5 == 0 ? (unsigned char)(1 + rnd() % 255) : 0;
    b[0x10a] = portal_ok && rnd() % 8 == 0 ? (unsigned char)(1 + rnd() % 255) : 0;
    ((float*)m)[0x114 / 4] = fs(0.2, 20, 60);
    return m;
}
// An object (CcObject fields by offset) at camera-space p.
static u32* new_object(u32* mesh) {
    u32* o = fresh(0x170);
    unsigned char* b = (unsigned char*)o;
    float p[3];
    camera_space(p, 0.5, 1500);
    make_node(o, p, uniform(0.5, 2));
    o[0x104 / 4] = 0;
    o[0x118 / 4] = rnd() % 12 ? (u32)mesh : 0;
    o[0x120 / 4] = o[0x124 / 4] = o[0x128 / 4] = 0;
    o[0x134 / 4] = rnd() % 4 == 0 ? 1 + rnd() % 2 : 0;
    b[0x148] = (unsigned char)rnd();
    b[0x149] = rnd() % 4 == 0;
    ((float*)o)[0x14c / 4] = rnd() & 1 ? 1.17549435e-38f : fs(0, 0.02, 30);
    ((float*)o)[0x150 / 4] = rnd() & 1 ? 3.40282347e38f : fs(1, 2000, 30);
    b[0x165] = rnd() % 8 ? (unsigned char)(1 + rnd() % 2) : 0;
    b[0x166] = rnd() & 1;
    return o;
}
static u32* new_room(u32* world) {
    u32* r = fresh(0x60);
    r[2] = r[3] = r[4] = 0;
    r[0x2c / 4] = world ? (u32)world : (u32)r;
    r[0x30 / 4] = (u32)new_lights((int)(rnd() % 4));
    r[0x34 / 4] = (u32)new_projectors((int)(rnd() % 3));
    r[0x38 / 4] = 0;
    return r;
}
static u32* new_list() {
    u32* l = fresh(0x28);
    for (int k = 0; k < 10; ++k) l[k] = 0;
    u32* clip = fresh(4);
    clip[0] = (u32)g_clip_vft;
    l[7] = (u32)clip;
    return l;
}

// AddVisiblePolygonsToRenderList's object: a mesh of nv vertices (a list)
// and np polygons, its object vertices and polygons, a few materials (with
// a texture or not, stamped this frame or not).
static u32* polygons_object(CcCamera* cam) {
    const int nv = 3 + (int)(rnd() % 10), np = (int)(rnd() % 12);
    u32* mesh = new_mesh(false);
    u32* head = nullptr;
    u32* vx[16];
    for (int i = nv - 1; i >= 0; --i) {
        u32* v = fresh(0x18);
        for (int k = 0; k < 3; ++k) ((float*)v)[k] = fs(-8, 8, 300);
        v[3] = (u32)head;
        head = v;
        vx[i] = v;
    }
    (void)vx;
    mesh[0x120 / 4] = (u32)head;
    mesh[0x118 / 4] = (u32)np;
    u32* o = fresh(0x170);
    float* rel = (float*)(o + 0x20 / 4);
    rotation(rel, uniform(0.5, 2));
    float p[3];
    camera_space(p, 2, 80);
    for (int k = 0; k < 3; ++k) rel[11 + k] = p[k];
    o[0x118 / 4] = (u32)mesh;
    u32* ov = fresh(4 * nv);
    for (int i = 0; i < nv; ++i) ov[i] = (u32)fresh(0x1c);
    o[0x13c / 4] = (u32)ov;
    u32* mats[3];
    const u32 frame = ((u32*)cam)[0x94c / 4];
    u32* tex = fresh(0x90);
    tex[0x80 / 4] = rnd() & 1 ? frame : frame + 1;
    for (int k = 0; k < 3; ++k) {
        u32* m = fresh(0x60);
        m[1] = rnd() % 4 == 0 ? 1 + rnd() % 4 : 0;
        m[2] = rnd() % 3 ? (rnd() & 1 ? (u32)tex : (u32)fresh(0x90)) : 0;
        if (m[2] && m[2] != (u32)tex) ((u32*)m[2])[0x80 / 4] = rnd() & 1 ? frame : frame + 1;
        m[8] = rnd() % 3 == 0 ? frame : frame + 2;
        mats[k] = m;
    }
    u32* op = fresh(4 * (np ? np : 1));
    for (int i = 0; i < np; ++i) {
        u32* q = fresh(0x1c);
        u32* mp = fresh(0x20);
        for (int k = 0; k < 3; ++k) mp[2 + k] = rnd() % nv;
        if (rnd() % 6) mp[2] = 0, mp[3] = 1 + rnd() % (nv - 1), mp[4] = 1 + rnd() % (nv - 1);
        mp[5] = (u32)mats[rnd() % 3];
        q[4] = (u32)mp;
        op[i] = (u32)q;
    }
    o[0x140 / 4] = (u32)op;
    return o;
}

static int rl_run(int v, int op, u32* out, unsigned short cw) {
    arena_reset();
    reset_pools(0xcd);
    g_arena_on = true;
    g_v = v;
    g_nlog = 0;
    g_list = nullptr;
    set_cw(0x027f);
    void* self = nullptr;
    u32 a[3] = {0, 0, 0};
    int na = 0;
    bool ret_val = false, cdecl_call = false;
    switch (op) {
    case AL_NEW: case AP_NEW: case AL_DELETE: case AP_DELETE: {
        const bool pj = op == AP_NEW || op == AP_DELETE;
        u32 live[6];
        const int n = (int)(rnd() % 6);
        for (int i = 0; i < n; ++i) live[i] = affecting_list(pj, 1, 0);
        cdecl_call = true;
        if (op == AL_NEW || op == AP_NEW) a[0] = 8, ret_val = true;
        else a[0] = n ? live[(rnd() & 1) ? n - 1 : rnd() % n] : (u32)fresh(8);
        break;
    }
    case AL_CTOR0: case AP_CTOR0: case RL_CTOR: self = fresh(0x28), ret_val = true; break;
    case AL_CTOR2: case AP_CTOR2: self = fresh(8), a[0] = rnd(), a[1] = rnd(), na = 2, ret_val = true; break;
    case AL_ASSIGN: case AP_ASSIGN: self = fresh(8), a[0] = (u32)fresh(8), na = 1, ret_val = true; break;
    case RL_ASSIGN: self = fresh(0x28), a[0] = (u32)fresh(0x28), na = 1, ret_val = true; break;
    case LS_ASSIGN: self = fresh(0x800), a[0] = (u32)fresh(0x800), na = 1, ret_val = true; break;
    case AL_DTOR: case AP_DTOR: {
        const bool pj = op == AP_DTOR;
        const u32 head = affecting_list(pj, 1 + (int)(rnd() % 5), 0);
        self = (void*)head;
        break;
    }
    case LS_SORT: case LS_POSTSORT: {
        u32* ls = fresh(0x800);
        const int n = (int)(rnd() % 40) - 2;
        u32* head = nullptr;
        for (int i = 0; i < n; ++i) {
            u32* s = fresh(0xc);
            s[0] = (u32)g_sorted_vft;
            s[1] = (u32)head;
            if (rnd() % 3 == 0) s[2] = head ? head[2] : rnd();  // equal keys
            head = s;
        }
        if (op == LS_POSTSORT) {
            for (int i = 0; i < 256; ++i) ls[256 + i] = 0;
            for (u32* s = head; s;) {  // into the second array's buckets
                u32* nx = (u32*)s[1];
                const u32 k = rnd() % 256;
                s[1] = ls[256 + k], ls[256 + k] = (u32)s;
                s = nx;
            }
            a[0] = rnd();
        } else {
            a[0] = (u32)head;
        }
        self = ls, na = 1;
        break;
    }
    case OB_POLYS: {
        CcCamera* cam = new_camera();
        u32* o = polygons_object(cam);
        u32* l = new_list();
        if (rnd() & 1) {  // earlier entries (their own lists ended)
            u32* t = fresh(0x90);
            u32* m = fresh(0x60);
            u32* s = fresh(0xc);
            t[0x7c / 4] = 0, m[0x24 / 4] = m[0x28 / 4] = 0, s[1] = 0;
            l[4] = (u32)t, l[5] = (u32)m, l[6] = (u32)s;
        }
        g_list = l;
        self = o, a[0] = (u32)cam, a[1] = (u32)l, a[2] = rnd() % 5 == 0, na = 3;
        break;
    }
    case OB_LIGHTS: case OB_PROJ: {
        CcCamera* cam = new_camera();
        u32* o = new_object(new_mesh(true));
        ((float*)o)[0x138 / 4] = fs(0.2, 30, 60);
        float* rel = (float*)(o + 0x4c / 4);
        camera_space(rel, 1, 300);
        if (rnd() & 1) o[0x120 / 4] = affecting_list(false, 1 + rnd() % 2, 0), o[0x124 / 4] = affecting_list(false, rnd() % 2, 0);
        if (rnd() & 1) o[0x128 / 4] = affecting_list(true, 1 + rnd() % 2, 0);
        const int n = (int)(rnd() % 6);
        self = o, a[0] = op == OB_LIGHTS ? (u32)new_lights(n) : (u32)new_projectors(n), a[1] = (u32)cam, na = 2;
        break;
    }
    case RM_OBJECTS: {
        CcCamera* cam = new_camera();
        u32* world = new_room(nullptr);
        u32* r = rnd() % 3 ? new_room(world) : world;
        u32* l = new_list();
        u32* head = nullptr;
        for (int n = (int)(rnd() % 8); n > 0; --n) {
            u32* o = new_object(new_mesh(true));
            o[0x104 / 4] = (u32)head;
            head = o;
        }
        g_list = l;
        self = r, a[0] = (u32)cam, a[1] = (u32)l, a[2] = (u32)head, na = 3;
        break;
    }
    case RM_CUSTOM: {
        CcCamera* cam = new_camera();
        u32* l = new_list();
        u32* head = nullptr;
        for (int n = (int)(rnd() % 8); n > 0; --n) {
            u32* o = fresh(0x114);
            float p[3];
            camera_space(p, 0.5, 1500);
            make_node(o, p, uniform(0.5, 2));
            o[0] = (u32)g_custom_vft;
            o[0x104 / 4] = (u32)head;
            ((unsigned char*)o)[0x110] = rnd() % 6 ? (unsigned char)(1 + rnd() % 255) : 0;
            head = o;
        }
        if (rnd() & 1) {
            u32* e = fresh(0xc);
            e[1] = 0;
            l[6] = (u32)e;
        }
        g_list = l;
        self = new_room(nullptr), a[0] = (u32)cam, a[1] = (u32)l, a[2] = (u32)head, na = 3;
        break;
    }
    case RM_INIT: case RL_DTOR: {
        // rooms whose object lists hold objects with affecting lists
        u32* rooms = nullptr;
        u32* world = new_room(nullptr);
        for (int n = op == RM_INIT ? 1 : (int)(rnd() % 4); n > 0; --n) {
            u32* r = rnd() & 1 ? new_room(world) : world;
            if (r == world && world[0x38 / 4]) continue;
            for (int k = 0; k < 3; ++k)
                for (int m = (int)(rnd() % 4); m > 0; --m) {
                    u32* o = new_object(nullptr);
                    o[0x120 / 4] = rnd() % 3 ? affecting_list(false, 1 + rnd() % 3, 0) : 0;
                    o[0x124 / 4] = rnd() % 3 ? affecting_list(false, 1 + rnd() % 2, 0) : 0;
                    o[0x128 / 4] = rnd() % 3 ? affecting_list(true, 1 + rnd() % 3, 0) : 0;
                    o[0x104 / 4] = r[2 + k];
                    r[2 + k] = (u32)o;
                }
            for (u32* p = (u32*)r[0x34 / 4]; p; p = (u32*)p[0])
                if (rnd() & 1) {
                    u32* q = fresh(8);
                    q[0] = (u32)g_polys_vft;
                    p[0x4c / 4] = (u32)q;
                }
            r[0x38 / 4] = (u32)rooms;
            rooms = r;
            if (r == world) break;
        }
        if (op == RM_INIT) {
            self = rooms;
        } else {
            u32* l = new_list();
            l[3] = (u32)rooms;
            if (rnd() & 1) {
                u32* q = fresh(8);
                q[0] = (u32)g_polys_vft;
                l[8] = (u32)q;
            }
            if (rnd() % 3 == 0) {  // temporary sprites (no room, the rest zero)
                u32* t2 = rnd() & 1 ? fresh(0x90) : nullptr;
                u32* t = fresh(0x90);
                memset(t, 0, 0x90);
                if (t2) memset(t2, 0, 0x90);
                if (t2) t[0x80 / 4] = (u32)t2;
                l[9] = (u32)t;
            }
            self = l;
        }
        break;
    }
    default: break;
    }
    set_cw(cw);
    srt_test::paint_stack();
    u32 ret;
    if (cdecl_call) ret = ((u32(__cdecl*)(u32))g_fn[v][op])(a[0]);
    else ret = call_thiscall(g_fn[v][op], self, a, na, nullptr);
    const bool leak = fpu_tags() != 0xffff;
    if (leak) fpu_reset(cw);
    if (!ret_val) ret = 0;
    g_arena_on = false;
    if (v == 0 && g_list) {
        g_cov[1] += chain(g_list[0], 0x11c) + chain(g_list[1], 0x11c) + chain(g_list[2], 0x11c);
        g_cov[2] += chain(g_list[6], 4);
        for (u32 m = g_list[5]; m; m = *(u32*)(m + 0x24)) g_cov[3] += chain(*(u32*)(m + 0x28), 4);
    }
    if (v == 0 && (op == OB_LIGHTS || op == RM_OBJECTS)) g_cov[4] += g_counters[0][0];
    if (v == 0 && (op == OB_PROJ || op == RM_OBJECTS)) g_cov[5] += g_counters[0][3];
    int k = 0;
    const u32* w = (const u32*)g_arena;
    for (u32 i = 0; i < g_arena_used / 4; ++i) out[k++] = token(w[i]);
    for (int i = 0; i < kSlots * 2; ++i) out[k++] = token(((const u32*)(g_base[v] + kLightOff))[i]);
    for (int i = 0; i < kSlots * 2; ++i) out[k++] = token(((const u32*)(g_base[v] + kProjOff))[i]);
    for (int i = 0; i < 6; ++i) out[k++] = g_counters[v][i];
    out[k++] = token((u32)g_next[v][0]), out[k++] = token((u32)g_next[v][1]);
    out[k++] = (u32)g_ndel;
    for (int i = 0; i < g_ndel; ++i) out[k++] = g_dels[i];
    out[k++] = token(ret);
    out[k++] = leak;
    out[k++] = (u32)g_nlog;
    for (int i = 0; i < g_nlog; ++i) out[k++] = g_log[i];
    return k;
}

static int run_renderlist(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < RL_COUNT; ++op) {
        g_fn[0][op] = GetProcAddress(orig, kRlOps[op].name);
        g_fn[1][op] = GetProcAddress(ours, kRlOps[op].name);
        if (!g_fn[0][op] || !g_fn[1][op]) {
            printf("%-42s missing export\n", kRlOps[op].label);
            return 1;
        }
        if (g_fn[0][op] != g_fn[1][op] && (!filter || filter_hit(kRlOps[op].label, filter))) any = true;
    }
    if (!any) return 0;
    {
        void (Clip::*c0)() = &Clip::s0;
        bool (Clip::*c2)(CcCoord3d&, float) = &Clip::is_object_visible;
        for (u32& s : g_clip_vft) memcpy(&s, &c0, 4);
        memcpy(&g_clip_vft[2], &c2, 4);
        void (Custom::*u0)() = &Custom::s0;
        int (Custom::*u18)(void*, void*) = &Custom::is_visible;
        for (u32& s : g_custom_vft) memcpy(&s, &u0, 4);
        memcpy(&g_custom_vft[18], &u18, 4);
        void (Sorted::*s0)(void*) = &Sorted::post_sort;
        memcpy(&g_sorted_vft[0], &s0, 4);
        void (Polys::*p0)() = &Polys::s0;
        void (Polys::*p1)() = &Polys::delete_all;
        memcpy(&g_polys_vft[0], &p0, 4);
        memcpy(&g_polys_vft[1], &p1, 4);
    }
    for (int d = 0; d < 2; ++d) {
        g_sprite_vft[d][0] = (u32)GetProcAddress(d ? ours : orig, "??_7CcSprite@@6B@");
        g_sprite_vft[d][1] = (u32)GetProcAddress(d ? ours : orig, "??_7CcTempSprite@@6B@");
    }
    if (!find_pools(orig, ours)) return 1;
    if (!hook_heap(orig, ours)) {
        printf("%-42s imports not found: skipped\n", "CcRenderList");
        return 1;
    }
    int failures = 0;
    for (int op = 0; op < RL_COUNT; ++op) {
        if (filter && !filter_hit(kRlOps[op].label, filter)) continue;
        if (g_fn[0][op] == g_fn[1][op]) continue;
        printf("%-42s ", kRlOps[op].label);
        fflush(nullptr);
        Stat sd = {};
        int shown = 0;
        for (u32& c : g_cov) c = 0;
        const bool big = op == OB_POLYS || op == OB_LIGHTS || op == OB_PROJ || op == RM_OBJECTS || op == RM_CUSTOM ||
                         op == LS_SORT;
        const int n = big ? iterations : iterations / 10;
        for (int it = 0; it < n; ++it) {
            static u32 wa[1 << 17], wb[1 << 17];
            const u64 seed = 0x4e1du ^ cw ^ ((u64)op << 36) ^ ((u64)it << 12);
            g_rng = seed;
            int na = 0;
            if (!guard_orig([&] { na = rl_run(0, op, wa, cw); })) continue;
            u32 keep[6];
            memcpy(keep, g_cov, sizeof keep);
            g_rng = seed;
            int nb = 0;
            guard_ours([&] { nb = rl_run(1, op, wb, cw); });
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
        printf("%8u %12s %22s %22s  (%u clip calls; %u listed, %u sorted, %u batched; %u lights, %u projectors)\n", sd.n,
               ok ? "exact" : "DIFF", "(arena, pools)", "", g_cov[0], g_cov[1], g_cov[2], g_cov[3], g_cov[4], g_cov[5]);
        fflush(nullptr);
    }
    reset_pools(0);  // as the static constructors left them, for the original's exit
    return failures;
}

}  // namespace renderlist_test
using renderlist_test::run_renderlist;
