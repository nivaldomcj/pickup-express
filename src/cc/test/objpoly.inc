// Included by ccdiff.cpp after polypaint.inc. The per-polygon render classes
// (docs/port/cc-replacement.md, "Step 4.5.4.1"): CcObjVertex, CcObjPolygon,
// CcProjectorPoly, CcTexLayerPoly, CcTexLayer, CcTexLayerReference, with the
// projector and texture-layer polygon pools.
//
// Each case builds what the function reads in the arena: an object with its
// vertices (camera space, near the planes, now and then a special value),
// the mesh polygon with its uv, material and maybe a paint (the test's),
// projectors reaching the object (frames around the polygon, facing it or
// not), texture layers, a camera whose chain is the test's sink and whose
// device is the test's, a render list. Both DLLs' pools are emptied first
// (counters zero, next slots at the bases, the first slots patterned).
// Compared: the used arena (vftables as tokens), the first pool slots, the
// counters and next slots (pool addresses as offsets), the deletes, the
// result, and what the sink, the device and the paint were given. The sink
// records only fields that are set: a corner cut on the stack by
// CcProjectorPoly::ClipLine leaves the screen position, device z, rhw and
// the rhw-scaled set unset (and w past stage 1), and the stack below the
// first frame holds other frames' leftovers, which differ between the DLLs.

#include "../objpoly.h"

namespace objpoly_test {

using clip_test::fresh;
using clip_test::g_cc;

#define OBJPOLY_OPS(X)                                                                                                  \
    X(OV_CTOR, "CcObjVertex::CcObjVertex", "??0CcObjVertex@@QAE@H@Z")                                                   \
    X(OV_DTOR, "CcObjVertex::~CcObjVertex", "??1CcObjVertex@@QAE@XZ")                                                   \
    X(OV_ASSIGN, "CcObjVertex::operator=", "??4CcObjVertex@@QAEAAV0@ABV0@@Z")                                           \
    X(OV_OOW, "CcObjVertex::GetOow", "?GetOow@CcObjVertex@@QAEXPAVCcCamera@@@Z")                                        \
    X(OV_PREP, "CcObjVertex::PrepAsVisible", "?PrepAsVisible@CcObjVertex@@QAEXPAVCcCamera@@PAVCcObject@@@Z")            \
    X(OP_CTOR, "CcObjPolygon::CcObjPolygon(CcPolygon*)", "??0CcObjPolygon@@IAE@PAVCcPolygon@@@Z")                      \
    X(OP_COPY, "CcObjPolygon::CcObjPolygon(const&)", "??0CcObjPolygon@@QAE@ABV0@@Z")                                    \
    X(OP_DTOR, "CcObjPolygon::~CcObjPolygon", "??1CcObjPolygon@@IAE@XZ")                                                \
    X(OP_ASSIGN, "CcObjPolygon::operator=", "??4CcObjPolygon@@QAEAAV0@ABV0@@Z")                                         \
    X(OP_POSTSORT, "CcObjPolygon::PostSort", "?PostSort@CcObjPolygon@@MAEXPAX@Z")                                       \
    X(OP_MESHTYPE, "CcObjPolygon::GetMeshType", "?GetMeshType@CcObjPolygon@@QAE?AW4CC_MESHTYPE@@XZ")                    \
    X(OP_PORTALTYPE, "CcObjPolygon::GetPortalType", "?GetPortalType@CcObjPolygon@@QAE?AW4CC_PORTALTYPE@@XZ")            \
    X(OP_PORTALROOM, "CcObjPolygon::GetPortalRoom", "?GetPortalRoom@CcObjPolygon@@QAEPAVCcRoom@@XZ")                    \
    X(OP_VISIBLE, "CcObjPolygon::GetObjectVisible", "?GetObjectVisible@CcObjPolygon@@QAE_NXZ")                          \
    X(OP_MESHPOLY, "CcObjPolygon::GetMeshPoly", "?GetMeshPoly@CcObjPolygon@@QAEPAVCcPolygon@@XZ")                       \
    X(OP_OWNER, "CcObjPolygon::GetOwnerObject", "?GetOwnerObject@CcObjPolygon@@QAEPAVCcObject@@XZ")                     \
    X(OP_SHAPE, "CcObjPolygon::RenderToShape", "?RenderToShape@CcObjPolygon@@IAEXPAVCcCamera@@@Z")                      \
    X(OP_RENDER, "CcObjPolygon::Render", "?Render@CcObjPolygon@@IAEXPAVCcCamera@@H@Z")                                  \
    X(PP_NEW, "CcProjectorPoly::operator new", "??2CcProjectorPoly@@SAPAXI@Z")                                          \
    X(PP_DELETE, "CcProjectorPoly::operator delete", "??3CcProjectorPoly@@SAXPAX@Z")                                    \
    X(PP_CTOR, "CcProjectorPoly::CcProjectorPoly", "??0CcProjectorPoly@@QAE@XZ")                                        \
    X(PP_COPY, "CcProjectorPoly::CcProjectorPoly(const&)", "??0CcProjectorPoly@@QAE@ABV0@@Z")                           \
    X(PP_DTOR, "CcProjectorPoly::~CcProjectorPoly", "??1CcProjectorPoly@@MAE@XZ")                                       \
    X(PP_ASSIGN, "CcProjectorPoly::operator=", "??4CcProjectorPoly@@QAEAAV0@ABV0@@Z")                                   \
    X(PP_DELALL, "CcProjectorPoly::DeleteAll", "?DeleteAll@CcProjectorPoly@@UAEXXZ")                                    \
    X(PP_ADDREND, "CcProjectorPoly::AddToRenderer", "?AddToRenderer@CcProjectorPoly@@QAEXPAVCcProjector@@@Z")           \
    X(PP_CLIPPOLY, "CcProjectorPoly::ClipPolygon",                                                                      \
      "?ClipPolygon@CcProjectorPoly@@QAEXPAVCcCamera@@AAVCcPolyVertexClipD@@11H@Z")                                     \
    X(PP_CLIPLINE, "CcProjectorPoly::ClipLine", "?ClipLine@CcProjectorPoly@@QAEXAAVCcPolyVertexClipD@@00H@Z")           \
    X(PP_RENDER, "CcProjectorPoly::Render", "?Render@CcProjectorPoly@@QAEXPAVCcCamera@@AAVCcColorFlt@@@Z")              \
    X(TP_NEW, "CcTexLayerPoly::operator new", "??2CcTexLayerPoly@@SAPAXI@Z")                                            \
    X(TP_DELETE, "CcTexLayerPoly::operator delete", "??3CcTexLayerPoly@@SAXPAX@Z")                                      \
    X(TP_CTOR, "CcTexLayerPoly::CcTexLayerPoly", "??0CcTexLayerPoly@@QAE@XZ")                                           \
    X(TP_COPY, "CcTexLayerPoly::CcTexLayerPoly(const&)", "??0CcTexLayerPoly@@QAE@ABV0@@Z")                              \
    X(TP_DTOR, "CcTexLayerPoly::~CcTexLayerPoly", "??1CcTexLayerPoly@@MAE@XZ")                                          \
    X(TP_ASSIGN, "CcTexLayerPoly::operator=", "??4CcTexLayerPoly@@QAEAAV0@ABV0@@Z")                                     \
    X(TP_ADDLIST, "CcTexLayerPoly::AddToRenderList", "?AddToRenderList@CcTexLayerPoly@@QAEXPAVCcRenderList@@@Z")        \
    X(TP_RENDER, "CcTexLayerPoly::Render", "?Render@CcTexLayerPoly@@QAEXPAVCcCamera@@@Z")                               \
    X(TL_CTOR, "CcTexLayer::CcTexLayer", "??0CcTexLayer@@QAE@PAVCcObjPolygon@@@Z")                                      \
    X(TL_DTOR, "CcTexLayer::~CcTexLayer", "??1CcTexLayer@@IAE@XZ")                                                      \
    X(TL_ASSIGN, "CcTexLayer::operator=", "??4CcTexLayer@@QAEAAV0@ABV0@@Z")                                             \
    X(TL_ATTEMPT, "CcTexLayer::AttemptDelete", "?AttemptDelete@CcTexLayer@@IAEXXZ")                                     \
    X(TL_RELEASE, "CcTexLayer::Release", "?Release@CcTexLayer@@QAEXXZ")                                                 \
    X(TL_ADDREF, "CcTexLayer::AddReference", "?AddReference@CcTexLayer@@QAEXXZ")                                        \
    X(TR_CTOR, "CcTexLayerReference::CcTexLayerReference", "??0CcTexLayerReference@@QAE@XZ")                            \
    X(TR_DTOR, "CcTexLayerReference::~CcTexLayerReference", "??1CcTexLayerReference@@QAE@XZ")                           \
    X(TR_ASSIGN, "CcTexLayerReference::operator=", "??4CcTexLayerReference@@QAEAAV0@ABV0@@Z")                           \
    X(C_LAYERS, "CcCamera::RenderLayerPolys", "?RenderLayerPolys@CcCamera@@IAEXAAVCcRenderList@@@Z")
enum ObjPolyOpId {
#define OBJPOLY_ID(id, label, name) id,
    OBJPOLY_OPS(OBJPOLY_ID)
#undef OBJPOLY_ID
        OBJPOLY_COUNT
};
static const struct {
    const char* label;
    const char* name;
} kObjPolyOps[OBJPOLY_COUNT] = {
#define OBJPOLY_DEF(id, label, name) {label, name},
    OBJPOLY_OPS(OBJPOLY_DEF)
#undef OBJPOLY_DEF
};
static const void* g_fn[2][OBJPOLY_COUNT];
static const int kVft = 4;
static const char* const kObjPolyVft[kVft] = {"??_7CcObjPolygon@@6B@", "??_7CcProjectorPoly@@6B@", "??_7CcTexLayerPoly@@6B@",
                                              "??_7CcSortObject@@6B@"};
static u32 g_vft[2][kVft];

// ---- the pools ---------------------------------------------------------------------

// The render pools' struct (pool.h): projector polygons at 0, texture-layer
// polygons at 0x5f400, the counters (live, top, max of each) at 0xc7404.
static const u32 kProjOff = 0, kTexOff = 0x5f400, kCountOff = 0xc7404, kPoolBytes = 0xc7404 + 6 * 4;
// PUE1's Cc.dll (src/cc/release.h): its .data a page later (tools: the instructions
// that use them, in paired functions).
#ifdef PUX_PUE1
static const u32 kOrigPoolRva = 0x5a250, kOrigNextRva = 0x59088;
#else
static const u32 kOrigPoolRva = 0x59250, kOrigNextRva = 0x58088;
#endif
static const int kSlotsCompared = 24;
static unsigned char* g_pool[2];
static u32* g_counters[2];
static unsigned char** g_next[2];  // projector, texture layer
static bool g_pools_known;

static void reset_pools() {
    for (int d = 0; d < 2; ++d) {
        memset(g_pool[d] + kProjOff, 0xcd, kSlotsCompared * 0x54);
        memset(g_pool[d] + kTexOff, 0xcd, kSlotsCompared * 0x68);
        memset(g_counters[d], 0, 6 * 4);
        g_next[d][0] = g_pool[d] + kProjOff;
        g_next[d][1] = g_pool[d] + kTexOff;
    }
}
static bool find_pools(void* orig, void* ours) {
    if (g_pools_known) return true;
    void* const dll[2] = {orig, ours};
    for (int d = 0; d < 2; ++d) {
        auto take = [&](int nw, int del) {
            void* const p = ((void*(__cdecl*)(unsigned))g_fn[d][nw])(0x54);
            ((void(__cdecl*)(void*))g_fn[d][del])(p);
            return (unsigned char*)p;
        };
        unsigned char* const proj = take(PP_NEW, PP_DELETE);
        unsigned char* const tex = take(TP_NEW, TP_DELETE);
        if (tex != proj + kTexOff) {
            printf("%-42s the %s pools are not laid out as the original's\n", "CcProjectorPoly", d ? "our" : "original's");
            return false;
        }
        g_pool[d] = proj;
        g_counters[d] = (u32*)(proj + kCountOff);
        const unsigned char* b = (const unsigned char*)dll[d];
        const u32 pe = *(const u32*)(b + 0x3c);
        const unsigned nsec = *(const unsigned short*)(b + pe + 6), opt = *(const unsigned short*)(b + pe + 20);
        g_next[d] = nullptr;
        for (unsigned sct = 0; sct < nsec && !g_next[d]; ++sct) {
            const unsigned char* sh = b + pe + 24 + opt + 40 * sct;
            if (!(*(const u32*)(sh + 36) & 0x80000000u)) continue;  // writable
            const u32* w = (const u32*)(b + *(const u32*)(sh + 12));
            const u32 n = *(const u32*)(sh + 8) / 4;
            for (u32 i = 0; i + 2 <= n; ++i)
                if (w[i] == (u32)proj && w[i + 1] == (u32)tex) {
                    g_next[d] = (unsigned char**)(w + i);
                    break;
                }
        }
        if (!g_next[d]) {
            printf("%-42s the %s next slots not found\n", "CcProjectorPoly", d ? "our" : "original's");
            return false;
        }
    }
    if (g_pool[0] != (unsigned char*)orig + kOrigPoolRva || (unsigned char*)g_next[0] != (unsigned char*)orig + kOrigNextRva) {
        printf("%-42s the original's pools are not at their RVAs\n", "CcProjectorPoly");
        return false;
    }
    g_pools_known = true;
    return true;
}
// A word with addresses as tokens: either DLL's pools by offset, vftables by index.
static u32 token(u32 x) {
    for (int d = 0; d < 2; ++d) {
        const u32 off = x - (u32)g_pool[d];
        if (off < kPoolBytes) return 0x7e000000u + off;
    }
    for (int e = 0; e < 2; ++e)
        for (int c = 0; c < kVft; ++c)
            if (x == g_vft[e][c]) return 0x7ff7c000u + (u32)c;
    return x;
}

// ---- the sink, the device and the paint --------------------------------------------

static const int kMaxLog = 1 << 14;
static u32 g_log[kMaxLog];
static int g_nlog;
static void log_word(u32 w) {
    if (g_nlog < kMaxLog) g_log[g_nlog++] = w;
}
static unsigned char* g_case_lo;  // the case's objects (an arena corner has every field set)
static unsigned char* g_case_hi;
enum SinkMode { SINK_CLIP, SINK_RENDER, SINK_SHAPE };
static SinkMode g_mode;
static u32 g_cov[6];  // sink calls; stack corners; projector polygons made; layer polygons made; paint calls

static void log_corner(const CcPolyVertex* p) {
    const GtVertex& g = p->gt;
    const bool arena = (unsigned char*)p >= g_case_lo && (unsigned char*)p < g_case_hi;
    if (!arena) ++g_cov[1];
    log_word(arena);
    log_word((u32)g.gouraud | (u32)g.alpha << 8 | (u32)g.has_uv << 16 | (u32)g.projected << 24);
    log_word(g.rhw_valid);
    log_word(bits_of(p->x)), log_word(bits_of(p->y)), log_word(bits_of(p->z));
    if (g_mode == SINK_SHAPE) {
        log_word(bits_of(g.rhw));
        return;
    }
    log_word(bits_of(g.r)), log_word(bits_of(g.g)), log_word(bits_of(g.b)), log_word(bits_of(g.a));
    if (g_mode == SINK_RENDER) {
        log_word(bits_of(g.rhw));
        log_word(bits_of(g.z));  // the stack's pattern plus the material's bias
        if (g.has_uv) log_word(bits_of(g.u)), log_word(bits_of(g.v));
        return;
    }
    log_word(bits_of(g.u)), log_word(bits_of(g.v));
    if (!arena) return;
    log_word(((const CcPolyVertexClipD*)p)->extra);
    const float* const rest[] = {&g.sx, &g.sy, &g.z, &g.rhw, &g.rw, &g.gw, &g.bw, &g.aw, &g.uw, &g.vw};
    for (const float* f : rest) log_word(bits_of(*f));
}

struct Sink {
    void process(CcPolyVertex* a, CcPolyVertex* b, CcPolyVertex* c, int stage);
};
void Sink::process(CcPolyVertex* a, CcPolyVertex* b, CcPolyVertex* c, int stage) {
    ++g_cov[0];
    log_word(0x5a5a0000u | (u32)stage);
    log_corner(a), log_corner(b), log_corner(c);
}
struct Device {
    void other();
    void begin(void* material, int zmode, int primitive);
    void end();
};
void Device::other() { log_word(0xdead0000u); }
void Device::begin(void* material, int zmode, int primitive) {
    log_word(0xbe000000u), log_word((u32)material), log_word((u32)zmode), log_word((u32)primitive);
}
void Device::end() { log_word(0xed000000u); }
// The paint: records the slot and writes colours made from the positions.
struct Paint {
    void paint(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c);
    void paint_a(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c);
    int type();
};
static void paint_corner(CcPolyVertex& v, bool alpha) {
    const u32 h = bits_of(v.x) * 3 + bits_of(v.y) * 5 + bits_of(v.z) * 7;
    v.gt.r = (float)(h & 0xff) / 255.0f;
    v.gt.g = (float)(h >> 8 & 0xff) / 255.0f;
    v.gt.b = (float)(h >> 16 & 0xff) / 255.0f;
    if (alpha) v.gt.a = (float)(h >> 24) / 255.0f;
}
void Paint::paint(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c) {
    ++g_cov[4];
    log_word(0x9a000000u);
    log_word(bits_of(a.gt.a)), log_word(bits_of(b.gt.a)), log_word(bits_of(c.gt.a));
    paint_corner(a, false), paint_corner(b, false), paint_corner(c, false);
}
void Paint::paint_a(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c) {
    ++g_cov[4];
    log_word(0x9a000001u);
    paint_corner(a, true), paint_corner(b, true), paint_corner(c, true);
}
int Paint::type() { return 4; }
static u32 g_sink_vft[1], g_device_vft[18], g_paint_vft[3];

// ---- inputs ------------------------------------------------------------------------

static float fs(double a, double b, u32 odds) { return clip_test::maybe_special(uniform(a, b), odds); }

// The camera of clip_test with the render path's fields: mirror, render
// list, chain (the sink), device, the polygon counter.
static CcCamera* new_camera() {
    CcCamera* const c = clip_test::new_camera();
    unsigned char* const b = (unsigned char*)c;
    b[0x91c] = (rnd() % 4) == 0;
    u32* const list = fresh(0x30);
    if (rnd() & 1) list[8] = 0;
    *(u32**)(b + 0x920) = list;
    u32* const s = fresh(4);
    s[0] = (u32)g_sink_vft;
    *(u32**)(b + 0x954) = s;
    u32* const dev = fresh(4);
    dev[0] = (u32)g_device_vft;
    *(u32**)(b + 0xf8) = dev;
    return c;
}

// An object vertex in camera space (oow and its flag maybe already set).
static u32* new_objvertex(int index) {
    u32* v = fresh(0x1c);
    float* f = (float*)v;
    f[2] = clip_test::gen_z();
    const float zz = f[2] > 0 ? f[2] : 1.0f;
    f[0] = fs(-zz, zz, 200), f[1] = fs(-zz, zz, 200);
    f[3] = uniform(0.001, 1);
    v[4] = (u32)index;
    ((unsigned char*)v)[0x14] = (rnd() % 3) == 0;
    v[6] = (rnd() & 1) ? (u32)fresh(12) : 0;
    return v;
}

// A projector framing the triangle (or not), facing it (or not).
static u32* new_projector(const float (*t)[3]) {
    u32* p = fresh(0xd0);
    float* f = (float*)p;
    float c[3], ext = 0;
    for (int k = 0; k < 3; ++k) {
        c[k] = (t[0][k] + t[1][k] + t[2][k]) / 3;
        for (int i = 0; i < 3; ++i) {
            const float d = t[i][k] - c[k];
            if (d > ext) ext = d;
            if (-d > ext) ext = -d;
        }
    }
    if (!(ext > 1e-3f) || ext > 1e6f) ext = 1;
    for (int k = 0; k < 3; ++k) f[7 + k] = c[k] + ext * uniform(-1.5, 1.5);  // +0x1c position
    for (int a = 0; a < 3; ++a)
        for (int k = 0; k < 3; ++k) f[10 + 3 * a + k] = uniform(-1, 1);  // axes u, v, w
    const float s = 1.0f / ext;
    f[4] = s * uniform(0.2, 3), f[3] = s * uniform(0.2, 3), f[5] = s * uniform(0.05, 1.5);  // +0x10 u, +0xc v, +0x14 w
    if (rnd() % 30 == 0) f[3 + rnd() % 3] = special();
    p[0x4c / 4] = (rnd() & 1) ? (u32)fresh(0x54) : 0;  // its list
    f[0xc4 / 4] = fs(0, 2, 50);
    return p;
}

struct Scene {
    CcCamera* cam;
    u32* objpoly;
    u32* object;
    u32* mesh_poly;
    u32* material;
};
// An object polygon of an object with nv vertices, its mesh polygon,
// material, uv, paint, projectors and texture layers.
static void build(Scene& s, bool projectors) {
    s.cam = new_camera();
    const int nv = 3 + (int)(rnd() % 3);
    u32* obj = fresh(0x170);
    u32* verts = fresh(4 * nv);
    for (int i = 0; i < nv; ++i) verts[i] = (u32)new_objvertex(i);
    obj[0x13c / 4] = (u32)verts;
    float* amb = (float*)(obj + 0x154 / 4);
    for (int k = 0; k < 3; ++k) amb[k] = fs(0, 1.5, 100);
    u32* mp = fresh(0x20);
    float* uv = (float*)fresh(0x18);
    for (int k = 0; k < 6; ++k) uv[k] = fs(-1, 2, 100);
    mp[1] = (u32)uv;
    int idx[3] = {0, 1, 2};
    for (int k = 0; k < 3; ++k) idx[k] = (int)(rnd() % nv);
    if (rnd() % 8) idx[1] = (idx[0] + 1) % nv, idx[2] = (idx[0] + 2) % nv;  // mostly distinct
    mp[2] = (u32)idx[0], mp[3] = (u32)idx[1], mp[4] = (u32)idx[2];
    u32* mat = fresh(0x60);
    ((unsigned char*)mat)[0] = (rnd() & 1) ? (unsigned char)(1 + rnd() % 255) : 0;
    mat[1] = (rnd() & 1) ? 4 : rnd() % 6;  // the paint type
    mat[2] = (rnd() & 1) ? (u32)fresh(4) : 0;  // texture
    ((float*)mat)[3] = fs(-0.01, 0.01, 50);   // z bias
    for (int k = 0; k < 4; ++k) ((float*)mat)[13 + k] = fs(0, 1, 100);
    mp[5] = (u32)mat;
    if (rnd() % 3 == 0) {
        u32* paint = fresh(8);
        paint[0] = (u32)g_paint_vft;
        mp[6] = (u32)paint;
    } else {
        mp[6] = 0;
    }
    // projectors reaching the object
    obj[0x128 / 4] = 0;
    if (projectors && rnd() % 4) {
        float t[3][3];
        for (int k = 0; k < 3; ++k) memcpy(t[k], (void*)verts[idx[k]], 12);
        u32* head = nullptr;
        for (int n = 1 + (int)(rnd() % 3); n > 0; --n) {
            u32* l = fresh(8);
            l[0] = (u32)head, l[1] = (u32)new_projector(t);
            head = l;
        }
        obj[0x128 / 4] = (u32)head;
    }
    u32* op = fresh(0x1c);
    op[3] = (u32)obj, op[4] = (u32)mp, op[5] = (rnd() & 1) ? (u32)fresh(12) : 0;
    // texture layers
    u32* head = nullptr;
    for (int n = (int)(rnd() % 4) - (int)(rnd() % 2); n > 0; --n) {
        u32* l = fresh(0x48);
        l[0] = (u32)head;
        float* f = (float*)l;
        for (int k = 5; k < 18; ++k) f[k] = fs(-0.5, 1.5, 100);
        head = l;
    }
    op[6] = (u32)head;
    s.objpoly = op, s.object = obj, s.mesh_poly = mp, s.material = mat;
}

// A corner for the projector clipper: w, u, v around [0, 1].
static CcPolyVertexClipD* new_clip_vertex() {
    CcPolyVertexClipD* v = (CcPolyVertexClipD*)fresh(sizeof(CcPolyVertexClipD));
    float* f = (float*)v;
    for (int k = 0; k < 3; ++k) f[k] = fs(-50, 50, 200);
    v->gt.gouraud = rnd() & 1, v->gt.alpha = rnd() & 1, v->gt.has_uv = (rnd() % 4) != 0;
    v->gt.rhw_valid = rnd() & 1, v->gt.projected = (rnd() % 4) == 0;
    const u32 r = rnd() % 10;
    const float lo = r < 7 ? -0.6f : 0.0f, hi = r < 7 ? 1.6f : 1.0f;
    v->gt.u = fs(lo, hi, 100), v->gt.v = fs(lo, hi, 100);
    const float w = fs(lo, hi, 100);
    memcpy(&v->extra, &w, 4);
    if (rnd() % 20 == 0) v->gt.u = (rnd() & 1) ? 1.0f : 0.0f;
    return v;
}
// A projector (or texture-layer) polygon with its corners in camera space
// and projector space (u, v around [-1, 1] or [0, 1], w around [0, 1]).
static u32* new_poly(u32 size, bool layer) {
    u32* p = fresh(size);
    float* f = (float*)p;
    for (int k = 0; k < 3; ++k) {
        f[4 + 3 * k] = clip_test::gen_z();
        const float zz = f[4 + 3 * k] > 0 ? f[4 + 3 * k] : 1.0f;
        f[2 + 3 * k] = fs(-zz, zz, 200), f[3 + 3 * k] = fs(-zz, zz, 200);
        const float lo = layer ? -0.5f : -1.5f, hi = 1.5f;
        f[11 + 3 * k] = fs(lo, hi, 100), f[12 + 3 * k] = fs(lo, hi, 100), f[13 + 3 * k] = fs(-0.3, 1.3, 100);
    }
    f[20] = fs(0, 2, 50);
    if (layer)
        for (int k = 0; k < 4; ++k) f[22 + k] = fs(0, 1.2, 100);
    return p;
}

// ---- one run -----------------------------------------------------------------------

static int g_v;
// A pooled polygon of DLL v (operator new and constructor).
static u32* pooled(bool layer) {
    void* const m = ((void*(__cdecl*)(unsigned))g_fn[g_v][layer ? TP_NEW : PP_NEW])(layer ? 0x68 : 0x54);
    call_thiscall(g_fn[g_v][layer ? TP_CTOR : PP_CTOR], m, nullptr, 0, nullptr);
    return (u32*)m;
}
// A polygon's list of layers (owner set or not, references -1 to 2).
static u32* new_layers(u32* op, int n, u32** pick) {
    u32* prev = nullptr;
    u32* first = nullptr;
    for (int i = 0; i < n; ++i) {
        u32* l = fresh(0x48);
        l[0] = 0, l[1] = (u32)prev, l[2] = (rnd() % 6) ? (u32)op : 0, l[3] = (u32)((int)(rnd() % 4) - 1);
        if (prev) prev[0] = (u32)l;
        else first = l;
        if (pick && (i == 0 || rnd() % (i + 1) == 0)) *pick = l;
        prev = l;
    }
    if (op) op[6] = (u32)first;
    return first;
}

static int objpoly_run(int v, int op, u32* out, unsigned short cw) {
    arena_reset();
    reset_pools();
    g_arena_on = true;
    g_v = v;
    g_nlog = 0;
    g_mode = SINK_CLIP;
    set_cw(0x027f);
    clip_test::gen_camera();
    g_case_lo = g_arena + g_arena_used;
    void* self = nullptr;
    u32 a[5] = {0, 0, 0, 0, 0};
    int na = 0;
    bool ret_val = false, ret_bool = false, cdecl_call = false;
    switch (op) {
    case OV_CTOR: self = fresh(0x1c), a[0] = rnd(), na = 1, ret_val = true; break;
    case OV_DTOR: self = new_objvertex(0); break;
    case OV_ASSIGN: self = fresh(0x1c), a[0] = (u32)fresh(0x1c), na = 1, ret_val = true; break;
    case OV_OOW: self = new_objvertex(0), a[0] = (u32)new_camera(), na = 1; break;
    case OV_PREP: {
        const int nv = 4;
        u32* mesh = fresh(0x130);
        u32* mv = fresh(4 * nv);
        for (int i = 0; i < nv; ++i) {
            u32* m = fresh(0x18);
            m[4] = (rnd() % 4) ? (u32)fresh(12) : 0;
            m[5] = (rnd() % 3) ? (u32)fresh(12) : 0;
            mv[i] = (u32)m;
        }
        mesh[0x128 / 4] = (u32)mv;
        u32* obj = fresh(0x170);
        obj[0x118 / 4] = (u32)mesh;
        u32* vx = new_objvertex((int)(rnd() % nv));
        if (rnd() % 4 == 0) vx[6] = 0;
        self = vx, a[0] = (u32)new_camera(), a[1] = (u32)obj, na = 2;
        break;
    }
    case OP_CTOR: self = fresh(0x1c), a[0] = (u32)fresh(0x20), na = 1, ret_val = true; break;
    case OP_COPY: case OP_ASSIGN: self = fresh(0x1c), a[0] = (u32)fresh(0x1c), na = 1, ret_val = true; break;
    case OP_DTOR: {
        u32* p = fresh(0x1c);
        p[5] = (rnd() & 1) ? (u32)fresh(12) : 0;
        new_layers(p, (int)(rnd() % 5), nullptr);
        self = p;
        break;
    }
    case OP_MESHTYPE: case OP_PORTALTYPE: case OP_PORTALROOM: case OP_VISIBLE: case OP_MESHPOLY: case OP_OWNER: {
        u32* mesh = fresh(0x130);
        unsigned char* mb = (unsigned char*)mesh;
        mb[0x109] = (rnd() & 1) ? (unsigned char)rnd() : 0, mb[0x10a] = (rnd() & 1) ? (unsigned char)rnd() : 0;
        u32* obj = fresh(0x170);
        obj[0x118 / 4] = (u32)mesh;
        u32* p = fresh(0x1c);
        p[3] = (u32)obj;
        self = p, ret_val = op != OP_VISIBLE, ret_bool = op == OP_VISIBLE;
        break;
    }
    case OP_SHAPE: case OP_RENDER: case OP_POSTSORT: {
        Scene s;
        build(s, op != OP_SHAPE);
        g_mode = op == OP_SHAPE ? SINK_SHAPE : SINK_RENDER;
        self = s.objpoly;
        if (op == OP_POSTSORT) a[0] = (u32)s.cam + 0xf8, na = 1;
        else a[0] = (u32)s.cam, a[1] = (rnd() & 1) ? 0 : rnd() % 3, na = op == OP_SHAPE ? 1 : 2;
        break;
    }
    case PP_NEW: case TP_NEW: case PP_DELETE: case TP_DELETE: {
        const bool layer = op == TP_NEW || op == TP_DELETE;
        u32* live[4];
        const int n = (int)(rnd() % 5);
        for (int i = 0; i < n; ++i) live[i] = pooled(layer);
        cdecl_call = true;
        if (op == PP_NEW || op == TP_NEW) a[0] = layer ? 0x68 : 0x54, ret_val = true;
        else a[0] = n ? (u32)live[(rnd() & 1) ? n - 1 : rnd() % n] : (u32)fresh(0x68);
        break;
    }
    case PP_CTOR: self = fresh(0x54), ret_val = true; break;
    case TP_CTOR: self = fresh(0x68), ret_val = true; break;
    case PP_COPY: case PP_ASSIGN: self = fresh(0x54), a[0] = (u32)fresh(0x54), na = 1, ret_val = true; break;
    case TP_COPY: case TP_ASSIGN: self = fresh(0x68), a[0] = (u32)fresh(0x68), na = 1, ret_val = true; break;
    case PP_DTOR: case TP_DTOR: self = fresh(0x68); break;
    case PP_DELALL: {
        // a list of both kinds out of the pools, or none
        u32* head = nullptr;
        for (int n = (int)(rnd() % 5); n > 0; --n) {
            u32* p = pooled(rnd() & 1);
            p[1] = (u32)head;
            head = p;
        }
        self = head;
        break;
    }
    case PP_ADDREND: {
        u32* q = fresh(0x54);
        u32* pr = fresh(0xd0);
        pr[0x4c / 4] = (rnd() & 1) ? (u32)fresh(0x54) : 0;
        for (int n = (int)(rnd() % 3); n > 0; --n) pooled(rnd() & 1);
        self = q, a[0] = (u32)pr, na = 1;
        break;
    }
    case TP_ADDLIST: self = fresh(0x68), a[0] = (u32)fresh(0x30), na = 1; break;
    case PP_CLIPPOLY: case PP_CLIPLINE: {
        CcCamera* const cam = new_camera();
        CcPolyVertexClipD* t[3];
        for (int k = 0; k < 3; ++k) t[k] = new_clip_vertex();
        const u32 s = rnd() % 10;
        const int stage = s < 6 ? 0 : s < 9 ? (int)(rnd() % 6) : (int)(rnd() % 4) - 1 + (int)(rnd() & 1) * 7;
        self = fresh(0x54);
        if (op == PP_CLIPPOLY) a[0] = (u32)cam, a[1] = (u32)t[0], a[2] = (u32)t[1], a[3] = (u32)t[2], a[4] = (u32)stage, na = 5;
        else a[0] = (u32)t[0], a[1] = (u32)t[1], a[2] = (u32)fresh(0x58), a[3] = (u32)stage, na = 4;
        break;
    }
    case PP_RENDER: {
        CcCamera* const cam = new_camera();
        float* col = (float*)fresh(12);
        for (int k = 0; k < 3; ++k) col[k] = fs(0, 1.2, 60);
        self = new_poly(0x54, false), a[0] = (u32)cam, a[1] = (u32)col, na = 2;
        break;
    }
    case TP_RENDER: {
        CcCamera* const cam = new_camera();
        u32* p = new_poly(0x68, true);
        p[0x54 / 4] = (u32)fresh(4);
        self = p, a[0] = (u32)cam, na = 1;
        break;
    }
    case C_LAYERS: {  // step 4.5.7.2: the list's layer polygons, the room's and world's projectors' polygons
        CcCamera* const cam = new_camera();
        u32* const list = fresh(0x28);
        u32* head = nullptr;
        for (int n = (int)(rnd() % 4); n > 0; --n) {
            u32* const p = pooled(true);
            const u32* const src = new_poly(0x68, true);
            memcpy(p + 2, src + 2, 0x68 - 8);
            p[0x54 / 4] = (u32)fresh(4);
            p[1] = (u32)head;
            head = p;
        }
        list[8] = (u32)head;
        u32* const world = fresh(0x80);
        u32* const room = rnd() % 3 ? fresh(0x60) : world;
        room[0x2c / 4] = world[0x2c / 4] = (u32)world;
        u32* const rooms[2] = {room, world};
        for (int ri = 0; ri < 2; ++ri) {
            u32* const r = rooms[ri];
            if (ri == 1 && room == world) break;
            u32* prs = nullptr;
            for (int n = (int)(rnd() % 4); n > 0; --n) {
                u32* const pr = fresh(0xd0);
                u32* polys = nullptr;
                for (int m = (int)(rnd() % 4); m > 0; --m) {
                    u32* const p = pooled(false);
                    const u32* const src = new_poly(0x54, false);
                    memcpy(p + 2, src + 2, 0x54 - 8);
                    p[1] = (u32)polys;
                    polys = p;
                }
                pr[0x4c / 4] = (u32)polys;
                u32* const mat = fresh(0x48);
                for (int k = 0; k < 3; ++k) ((float*)mat)[0x38 / 4 + k] = fs(0, 1.2, 60);
                pr[0x68 / 4] = (u32)mat;
                pr[0] = (u32)prs;
                prs = pr;
            }
            r[0x34 / 4] = (u32)prs;
        }
        ((u32*)cam)[0xf4 / 4] = (u32)room;
        self = cam, a[0] = (u32)list, na = 1;
        break;
    }
    case TL_CTOR: {
        u32* p = fresh(0x1c);
        p[6] = (rnd() & 1) ? (u32)fresh(0x48) : 0;
        self = fresh(0x48), a[0] = (u32)p, na = 1, ret_val = true;
        break;
    }
    case TL_DTOR: case TL_ADDREF: self = fresh(0x48); break;
    case TL_ASSIGN: self = fresh(0x48), a[0] = (u32)fresh(0x48), na = 1, ret_val = true; break;
    case TL_ATTEMPT: case TL_RELEASE: {
        u32* p = fresh(0x1c);
        u32* pick = nullptr;
        new_layers(p, 1 + (int)(rnd() % 4), &pick);
        self = pick;
        break;
    }
    case TR_CTOR: self = fresh(8), ret_val = true; break;
    case TR_ASSIGN: self = fresh(8), a[0] = (u32)fresh(8), na = 1, ret_val = true; break;
    case TR_DTOR: {
        u32* head = nullptr;
        for (int n = (int)(rnd() % 5); n > 0; --n) {
            u32* r = fresh(8);
            r[0] = (u32)head;
            head = r;
        }
        u32* r = fresh(8);
        r[0] = (u32)head;
        self = r;
        break;
    }
    default: break;
    }
    g_case_hi = g_arena + g_arena_used;
    set_cw(cw);
    srt_test::paint_stack();
    const u32 sink_before = g_cov[0];
    u32 ret;
    if (cdecl_call) ret = ((u32(__cdecl*)(u32))g_fn[v][op])(a[0]);
    else ret = call_thiscall(g_fn[v][op], self, a, na, nullptr);
    const bool leak = fpu_tags() != 0xffff;
    if (leak) fpu_reset(cw);
    if (ret_bool) ret &= 0xff;
    if (!ret_val && !ret_bool) ret = 0;
    if (g_cov[0] != sink_before) ++g_cov[5];
    g_cov[2] += g_counters[v][0], g_cov[3] += g_counters[v][3];
    g_arena_on = false;
    int k = 0;
    const u32* w = (const u32*)g_arena;
    for (u32 i = 0; i < g_arena_used / 4; ++i) out[k++] = token(w[i]);
    const u32* q = (const u32*)(g_pool[v] + kProjOff);
    for (u32 i = 0; i < kSlotsCompared * 0x54 / 4; ++i) out[k++] = token(q[i]);
    q = (const u32*)(g_pool[v] + kTexOff);
    for (u32 i = 0; i < kSlotsCompared * 0x68 / 4; ++i) out[k++] = token(q[i]);
    for (int i = 0; i < 6; ++i) out[k++] = g_counters[v][i];
    for (int i = 0; i < 2; ++i) out[k++] = token((u32)g_next[v][i]);
    out[k++] = (u32)g_ndel;
    for (int i = 0; i < g_ndel; ++i) out[k++] = g_dels[i];
    out[k++] = token(ret);
    out[k++] = leak;
    out[k++] = (u32)g_nlog;
    for (int i = 0; i < g_nlog; ++i) out[k++] = g_log[i];
    return k;
}

static int run_objpolys(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < OBJPOLY_COUNT; ++op) {
        g_fn[0][op] = GetProcAddress(orig, kObjPolyOps[op].name);
        g_fn[1][op] = GetProcAddress(ours, kObjPolyOps[op].name);
        if (!g_fn[0][op] || !g_fn[1][op]) {
            printf("%-42s missing export\n", kObjPolyOps[op].label);
            return 1;
        }
        if (g_fn[0][op] != g_fn[1][op] && (!filter || filter_hit(kObjPolyOps[op].label, filter))) any = true;
    }
    if (!any) return 0;
    for (int d = 0; d < 2; ++d)
        for (int c = 0; c < kVft; ++c) g_vft[d][c] = (u32)GetProcAddress(d ? ours : orig, kObjPolyVft[c]);
    {
        void (Sink::*p)(CcPolyVertex*, CcPolyVertex*, CcPolyVertex*, int) = &Sink::process;
        memcpy(&g_sink_vft[0], &p, 4);
        void (Device::*o)() = &Device::other;
        void (Device::*b)(void*, int, int) = &Device::begin;
        void (Device::*e)() = &Device::end;
        for (u32& s : g_device_vft) memcpy(&s, &o, 4);
        memcpy(&g_device_vft[16], &b, 4);
        memcpy(&g_device_vft[17], &e, 4);
        void (Paint::*p0)(CcPolyVertex&, CcPolyVertex&, CcPolyVertex&) = &Paint::paint;
        void (Paint::*p1)(CcPolyVertex&, CcPolyVertex&, CcPolyVertex&) = &Paint::paint_a;
        int (Paint::*p2)() = &Paint::type;
        memcpy(&g_paint_vft[0], &p0, 4);
        memcpy(&g_paint_vft[1], &p1, 4);
        memcpy(&g_paint_vft[2], &p2, 4);
    }
    if (!find_pools(orig, ours)) return 1;
    if (!hook_heap(orig, ours)) {  // also fills the arena with its pattern
        printf("%-42s imports not found: skipped\n", "CcObjPolygon");
        return 1;
    }
    int failures = 0;
    for (int op = 0; op < OBJPOLY_COUNT; ++op) {
        if (filter && !filter_hit(kObjPolyOps[op].label, filter)) continue;
        if (g_fn[0][op] == g_fn[1][op]) continue;
        printf("%-42s ", kObjPolyOps[op].label);
        fflush(nullptr);
        Stat sd = {};
        int shown = 0;
        for (u32& c : g_cov) c = 0;
        const bool big = op == OV_OOW || op == OP_RENDER || op == OP_POSTSORT || op == OP_SHAPE || op == PP_CLIPPOLY ||
                         op == PP_CLIPLINE || op == PP_RENDER || op == TP_RENDER || op == C_LAYERS;
        const int n = big ? iterations : iterations / 10;
        for (int it = 0; it < n; ++it) {
            static u32 wa[1 << 17], wb[1 << 17];
            const u64 seed = 0x0b1au ^ cw ^ ((u64)op << 36) ^ ((u64)it << 12);
            g_rng = seed;
            int na = 0;
            if (!guard_orig([&] { na = objpoly_run(0, op, wa, cw); })) continue;
            u32 keep[6];
            memcpy(keep, g_cov, sizeof keep);
            g_rng = seed;
            int nb = 0;
            guard_ours([&] { nb = objpoly_run(1, op, wb, cw); });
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
        reset_pools();
        const bool ok = sd.exact == sd.n;
        if (!ok) ++failures;
        printf("%8u %12s %22s %22s  (%u cases reached the sink, %u triangles, %u stack corners; %u projector, %u layer "
               "polygons; %u paints)\n",
               sd.n, ok ? "exact" : "DIFF", "(arena, pools)", "", g_cov[5], g_cov[0], g_cov[1], g_cov[2], g_cov[3], g_cov[4]);
        fflush(nullptr);
    }
    return failures;
}

}  // namespace objpoly_test
using objpoly_test::run_objpolys;
