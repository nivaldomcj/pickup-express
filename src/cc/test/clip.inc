// Included by ccdiff.cpp after rooms.inc. The clipping chain (docs/port/cc-replacement.md,
// "Step 4.5.1"): CcPolyVertex, CcPolyProcess, CcDistClip, CcClippingRect,
// CcScreenClip, CcClipWnd, CcPolyCounter, CcRectBuilder, and the leftovers
// CcCameraStat, CcCallback, PhPhysEntity::operator=, in the mesh test's arena.
//
// Each case puts a camera (near, far, focal length, centre, now and then a
// special value), a window, triangles and the objects in the arena; the chain
// objects come from the constructors of the DLL under test. The chain ends in
// the test's sink, which records every triangle that reaches it (the stage
// number and the device vertices' fields the device reads: flags, screen
// position, z, rhw, colour, and the rhw-scaled set and uv when their flags
// say so; clipped corners leave the others unset), and a discard process may
// reject triangles first (the test's, a pure function, or a CcClippingRect).
// Triangles cross the planes and the window edges, lie on them, are all in or
// all out, degenerate, with NaN and infinities now and then. Compared: the
// used arena (vftables as tokens), the deletes, the result, the sink's and
// the callback's records.

#include "../clip.h"

namespace clip_test {

#define CLIP_OPS(X)                                                                                                     \
    X(PP_CTOR, "CcPolyProcess::CcPolyProcess", "??0CcPolyProcess@@QAE@XZ")                                              \
    X(PP_COPY, "CcPolyProcess::CcPolyProcess(const&)", "??0CcPolyProcess@@QAE@ABV0@@Z")                                 \
    X(PP_ASSIGN, "CcPolyProcess::operator=", "??4CcPolyProcess@@QAEAAV0@ABV0@@Z")                                       \
    X(PP_DISCARD, "CcPolyProcess::DiscardPoly", "?DiscardPoly@CcPolyProcess@@UAE_NAAVCcPolyVertex@@00@Z")               \
    X(PV_CTOR, "CcPolyVertex::CcPolyVertex", "??0CcPolyVertex@@QAE@XZ")                                                 \
    X(PV_ASSIGN, "CcPolyVertex::operator=", "??4CcPolyVertex@@QAEAAV0@ABV0@@Z")                                         \
    X(PV_FROMOBJ, "CcPolyVertex::operator=(CcObjVertex*)", "??4CcPolyVertex@@QAEXPAVCcObjVertex@@@Z")                   \
    X(PV_PROJECT, "CcPolyVertex::Project", "?Project@CcPolyVertex@@QAEXPAVCcCamera@@@Z")                                \
    X(PD_CTOR, "CcPolyVertexClipD::CcPolyVertexClipD", "??0CcPolyVertexClipD@@QAE@XZ")                                  \
    X(PD_ASSIGN, "CcPolyVertexClipD::operator=", "??4CcPolyVertexClipD@@QAEAAV0@ABV0@@Z")                               \
    X(DC_CTOR, "CcDistClip::CcDistClip", "??0CcDistClip@@QAE@PAVCcCamera@@@Z")                                          \
    X(DC_COPY, "CcDistClip::CcDistClip(const&)", "??0CcDistClip@@QAE@ABV0@@Z")                                          \
    X(DC_ASSIGN, "CcDistClip::operator=", "??4CcDistClip@@QAEAAV0@ABV0@@Z")                                             \
    X(DC_DISCARD, "CcDistClip::DiscardPoly", "?DiscardPoly@CcDistClip@@UAE_NAAVCcPolyVertex@@00@Z")                     \
    X(DC_PROCESS, "CcDistClip::ProcessPoly", "?ProcessPoly@CcDistClip@@UAEXAAVCcPolyVertex@@00H@Z")                     \
    X(DC_CLIPLINE, "CcDistClip::ClipLine", "?ClipLine@CcDistClip@@IAEXAAVCcPolyVertex@@00H@Z")                          \
    X(SC_CTOR, "CcScreenClip::CcScreenClip", "??0CcScreenClip@@QAE@XZ")                                                 \
    X(SC_COPY, "CcScreenClip::CcScreenClip(const&)", "??0CcScreenClip@@QAE@ABV0@@Z")                                    \
    X(SC_ASSIGN, "CcScreenClip::operator=", "??4CcScreenClip@@QAEAAV0@ABV0@@Z")                                         \
    X(CW_ASSIGN, "CcClipWnd::operator=", "??4CcClipWnd@@QAEAAV0@ABV0@@Z")                                               \
    X(CR_CTOR, "CcClippingRect::CcClippingRect", "??0CcClippingRect@@QAE@PAVCcCamera@@@Z")                              \
    X(CR_COPY, "CcClippingRect::CcClippingRect(const&)", "??0CcClippingRect@@QAE@ABV0@@Z")                              \
    X(CR_ASSIGN, "CcClippingRect::operator=", "??4CcClippingRect@@QAEAAV0@ABV0@@Z")                                     \
    X(CR_SETRECT, "CcClippingRect::SetRect", "?SetRect@CcClippingRect@@QAEXPAVCcClipWnd@@@Z")                           \
    X(CR_ISOBJ, "CcClippingRect::IsObjectVisible", "?IsObjectVisible@CcClippingRect@@UAE_NAAVCcCoord3d@@M@Z")           \
    X(CR_ISPOINT, "CcClippingRect::IsPointVisible", "?IsPointVisible@CcClippingRect@@UAE_NAAVCcCoord3d@@@Z")            \
    X(CR_PLANES, "CcClippingRect::CopyPlaneClippingTo", "?CopyPlaneClippingTo@CcClippingRect@@UAEXPAVCcClippingShape@@@Z") \
    X(CR_DISCARD, "CcClippingRect::DiscardPoly", "?DiscardPoly@CcClippingRect@@UAE_NAAVCcPolyVertex@@00@Z")             \
    X(CR_PROCESS, "CcClippingRect::ProcessPoly", "?ProcessPoly@CcClippingRect@@UAEXAAVCcPolyVertex@@00H@Z")             \
    X(CR_CLIPLINE, "CcClippingRect::ClipLine", "?ClipLine@CcClippingRect@@IAEXAAVCcPolyVertex@@00H@Z")                  \
    X(PC_CTOR, "CcPolyCounter::CcPolyCounter", "??0CcPolyCounter@@QAE@XZ")                                              \
    X(PC_COPY, "CcPolyCounter::CcPolyCounter(const&)", "??0CcPolyCounter@@QAE@ABV0@@Z")                                 \
    X(PC_ASSIGN, "CcPolyCounter::operator=", "??4CcPolyCounter@@QAEAAV0@ABV0@@Z")                                       \
    X(PC_PROCESS, "CcPolyCounter::ProcessPoly", "?ProcessPoly@CcPolyCounter@@UAEXAAVCcPolyVertex@@00H@Z")               \
    X(RB_CTOR, "CcRectBuilder::CcRectBuilder", "??0CcRectBuilder@@QAE@PAVCcCamera@@@Z")                                 \
    X(RB_COPY, "CcRectBuilder::CcRectBuilder(const&)", "??0CcRectBuilder@@QAE@ABV0@@Z")                                 \
    X(RB_ASSIGN, "CcRectBuilder::operator=", "??4CcRectBuilder@@QAEAAV0@ABV0@@Z")                                       \
    X(RB_DTOR, "CcRectBuilder::~CcRectBuilder", "??1CcRectBuilder@@QAE@XZ")                                             \
    X(RB_PROCESS, "CcRectBuilder::ProcessPoly", "?ProcessPoly@CcRectBuilder@@UAEXAAVCcPolyVertex@@00H@Z")               \
    X(RB_FINNISH, "CcRectBuilder::Finnish", "?Finnish@CcRectBuilder@@QAEXXZ")                                           \
    X(CS_ASSIGN, "CcCameraStat::operator=", "??4CcCameraStat@@QAEAAV0@ABV0@@Z")                                         \
    X(PE_ASSIGN, "PhPhysEntity::operator=", "??4PhPhysEntity@@QAEAAV0@ABV0@@Z")                                         \
    X(CB_CTOR, "CcCallback::CcCallback", "??0CcCallback@@QAE@XZ")                                                       \
    X(CB_COPY, "CcCallback::CcCallback(const&)", "??0CcCallback@@QAE@ABV0@@Z")                                          \
    X(CB_ASSIGN, "CcCallback::operator=", "??4CcCallback@@QAEAAV0@ABV0@@Z")                                             \
    X(CB_PRINTF, "CcCallback::Callbackf", "?Callbackf@CcCallback@@QAAXMPADZZ")
enum ClipOpId {
#define CLIP_ID(id, label, name) id,
    CLIP_OPS(CLIP_ID)
#undef CLIP_ID
        CLIP_COUNT
};
static const struct {
    const char* label;
    const char* name;
} kClipOps[CLIP_COUNT] = {
#define CLIP_DEF(id, label, name) {label, name},
    CLIP_OPS(CLIP_DEF)
#undef CLIP_DEF
};
static const void* g_fn[2][CLIP_COUNT];

static const int kVft = 7;
static const char* const kClipVft[kVft] = {"??_7CcPolyProcess@@6B@",  "??_7CcDistClip@@6B@",    "??_7CcScreenClip@@6B@",
                                           "??_7CcClippingRect@@6B@", "??_7CcPolyCounter@@6B@", "??_7CcRectBuilder@@6B@",
                                           "??_7CcCallback@@6B@"};
static u32 g_vft[2][kVft];

// ---- the sink, the discard process and the callback --------------------------------

static const int kMaxLog = 1 << 14;
static u32 g_log[kMaxLog];
static unsigned short g_label[kMaxLog];  // triangle << 8 | corner << 5 | field (mismatch reports)
static int g_nlog, g_tri, g_corner, g_field;
static bool g_log_xyz;  // the camera-space position is set (the sink follows CcDistClip)
static u32 g_cov[6];
static u32 g_arena_words, g_case_words[2];
static int g_log_at;  // where the sink's records start in the run's words  // the last run's arena size; where its triangle started and ended    // sink calls; clipped (a corner from a cut); discards that said yes; callbacks

static void log_word(u32 w) {
    if (g_nlog < kMaxLog) g_label[g_nlog] = (unsigned short)(g_tri << 8 | g_corner << 5 | g_field), g_log[g_nlog++] = w;
    ++g_field;
}
// per corner: 0 cut, then (log_vertex) 0 flags, 1 rhw_valid, 2 sx, 3 sy, 4 z, 5 rhw, 6-9 rgba, then the optional ones
static const char* const kFieldName[] = {"flags", "rhw_valid", "sx", "sy", "z", "rhw", "r", "g", "b", "a"};
static void log_vertex(const CcPolyVertex* v) {
    const GtVertex& g = v->gt;
    g_field = 0;
    log_word((u32)g.gouraud | (u32)g.alpha << 8 | (u32)g.has_uv << 16 | (u32)g.projected << 24);
    log_word(g.rhw_valid);
    const float* const always[] = {&g.sx, &g.sy, &g.z, &g.rhw, &g.r, &g.g, &g.b, &g.a};
    for (const float* f : always) log_word(bits_of(*f));
    if (g.projected) log_word(bits_of(g.rw)), log_word(bits_of(g.gw)), log_word(bits_of(g.bw)), log_word(bits_of(g.aw));
    if (g.has_uv) log_word(bits_of(g.u)), log_word(bits_of(g.v));
    if (g.has_uv && g.projected) log_word(bits_of(g.uw)), log_word(bits_of(g.vw));
    if (g_log_xyz) log_word(bits_of(v->x)), log_word(bits_of(v->y)), log_word(bits_of(v->z));
}
static unsigned char* g_case_lo;  // the case's vertices: anything else is a cut
static unsigned char* g_case_hi;

struct Sink {
    void process(CcPolyVertex* a, CcPolyVertex* b, CcPolyVertex* c, int stage);
    bool discard(CcPolyVertex* a, CcPolyVertex* b, CcPolyVertex* c);
    bool discard_cam(CcPolyVertex* a, CcPolyVertex* b, CcPolyVertex* c);
    void report(float f, char* s);
};
void Sink::process(CcPolyVertex* a, CcPolyVertex* b, CcPolyVertex* c, int stage) {
    ++g_cov[0];
    ++g_tri, g_corner = 0, g_field = 0;
    log_word(0x5a5a0000u | (u32)stage);
    CcPolyVertex* const v[3] = {a, b, c};
    for (CcPolyVertex* p : v) {
        ++g_corner;
        const bool cut = (unsigned char*)p < g_case_lo || (unsigned char*)p >= g_case_hi;
        if (cut) ++g_cov[1];
        log_word(cut);
        log_vertex(p);
    }
}
// Pure (no record; the original's CcDistClip asks it once or twice more
// with stack garbage), and only of fields the stage keeps set: screen values
// behind a rectangle or a shape (their cuts leave the camera-space position
// unset), camera-space ones behind CcDistClip (its cuts are projected later).
bool Sink::discard(CcPolyVertex* a, CcPolyVertex* b, CcPolyVertex* c) {
    const u32 h = bits_of(a->gt.sx) * 3 + bits_of(b->gt.sy) * 5 + bits_of(c->gt.sy) * 7 + bits_of(c->gt.sx);
    return (h >> 7) % 11 == 0;
}
bool Sink::discard_cam(CcPolyVertex* a, CcPolyVertex* b, CcPolyVertex* c) {
    const u32 h = bits_of(a->x) * 3 + bits_of(b->z) * 5 + bits_of(c->y) * 7 + bits_of(c->x);
    return (h >> 7) % 11 == 0;
}
void Sink::report(float f, char* s) {
    ++g_cov[3];
    log_word(0xcb000000u);
    log_word(bits_of(f));
    for (; *s; ++s) log_word((unsigned char)*s);
}
static u32 g_sink_vft[2], g_sink_cam_vft[2];
static u32 g_cb_vft[1];

// ---- inputs --------------------------------------------------------------------

struct ClipCase {
    float near, far, focal, cx, cy;
    CcClipWnd wnd;
};
static ClipCase g_cc;

static u32* fresh(u32 size) {
    u32* p = (u32*)arena_alloc(size);
    for (u32 k = 0; k < size / 4; ++k) p[k] = rnd();
    return p;
}
static float maybe_special(float v, u32 odds) { return (rnd() % odds == 0) ? special() : v; }

static void gen_camera() {
    ClipCase& c = g_cc;
    c.near = (rnd() & 1) ? uniform(0.05, 2) : 1.0f;
    c.far = uniform(20, 1500);
    c.focal = uniform(150, 900);
    c.cx = uniform(100, 500);
    c.cy = uniform(80, 400);
    const float w = uniform(50, 640), h = uniform(40, 480);
    c.wnd.x0 = c.cx - w * uniform(0.1, 0.9);
    c.wnd.x1 = c.wnd.x0 + w;
    c.wnd.y0 = c.cy - h * uniform(0.1, 0.9);
    c.wnd.y1 = c.wnd.y0 + h;
    if (rnd() % 40 == 0) c.wnd.x1 = c.wnd.x0 - 1;  // inverted
    if (rnd() % 60 == 0) c.near = special();
    if (rnd() % 60 == 0) c.far = special();
    if (rnd() % 80 == 0) c.focal = special();
}
static CcCamera* new_camera() {
    u32* p = fresh(0x9e4);
    const ClipCase& c = g_cc;
    float* f = (float*)p;
    f[0x900 / 4] = c.focal;
    f[0x908 / 4] = (rnd() % 8) ? c.focal / c.near : uniform(1, 1000);
    f[0x928 / 4] = c.near;
    f[0x92c / 4] = c.far;
    f[0x934 / 4] = c.cx;
    f[0x938 / 4] = c.cy;
    return (CcCamera*)p;
}
static CcClipWnd* new_wnd() {
    CcClipWnd* w = (CcClipWnd*)fresh(sizeof(CcClipWnd));
    memcpy((void*)w, &g_cc.wnd, sizeof(CcClipWnd));
    return w;
}

// A camera-space z around the planes: in, beyond far, before near, on one.
static float gen_z() {
    const ClipCase& c = g_cc;
    const u32 r = rnd() % 100;
    if (r < 55) return uniform(c.near, c.far);
    if (r < 70) return uniform(c.far, c.far * 1.6);
    if (r < 85) return uniform(-2, c.near);
    if (r < 90) return c.near;
    if (r < 95) return c.far;
    return maybe_special(uniform(-1e4, 1e4), 4);
}
// A screen coordinate around [lo, hi], on an edge now and then.
static float gen_screen(float lo, float hi) {
    const u32 r = rnd() % 100;
    const float span = hi - lo;
    if (r < 60) return uniform(lo, hi);
    if (r < 90) return uniform(lo - span * 0.8, hi + span * 0.8);
    if (r < 94) return lo;
    if (r < 98) return hi;
    return maybe_special(uniform(-1e5, 1e5), 3);
}
// project: 0 not projected (what CcDistClip gets), 1 projected (what the
// rectangle gets), 2 either.
static CcPolyVertex* new_vertex(int project) {
    CcPolyVertex* v = (CcPolyVertex*)fresh(sizeof(CcPolyVertexClipD));
    GtVertex& g = v->gt;
    v->z = gen_z();
    const float zz = v->z > 0 ? v->z : 1.0f;
    const float spread = g_cc.focal > 0 ? (float)(g_cc.wnd.x1 - g_cc.wnd.x0) / g_cc.focal : 1.0f;
    v->x = maybe_special(uniform(-zz * spread, zz * spread), 200);
    v->y = maybe_special(uniform(-zz * spread, zz * spread), 200);
    g.gouraud = rnd() & 1, g.alpha = rnd() & 1, g.has_uv = rnd() & 1;
    g.rhw_valid = (rnd() % 3 == 0);
    g.projected = project == 2 ? (rnd() & 1) : (unsigned char)project;
    float* const col[] = {&g.r, &g.g, &g.b, &g.a, &g.rw, &g.gw, &g.bw, &g.aw, &g.u, &g.v, &g.uw, &g.vw};
    for (float* f : col) *f = maybe_special(uniform(0, 1), 300);
    g.sx = gen_screen(g_cc.wnd.x0, g_cc.wnd.x1);
    g.sy = gen_screen(g_cc.wnd.y0, g_cc.wnd.y1);
    g.z = v->z;
    g.rhw = maybe_special(uniform(0.001, 1), 300);
    return v;
}
static void copy_vertex(CcPolyVertex* d, const CcPolyVertex* s) { memcpy((void*)d, s, sizeof(CcPolyVertex)); }
// Three corners, sometimes sharing positions or coordinates.
// The corners share the material's flags (Gouraud, alpha, uv), as
// CcObjPolygon::Render sets them: a cut between corners with different
// flags would read the other's unset fields.
static void new_triangle(CcPolyVertex** v, int project) {
    for (int k = 0; k < 3; ++k) v[k] = new_vertex(project);
    for (int k = 1; k < 3; ++k)
        v[k]->gt.gouraud = v[0]->gt.gouraud, v[k]->gt.alpha = v[0]->gt.alpha, v[k]->gt.has_uv = v[0]->gt.has_uv;
    const u32 r = rnd() % 20;
    if (r == 0) copy_vertex(v[1], v[0]);  // degenerate
    if (r == 1) v[2]->z = v[1]->z = v[0]->z, v[2]->gt.sx = v[1]->gt.sx;
    if (r == 2) v[2]->gt.sy = v[1]->gt.sy = v[0]->gt.sy;
}

static u32* new_sink() {
    u32* p = fresh(4);
    p[0] = (u32)g_sink_vft;
    return p;
}

static void call0(const void* f, void* self) { call_thiscall(f, self, nullptr, 0, nullptr); }
static u32 call1(const void* f, void* self, u32 a) { return call_thiscall(f, self, &a, 1, nullptr); }

// A CcClippingRect of DLL v with its window and planes.
static u32* new_rect(int v, CcCamera* cam) {
    u32* r = fresh(0x34);
    call1(g_fn[v][CR_CTOR], r, (u32)cam);
    call1(g_fn[v][CR_SETRECT], r, (u32)new_wnd());
    return r;
}
// The discard process for a chain object: none, the test's, or a rectangle
// (screen values: not for CcDistClip, whose cuts are not projected yet).
static u32 pick_discard(int v, CcCamera* cam, bool camera_space = false) {
    const u32 r = rnd() % 8;
    if (r < 4) return 0;
    if (r < 7 || camera_space) {
        u32* p = new_sink();
        if (camera_space) p[0] = (u32)g_sink_cam_vft;
        return (u32)p;
    }
    return (u32)new_rect(v, cam);
}

// ---- one run -------------------------------------------------------------------

static int clip_run(int v, int op, u32* out, unsigned short cw) {
    arena_reset();
    g_arena_on = true;
    g_nlog = 0, g_tri = 0, g_corner = 0, g_field = 0;
    g_log_xyz = false;
    set_cw(0x027f);  // the scene is built at one precision; the call runs at cw
    gen_camera();
    CcCamera* const cam = new_camera();
    g_case_lo = g_arena + g_arena_used;
    CcPolyVertex* t[3];
    void* self = nullptr;
    u32 a[4] = {0, 0, 0, 0};
    int na = 0;
    bool ret_val = false, ret_bool = false, printf_call = false;
    switch (op) {
    case PP_CTOR: case SC_CTOR: case PC_CTOR: case CB_CTOR: self = fresh(0x10), ret_val = true; break;
    case PD_CTOR: case PV_CTOR: self = fresh(0x58), ret_val = true; break;
    case PP_COPY: case PP_ASSIGN: case SC_COPY: case SC_ASSIGN: case CB_COPY: case CB_ASSIGN:
    case DC_COPY: case DC_ASSIGN: case PC_COPY: case PC_ASSIGN: case CW_ASSIGN: case CS_ASSIGN: case PE_ASSIGN:
    case RB_COPY: case RB_ASSIGN:
        self = fresh(0x14), a[0] = (u32)fresh(0x14), na = 1, ret_val = true;
        break;
    case CR_COPY: case CR_ASSIGN: self = fresh(0x34), a[0] = (u32)fresh(0x34), na = 1, ret_val = true; break;
    case PV_ASSIGN: case PD_ASSIGN: self = fresh(0x58), a[0] = (u32)fresh(0x58), na = 1, ret_val = true; break;
    case PV_FROMOBJ: self = fresh(0x58), a[0] = (u32)fresh(0x18), na = 1; break;
    case PV_PROJECT: self = new_vertex(2), a[0] = (u32)cam, na = 1; break;
    case DC_CTOR: case CR_CTOR: self = fresh(0x34), a[0] = (u32)cam, na = 1, ret_val = true; break;
    case RB_CTOR: self = fresh(0x14), a[0] = (rnd() % 8) ? (u32)cam : 0, na = 1, ret_val = true; break;
    case PP_DISCARD: case DC_DISCARD: case CR_DISCARD: {
        u32* s = fresh(0x34);
        s[3] = (u32)cam;
        s[4] = (u32)new_wnd();
        new_triangle(t, 2);
        self = s, a[0] = (u32)t[0], a[1] = (u32)t[1], a[2] = (u32)t[2], na = 3, ret_bool = true;
        break;
    }
    case DC_CLIPLINE: case CR_CLIPLINE: {
        u32* s = fresh(0x34);
        s[3] = (u32)cam;
        s[4] = (u32)new_wnd();
        new_triangle(t, 2);
        if (rnd() & 1) t[0]->gt.projected = t[1]->gt.projected = 1;
        self = s, a[0] = (u32)t[0], a[1] = (u32)t[1], a[2] = (u32)t[2];
        a[3] = op == DC_CLIPLINE ? rnd() % 3 : rnd() % 5, na = 4;
        break;
    }
    case CR_SETRECT: {
        u32* s = fresh(0x34);
        s[3] = (rnd() % 10) ? (u32)cam : 0;
        self = s, a[0] = (u32)new_wnd(), na = 1;
        break;
    }
    case CR_ISOBJ: case CR_ISPOINT: {
        self = new_rect(v, cam);
        float* p = (float*)fresh(12);
        p[2] = gen_z();
        const float zz = p[2] > 0 ? p[2] : 1.0f;
        p[0] = maybe_special(uniform(-zz * 1.5, zz * 1.5), 100);
        p[1] = maybe_special(uniform(-zz * 1.5, zz * 1.5), 100);
        a[0] = (u32)p, a[1] = bits_of(maybe_special(uniform(0, 30), 50)), na = op == CR_ISOBJ ? 2 : 1;
        ret_bool = true;
        break;
    }
    case CR_PLANES: self = new_rect(v, cam), a[0] = (u32)fresh(0x44), na = 1; break;
    case DC_PROCESS: {
        // CcDistClip -> [CcClippingRect ->] sink, or -> CcRectBuilder
        u32* dc = fresh(0x10);
        call1(g_fn[v][DC_CTOR], dc, (u32)cam);
        const u32 r = rnd() % 10;
        u32 next;
        if (r < 4) next = (u32)new_sink(), g_log_xyz = true;
        else if (r < 9) {
            u32* rect = new_rect(v, cam);
            rect[1] = (rnd() % 3) ? (u32)new_sink() : 0;
            if (!rect[1]) {  // a counter in between
                u32* pc = fresh(0x10);
                call0(g_fn[v][PC_CTOR], pc);
                pc[1] = (u32)new_sink();
                rect[1] = (u32)pc;
            }
            rect[2] = pick_discard(v, cam);
            next = (u32)rect;
        } else {
            u32* rb = fresh(0x14);
            call1(g_fn[v][RB_CTOR], rb, (u32)cam);
            next = (u32)rb;
        }
        dc[2] = pick_discard(v, cam, true);
        const u32 s = rnd() % 10;
        const int stage = s < 7 ? 0 : s < 8 ? 1 : s < 9 ? 2 : (int)(rnd() % 3) + 3;
        // without a next the original returns at stage 0 and crashes later
        dc[1] = (stage != 0 || rnd() % 30) ? next : 0;
        new_triangle(t, stage == 2 ? 2 : 0);
        if (stage == 0) {
            // Not both planes: the far cut's second part shares corners the
            // first part projected, and its near cuts then skip Project and
            // reach the device with stack garbage (docs, "Step 4.5.1").
            bool beyond = false;
            for (int k = 0; k < 3; ++k) beyond |= t[k]->z > g_cc.far;
            for (int k = 0; k < 3 && beyond; ++k)
                if (t[k]->z < g_cc.near) t[k]->z = t[k]->gt.z = uniform(g_cc.near, g_cc.far);
        }
        self = dc, a[0] = (u32)t[0], a[1] = (u32)t[1], a[2] = (u32)t[2], a[3] = (u32)stage, na = 4;
        break;
    }
    case CR_PROCESS: case PC_PROCESS: case RB_PROCESS: {
        u32* s;
        if (op == CR_PROCESS) {
            s = new_rect(v, cam);
            s[1] = (u32)new_sink();
            s[2] = pick_discard(v, cam);
        } else if (op == PC_PROCESS) {
            s = fresh(0x10);
            call0(g_fn[v][PC_CTOR], s);
            s[1] = (rnd() % 4) ? (u32)new_sink() : 0;
        } else {
            s = fresh(0x14);
            call1(g_fn[v][RB_CTOR], s, (u32)cam);
        }
        const u32 st = rnd() % 10;
        const int stage = st < 7 ? 0 : (int)(rnd() % 6);
        new_triangle(t, 1);
        self = s, a[0] = (u32)t[0], a[1] = (u32)t[1], a[2] = (u32)t[2], a[3] = (u32)stage, na = 4;
        break;
    }
    case RB_DTOR: case RB_FINNISH: {
        u32* rb = fresh(0x14);
        call1(g_fn[0][RB_CTOR], rb, (rnd() % 8) ? (u32)cam : 0);  // the same builder in both runs
        if (op == RB_FINNISH && (rnd() & 1)) {
            CcClipWnd* b = (CcClipWnd*)rb[3];
            memcpy((void*)b, &g_cc.wnd, sizeof(CcClipWnd));
        }
        self = rb;
        break;
    }
    case CB_PRINTF: {
        u32* cb = fresh(4);
        cb[0] = (u32)g_cb_vft;
        self = cb, printf_call = true;
        break;
    }
    default: break;
    }
    g_case_hi = g_arena + g_arena_used;
    set_cw(cw);
    srt_test::paint_stack();
    const u32 sink_before = g_cov[0];
    u32 ret = 0;
    if (printf_call) {
        auto f = (void(__cdecl*)(void*, float, const char*, ...))g_fn[v][CB_PRINTF];
        const u32 k = rnd() % 4;
        if (k == 0) f(self, uniform(0, 100), "Loading %s", "Towns\\Country\\country-express.ccf");
        else if (k == 1) f(self, uniform(0, 100), "Processing Rooms, Room: %s (%d of %d)", "Downtown", (int)(rnd() % 50), 50);
        else if (k == 2) f(self, special(), "%08x %5.2f %c", rnd(), (double)uniform(-10, 10), 'x');
        else f(self, 100.0f, "Done");
    } else {
        ret = call_thiscall(g_fn[v][op], self, a, na, nullptr);
    }
    const bool leak = fpu_tags() != 0xffff;
    if (leak) fpu_reset(cw);
    if (ret_bool) {
        ret &= 0xff;
        if (ret && (op == PP_DISCARD || op == DC_DISCARD || op == CR_DISCARD)) ++g_cov[2];
    }
    if (!ret_val && !ret_bool) ret = 0;
    if (g_cov[0] != sink_before) ++g_cov[4];
    g_arena_on = false;
    g_arena_words = g_arena_used / 4;
    g_case_words[0] = (u32)(g_case_lo - g_arena) / 4, g_case_words[1] = (u32)(g_case_hi - g_arena) / 4;
    int k = 0;
    const u32* w = (const u32*)g_arena;
    for (u32 i = 0; i < g_arena_used / 4; ++i) {
        u32 x = w[i];
        for (int d = 0; d < 2; ++d)
            for (int c = 0; c < kVft; ++c)
                if (x == g_vft[d][c]) x = 0x7ff7c000u + (u32)c;
        out[k++] = x;
    }
    out[k++] = (u32)g_ndel;
    for (int i = 0; i < g_ndel; ++i) out[k++] = g_dels[i];
    out[k++] = ret;
    out[k++] = leak;
    g_log_at = k + 1;
    out[k++] = (u32)g_nlog;
    for (int i = 0; i < g_nlog; ++i) out[k++] = g_log[i];
    return k;
}

static int run_clip(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < CLIP_COUNT; ++op) {
        g_fn[0][op] = GetProcAddress(orig, kClipOps[op].name);
        g_fn[1][op] = GetProcAddress(ours, kClipOps[op].name);
        if (!g_fn[0][op] || !g_fn[1][op]) {
            printf("%-42s missing export\n", kClipOps[op].label);
            return 1;
        }
        if (g_fn[0][op] != g_fn[1][op] && (!filter || filter_hit(kClipOps[op].label, filter))) any = true;
    }
    if (!any) return 0;
    for (int d = 0; d < 2; ++d)
        for (int c = 0; c < kVft; ++c) g_vft[d][c] = (u32)GetProcAddress(d ? ours : orig, kClipVft[c]);
    {
        void (Sink::*p)(CcPolyVertex*, CcPolyVertex*, CcPolyVertex*, int) = &Sink::process;
        bool (Sink::*q)(CcPolyVertex*, CcPolyVertex*, CcPolyVertex*) = &Sink::discard;
        void (Sink::*r)(float, char*) = &Sink::report;
        bool (Sink::*qc)(CcPolyVertex*, CcPolyVertex*, CcPolyVertex*) = &Sink::discard_cam;
        memcpy(&g_sink_vft[0], &p, 4);
        memcpy(&g_sink_vft[1], &q, 4);
        memcpy(&g_sink_cam_vft[0], &p, 4);
        memcpy(&g_sink_cam_vft[1], &qc, 4);
        memcpy(&g_cb_vft[0], &r, 4);
    }
    if (!hook_heap(orig, ours)) {
        printf("%-42s imports not found: skipped\n", "CcPolyProcess");
        return 1;
    }
    int failures = 0;
    for (int op = 0; op < CLIP_COUNT; ++op) {
        if (filter && !filter_hit(kClipOps[op].label, filter)) continue;
        if (g_fn[0][op] == g_fn[1][op]) continue;
        printf("%-42s ", kClipOps[op].label);
        fflush(nullptr);
        Stat sd = {};
        int shown = 0;
        for (u32& c : g_cov) c = 0;
        const bool big = op == PV_PROJECT || op == DC_PROCESS || op == CR_PROCESS || op == DC_CLIPLINE ||
                         op == CR_CLIPLINE || op == CR_SETRECT || op == CR_ISOBJ || op == CR_ISPOINT ||
                         op == DC_DISCARD || op == CR_DISCARD || op == RB_PROCESS;
        const int n = big ? iterations : iterations / 10;
        for (int it = 0; it < n; ++it) {
            static u32 wa[1 << 17], wb[1 << 17];
            const u64 seed = 0xc11fu ^ cw ^ ((u64)op << 36) ^ ((u64)it << 12);
            g_rng = seed;
            int na = 0;
            if (!guard_orig([&] { na = clip_run(0, op, wa, cw); })) continue;
            const u32 cov0 = g_cov[0], cov1 = g_cov[1], cov2 = g_cov[2], cov3 = g_cov[3], cov4 = g_cov[4];
            g_rng = seed;
            int nb = 0;
            guard_ours([&] { nb = clip_run(1, op, wb, cw); });
            g_cov[0] = cov0, g_cov[1] = cov1, g_cov[2] = cov2, g_cov[3] = cov3, g_cov[4] = cov4;
            arena_reset();
            const Diff dd = con_diff(wa, na, wb, nb);
            add(sd, dd);
            if (!dd.exact && shown < examples) {
                ++shown;
                printf("\n  mismatch %d (%d vs %d words; arena %u words, the case's objects %u-%u):\n", it, na, nb,
                       g_arena_words, g_case_words[0], g_case_words[1]);
                for (int i = 0, mm = 0; i < na && i < nb && mm < 8; ++i)
                    if (wa[i] != wb[i]) {
                        printf("    word %d (+0x%x): %08x vs %08x", i, i * 4, wa[i], wb[i]), ++mm;
                        const int j = i - g_log_at;
                        if (j >= 0 && j < g_nlog) {
                            const int fld = g_label[j] & 31;
                            printf("  triangle %d corner %d field %d (%s)", g_label[j] >> 8, (g_label[j] >> 5) & 7, fld,
                                   fld < 10 ? kFieldName[fld] : "later");
                        }
                        printf("\n");
                    }
            }
        }
        const bool ok = sd.exact == sd.n;
        if (!ok) ++failures;
        printf("%8u %12s %22s %22s  (%u cases reached the sink, %u triangles, %u cut corners; %u discards; %u callbacks)\n",
               sd.n, ok ? "exact" : "DIFF", "(arena)", "", g_cov[4], g_cov[0], g_cov[1], g_cov[2], g_cov[3]);
        fflush(nullptr);
    }
    return failures;
}

}  // namespace clip_test
using clip_test::run_clip;
