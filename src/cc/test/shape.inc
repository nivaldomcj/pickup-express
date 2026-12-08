// Included by ccdiff.cpp after clip.inc. The clipping shapes (docs/port/cc-replacement.md,
// "Step 4.5.2"): CcClippingShape, CcCSVertex, CcCSEdge, CcCSPoint and CcShapeBuilder,
// with their pools.
//
// Each DLL keeps four pools (edges, points, corners, shapes; no bounds check).
// Before each case both DLLs' pools are filled with a pattern and emptied
// (counters zero, next slots at the bases), then the case builds a shape with
// the functions of the DLL under test (a builder fed screen triangles, or
// AddTri: convex fans, odd triangles, near and welded corners, repeated
// triangles), maybe closes it with Finish, and runs one function on it.
// Compared: the used arena and the used part of every pool (vftables as
// tokens, pool addresses as offsets into the pools), the pool counters and
// next slots, the result, and the triangles that reach the sink.

namespace shape_test {

using clip_test::g_cc;
using clip_test::fresh;

#define SHAPE_OPS(X)                                                                                                   \
    X(S_COPY, "CcClippingShape::CcClippingShape(const&)", "??0CcClippingShape@@QAE@ABV0@@Z")                           \
    X(S_ASSIGN, "CcClippingShape::operator=", "??4CcClippingShape@@QAEAAV0@ABV0@@Z")                                   \
    X(S_NEW, "CcClippingShape::operator new", "??2CcClippingShape@@SAPAXI@Z")                                          \
    X(S_DELETE, "CcClippingShape::operator delete", "??3CcClippingShape@@SAXPAX@Z")                                    \
    X(S_CTOR, "CcClippingShape::CcClippingShape(CcCamera*)", "??0CcClippingShape@@QAE@PAVCcCamera@@@Z")                \
    X(S_CTOR0, "CcClippingShape::CcClippingShape", "??0CcClippingShape@@QAE@XZ")                                       \
    X(S_DTOR, "CcClippingShape::~CcClippingShape", "??1CcClippingShape@@QAE@XZ")                                       \
    X(S_ADDTRI, "CcClippingShape::AddTri", "?AddTri@CcClippingShape@@QAEXAAVCcCoord3d@@00@Z")                          \
    X(S_FINISH, "CcClippingShape::Finish", "?Finish@CcClippingShape@@QAEXAAVCcCoord3d@@0@Z")                           \
    X(S_GETV, "CcClippingShape::GetVertex", "?GetVertex@CcClippingShape@@IAEPAVCcCSVertex@@AAVCcCoord3d@@@Z")          \
    X(S_GETE, "CcClippingShape::GetEdge", "?GetEdge@CcClippingShape@@IAEPAVCcCSEdge@@PAVCcCSVertex@@0@Z")              \
    X(S_FIRST, "CcClippingShape::GetFirstVertex", "?GetFirstVertex@CcClippingShape@@IAEPAVCcCSVertex@@XZ")             \
    X(S_NEXT, "CcClippingShape::GetNextVertex", "?GetNextVertex@CcClippingShape@@IAEPAVCcCSVertex@@PAV2@@Z")           \
    X(S_ISOBJ, "CcClippingShape::IsObjectVisible", "?IsObjectVisible@CcClippingShape@@UAE_NAAVCcCoord3d@@M@Z")         \
    X(S_ISPOINT, "CcClippingShape::IsPointVisible", "?IsPointVisible@CcClippingShape@@UAE_NAAVCcCoord3d@@@Z")          \
    X(S_PLANES, "CcClippingShape::CopyPlaneClippingTo", "?CopyPlaneClippingTo@CcClippingShape@@UAEXPAV1@@Z")           \
    X(S_PROCESS, "CcClippingShape::ProcessPoly", "?ProcessPoly@CcClippingShape@@UAEXAAVCcPolyVertex@@00H@Z")           \
    X(S_CLIPLINE, "CcClippingShape::ClipLine", "?ClipLine@CcClippingShape@@IAEXAAVCcPolyVertex@@00M@Z")                \
    X(E_ASSIGN, "CcCSEdge::operator=", "??4CcCSEdge@@QAEAAV0@ABV0@@Z")                                                 \
    X(E_NEW, "CcCSEdge::operator new", "??2CcCSEdge@@SAPAXI@Z")                                                        \
    X(E_DELETE, "CcCSEdge::operator delete", "??3CcCSEdge@@SAXPAX@Z")                                                  \
    X(E_CTOR, "CcCSEdge::CcCSEdge(CcClippingShape*)", "??0CcCSEdge@@QAE@PAVCcClippingShape@@@Z")                       \
    X(E_CTOR0, "CcCSEdge::CcCSEdge", "??0CcCSEdge@@QAE@XZ")                                                            \
    X(E_DTOR, "CcCSEdge::~CcCSEdge", "??1CcCSEdge@@QAE@XZ")                                                            \
    X(P_ASSIGN, "CcCSPoint::operator=", "??4CcCSPoint@@QAEAAV0@ABV0@@Z")                                               \
    X(P_CTOR0, "CcCSPoint::CcCSPoint", "??0CcCSPoint@@QAE@XZ")                                                         \
    X(P_NEW, "CcCSPoint::operator new", "??2CcCSPoint@@SAPAXI@Z")                                                      \
    X(P_DELETE, "CcCSPoint::operator delete", "??3CcCSPoint@@SAXPAX@Z")                                                \
    X(P_CTOR, "CcCSPoint::CcCSPoint(CcClippingShape*)", "??0CcCSPoint@@QAE@PAVCcClippingShape@@@Z")                    \
    X(P_DTOR, "CcCSPoint::~CcCSPoint", "??1CcCSPoint@@QAE@XZ")                                                         \
    X(V_ASSIGN, "CcCSVertex::operator=", "??4CcCSVertex@@QAEAAV0@ABV0@@Z")                                             \
    X(V_CTOR0, "CcCSVertex::CcCSVertex", "??0CcCSVertex@@QAE@XZ")                                                      \
    X(V_NEW, "CcCSVertex::operator new", "??2CcCSVertex@@SAPAXI@Z")                                                    \
    X(V_DELETE, "CcCSVertex::operator delete", "??3CcCSVertex@@SAXPAX@Z")                                              \
    X(V_CTOR, "CcCSVertex::CcCSVertex(CcClippingShape*)", "??0CcCSVertex@@QAE@PAVCcClippingShape@@@Z")                 \
    X(V_DTOR, "CcCSVertex::~CcCSVertex", "??1CcCSVertex@@QAE@XZ")                                                      \
    X(B_ASSIGN, "CcShapeBuilder::operator=", "??4CcShapeBuilder@@QAEAAV0@ABV0@@Z")                                     \
    X(B_COPY, "CcShapeBuilder::CcShapeBuilder(const&)", "??0CcShapeBuilder@@QAE@ABV0@@Z")                              \
    X(B_CTOR, "CcShapeBuilder::CcShapeBuilder", "??0CcShapeBuilder@@QAE@PAVCcCamera@@@Z")                              \
    X(B_DTOR, "CcShapeBuilder::~CcShapeBuilder", "??1CcShapeBuilder@@QAE@XZ")                                          \
    X(B_PROCESS, "CcShapeBuilder::ProcessPoly", "?ProcessPoly@CcShapeBuilder@@UAEXAAVCcPolyVertex@@00H@Z")
enum ShapeOpId {
#define SHAPE_ID(id, label, name) id,
    SHAPE_OPS(SHAPE_ID)
#undef SHAPE_ID
        SHAPE_COUNT
};
static const struct {
    const char* label;
    const char* name;
} kShapeOps[SHAPE_COUNT] = {
#define SHAPE_DEF(id, label, name) {label, name},
    SHAPE_OPS(SHAPE_DEF)
#undef SHAPE_DEF
};
static const void* g_fn[2][SHAPE_COUNT];

static const int kVft = 6;
static const char* const kShapeVft[kVft] = {"??_7CcClippingShape@@6B@", "??_7CcShapeBuilder@@6B@", "??_7CcScreenClip@@6B@",
                                            "??_7CcPolyProcess@@6B@",   "??_7CcClippingRect@@6B@", "??_7CcDistClip@@6B@"};
static u32 g_vft[2][kVft];

// ---- the pools -------------------------------------------------------------------

// In the original's .bss order: edges, points, corners, shapes, then the
// counters (live, top, max for shapes, edges, corners, points).
static const u32 kPoolSlot[4] = {0x10, 0x28, 0x10, 0x44};
static const u32 kPoolCount[4] = {256, 512, 256, 32};
static const u32 kPoolOff[4] = {0, 0x1000, 0x6000, 0x7000};
static const u32 kPoolBytes = 0x7880;  // the counters follow
// PUE1's Cc.dll (src/cc/release.h): its .data a page later (tools: the instructions
// that use them, in paired functions).
#ifdef PUX_PUE1
static const u32 kOrigEdgeRva = 0x1690d0, kOrigNextRva = 0x5a23c;
#else
static const u32 kOrigEdgeRva = 0x1680d8, kOrigNextRva = 0x5923c;
#endif
static unsigned char* g_pool[2];  // each DLL's edge pool (the struct's start)
static u32* g_counters[2];        // 12 words
static unsigned char** g_next[2];  // the next slots: shape, edge, corner, point
static bool g_pools_known;
// The next-slot order (shape, edge, corner, point) as pool indices.
static const int kNextPool[4] = {3, 0, 2, 1};

// At exit the original destroys every edge, corner and point slot (each
// deletes the rest of its list from slot + 0, constructed 0 at load): the
// pools go back to zeros after the tests, or it follows the pattern.
static void clear_pools() {
    for (int d = 0; d < 2; ++d) {
        memset(g_pool[d], 0, kPoolBytes + 12 * 4);
        for (int k = 0; k < 4; ++k) g_next[d][k] = g_pool[d] + kPoolOff[kNextPool[k]];
    }
}
static void reset_pools() {
    for (int d = 0; d < 2; ++d) {
        memset(g_pool[d], 0xcd, kPoolBytes);
        memset(g_counters[d], 0, 12 * 4);
        for (int k = 0; k < 4; ++k) g_next[d][k] = g_pool[d] + kPoolOff[kNextPool[k]];
    }
}
// The pools' bases: the slot each operator new gives when its pool is empty
// (then given back, which empties it again); the next slots by their values.
static bool find_pools(void* orig, void* ours) {
    if (g_pools_known) return true;
    static const int kNew[4] = {E_NEW, P_NEW, V_NEW, S_NEW}, kDel[4] = {E_DELETE, P_DELETE, V_DELETE, S_DELETE};
    void* const dll[2] = {orig, ours};
    for (int d = 0; d < 2; ++d) {
        unsigned char* base[4];
        for (int k = 0; k < 4; ++k) {
            base[k] = ((unsigned char * (__cdecl*)(unsigned)) g_fn[d][kNew[k]])(kPoolSlot[k]);
            ((void(__cdecl*)(void*))g_fn[d][kDel[k]])(base[k]);
        }
        for (int k = 1; k < 4; ++k)
            if (base[k] != base[0] + kPoolOff[k]) {
                printf("%-42s the %s pools are not laid out as the original's\n", "CcClippingShape", d ? "our" : "original's");
                return false;
            }
        g_pool[d] = base[0];
        g_counters[d] = (u32*)(base[0] + kPoolBytes);
        // the four next slots: scan the image's writable data for them
        const unsigned char* b = (const unsigned char*)dll[d];
        const u32 pe = *(const u32*)(b + 0x3c);
        const unsigned nsec = *(const unsigned short*)(b + pe + 6), opt = *(const unsigned short*)(b + pe + 20);
        const u32 want[4] = {(u32)(base[0] + kPoolOff[3]), (u32)base[0], (u32)(base[0] + kPoolOff[2]),
                             (u32)(base[0] + kPoolOff[1])};
        g_next[d] = nullptr;
        for (unsigned sct = 0; sct < nsec && !g_next[d]; ++sct) {
            const unsigned char* sh = b + pe + 24 + opt + 40 * sct;
            if (!(*(const u32*)(sh + 36) & 0x80000000u)) continue;  // writable
            const u32* w = (const u32*)(b + *(const u32*)(sh + 12));
            const u32 n = *(const u32*)(sh + 8) / 4;
            for (u32 i = 0; i + 4 <= n; ++i)
                if (w[i] == want[0] && w[i + 1] == want[1] && w[i + 2] == want[2] && w[i + 3] == want[3]) {
                    g_next[d] = (unsigned char**)(w + i);
                    break;
                }
        }
        if (!g_next[d]) {
            printf("%-42s the %s next slots not found\n", "CcClippingShape", d ? "our" : "original's");
            return false;
        }
    }
    if (g_pool[0] != (unsigned char*)orig + kOrigEdgeRva || (unsigned char*)g_next[0] != (unsigned char*)orig + kOrigNextRva) {
        printf("%-42s the original's pools are not at their RVAs\n", "CcClippingShape");
        return false;
    }
    g_pools_known = true;
    return true;
}
// A word with addresses as tokens: DLL d's pools by offset, vftables by index.
// Either DLL's range in both runs: a random word that falls in one range
// gets the same token in both.
static u32 token(int, u32 x) {
    for (int d = 0; d < 2; ++d) {
        const u32 off = x - (u32)g_pool[d];
        if (off < kPoolBytes + 12 * 4) return 0x7e000000u + off;
    }
    for (int e = 0; e < 2; ++e)
        for (int c = 0; c < kVft; ++c)
            if (x == g_vft[e][c]) return 0x7ff7c000u + (u32)c;
    return x;
}

// ---- scenes ------------------------------------------------------------------------

// Calls into DLL v.
static int g_v;
static u32 call1(int op, void* self, u32 a) { return call_thiscall(g_fn[g_v][op], self, &a, 1, nullptr); }
static void call2(int op, void* self, u32 a, u32 b) {
    const u32 x[2] = {a, b};
    call_thiscall(g_fn[g_v][op], self, x, 2, nullptr);
}
static void call3(int op, void* self, u32 a, u32 b, u32 c) {
    const u32 x[3] = {a, b, c};
    call_thiscall(g_fn[g_v][op], self, x, 3, nullptr);
}

static float maybe_special_n() { return (rnd() % 40 == 0) ? special() : uniform(-1, 1); }
static float maybe_special_t() { return (rnd() % 40 == 0) ? special() : uniform(0, 1); }

static u32 g_arena_words;
static u32 g_cov[6];  // closed outlines; outlines kept (area >= 100); welds; cases reaching the sink

// Screen points (sx, sy, rhw) of a convex polygon: centre, radius, k corners
// in order (either way round), rhw on a plane.
static int gen_polygon(float (*p)[3], int k) {
    const float cx = uniform(g_cc.wnd.x0, g_cc.wnd.x1), cy = uniform(g_cc.wnd.y0, g_cc.wnd.y1);
    const u32 r = rnd() % 10;
    const float rad = r < 2 ? uniform(1, 6) : r < 8 ? uniform(6, 150) : uniform(150, 600);
    const float r0 = uniform(0.01, 1), gx = uniform(-1e-3, 1e-3), gy = uniform(-1e-3, 1e-3);
    const bool cw = rnd() & 1;
    double a = unit() * 6.2831853;
    for (int i = 0; i < k; ++i) {
        a += (cw ? -1 : 1) * (6.2831853 / k) * (0.6 + 0.8 * unit());
        p[i][0] = (float)(cx + rad * __builtin_cos(a));
        p[i][1] = (float)(cy + rad * __builtin_sin(a));
        p[i][2] = r0 + gx * (p[i][0] - cx) + gy * (p[i][1] - cy);
    }
    return k;
}
// A shape of DLL g_v in the pool (by a builder or by its constructor), with
// triangles in it (through the builder or AddTri).
struct Scene {
    u32* builder;  // the arena builder, or 0
    CcClippingShape* shape;
    CcCamera* cam;
};
static void feed(Scene& s, bool builder, const float* a, const float* b, const float* c) {
    if (builder) {
        CcPolyVertex* v[3];
        const float* p[3] = {a, b, c};
        for (int k = 0; k < 3; ++k) {
            v[k] = (CcPolyVertex*)fresh(sizeof(CcPolyVertexClipD));
            memcpy(&v[k]->gt.sx, p[k], 8);
            memcpy(&v[k]->gt.rhw, p[k] + 2, 4);
        }
        const u32 x[4] = {(u32)v[0], (u32)v[1], (u32)v[2], 0};
        call_thiscall(g_fn[g_v][B_PROCESS], s.builder, x, 4, nullptr);
    } else {
        call3(S_ADDTRI, s.shape, (u32)a, (u32)b, (u32)c);
    }
}
static void build(Scene& s, bool finish) {
    s.cam = clip_test::new_camera();
    const bool by_builder = rnd() & 1;
    s.builder = nullptr;
    if (by_builder || rnd() % 3) {
        s.builder = fresh(0x10);
        call1(B_CTOR, s.builder, (u32)s.cam);
        s.shape = (CcClippingShape*)s.builder[3];
    } else {
        void* m = ((void*(__cdecl*)(unsigned))g_fn[g_v][S_NEW])(0x44);
        call1(S_CTOR, m, (u32)s.cam);
        s.shape = (CcClippingShape*)m;
    }
    const bool via_builder = s.builder && by_builder;
    float(*p)[3] = (float(*)[3])fresh(12 * 12);
    const int k = gen_polygon(p, 3 + (int)(rnd() % 8));
    const u32 shape_kind = rnd() % 10;
    if (shape_kind < 7) {  // a fan
        for (int i = 1; i + 1 < k; ++i) feed(s, via_builder, p[0], p[i], p[i + 1]);
        if (rnd() % 6 == 0) feed(s, via_builder, p[0], p[1], p[2]);  // a repeat: its edges used twice
    } else if (shape_kind < 9) {  // odd triangles
        for (int i = 0; i + 2 < k; i += 2) feed(s, via_builder, p[i], p[i + 1], p[i + 2]);
    } else {  // degenerate or near corners
        float* q = (float*)fresh(12);
        memcpy(q, p[1], 12);
        q[0] += (rnd() & 1) ? 0.001f : 0.01f;  // welded or not
        feed(s, via_builder, p[0], q, p[2]);
        feed(s, via_builder, p[0], p[0], p[1]);
    }
    if (finish) {
        float* n = (float*)fresh(12);
        float* pt = (float*)fresh(12);
        const u32 nk = rnd() % 6;
        n[0] = uniform(-1, 1), n[1] = uniform(-1, 1), n[2] = uniform(-1, 1);
        if (nk == 0) n[0] = 0, n[1] = 0, n[2] = 1;  // exactly unit
        if (nk == 1) n[0] *= 5, n[1] *= 5;
        pt[0] = uniform(-10, 10), pt[1] = uniform(-10, 10), pt[2] = uniform(1, 100);
        call2(S_FINISH, s.shape, (u32)n, (u32)pt);
        if (s.shape->points) ++g_cov[1];
    }
    if (rnd() % 4 == 0) s.shape->no_plane = 1;
}

// ---- one run -------------------------------------------------------------------

static int shape_run(int v, int op, u32* out, unsigned short cw) {
    arena_reset();
    reset_pools();
    g_arena_on = true;
    g_v = v;
    clip_test::g_nlog = 0, clip_test::g_tri = 0;
    clip_test::g_log_xyz = false;
    set_cw(0x027f);
    clip_test::gen_camera();
    Scene s;
    const bool needs_finish = op == S_ISOBJ || op == S_ISPOINT || op == S_PROCESS || op == S_PLANES || op == S_DTOR ||
                              op == P_DTOR || op == B_DTOR || (op == S_COPY && (rnd() & 1));
    build(s, needs_finish);
    clip_test::g_case_lo = g_arena + g_arena_used;
    void* self = s.shape;
    u32 a[4] = {0, 0, 0, 0};
    int na = 0;
    bool ret_val = false, ret_bool = false, cdecl_call = false;
    switch (op) {
    case S_COPY: case S_ASSIGN: self = fresh(0x44), a[0] = (u32)s.shape, na = 1, ret_val = true; break;
    case S_CTOR0: self = fresh(0x44), ret_val = true; break;
    case S_CTOR: self = fresh(0x44), a[0] = (u32)s.cam, na = 1, ret_val = true; break;
    case S_NEW: case E_NEW: case V_NEW: case P_NEW: cdecl_call = true, a[0] = 0x10, ret_val = true; break;
    case S_DELETE: cdecl_call = true, a[0] = (u32)s.shape; break;
    case E_DELETE: case V_DELETE: case P_DELETE: {
        // a slot of the pool: the top one, another, or the last live one
        const int pool = op == E_DELETE ? 0 : op == P_DELETE ? 1 : 2;
        const u32 top = g_counters[v][pool == 0 ? 4 : pool == 2 ? 7 : 10];
        cdecl_call = true;
        a[0] = (u32)(g_pool[v] + kPoolOff[pool] + kPoolSlot[pool] * (top ? (rnd() & 1 ? top - 1 : rnd() % top) : 0));
        break;
    }
    case S_DTOR: break;
    case S_ADDTRI: case S_GETV: {
        float(*p)[3] = (float(*)[3])fresh(36);
        CcCSVertex* w = s.shape->verts;
        for (int k = 0; k < 3; ++k) {
            p[k][0] = uniform(g_cc.wnd.x0, g_cc.wnd.x1), p[k][1] = uniform(g_cc.wnd.y0, g_cc.wnd.y1), p[k][2] = uniform(0, 1);
            if (w && rnd() % 3) {  // at, or near, an existing corner
                memcpy(p[k], &w->x, 12);
                if (rnd() & 1) p[k][rnd() % 3] += (rnd() & 1) ? 0.002f : 0.004f;
                w = w->next;
            }
        }
        a[0] = (u32)p[0], a[1] = (u32)p[1], a[2] = (u32)p[2], na = op == S_ADDTRI ? 3 : 1, ret_val = op == S_GETV;
        break;
    }
    case S_GETE: {
        CcCSVertex* w = s.shape->verts;
        CcCSVertex* x = w;
        for (u32 n = rnd() % 4; n && x && x->next; --n) x = x->next;
        a[0] = (u32)w, a[1] = (u32)((rnd() % 4) ? x : w), na = 2, ret_val = true;
        if (rnd() & 1) a[0] = a[1], a[1] = (u32)w;
        break;
    }
    case S_FIRST: ret_val = true; break;
    case S_NEXT: {
        CcCSVertex* w = s.shape->verts;
        for (u32 n = rnd() % 4; n && w && w->next; --n) w = w->next;
        a[0] = (u32)w, na = 1, ret_val = true;
        break;
    }
    case S_FINISH: {
        float* n = (float*)fresh(12);
        float* pt = (float*)fresh(12);
        n[0] = uniform(-1, 1), n[1] = uniform(-1, 1), n[2] = maybe_special_n();
        pt[0] = uniform(-10, 10), pt[1] = uniform(-10, 10), pt[2] = uniform(1, 100);
        a[0] = (u32)n, a[1] = (u32)pt, na = 2;
        break;
    }
    case S_ISOBJ: case S_ISPOINT: {
        float* p = (float*)fresh(12);
        p[2] = uniform(-5, 200);
        p[0] = uniform(-p[2], p[2]), p[1] = uniform(-p[2], p[2]);
        if (rnd() % 50 == 0) p[rnd() % 3] = special();
        a[0] = (u32)p, a[1] = bits_of(uniform(0, 30)), na = op == S_ISOBJ ? 2 : 1, ret_bool = true;
        break;
    }
    case S_PLANES: self = s.shape, a[0] = (u32)fresh(0x44), na = 1; break;
    case S_PROCESS: {
        if (!s.shape->points) s.shape->no_plane = 0;  // without points stage 0 recurses for ever (docs)
        if (!s.shape->points) {
            g_arena_on = false;
            out[0] = 0;
            return 1;
        }
        s.shape->next = (CcPolyProcess*)clip_test::new_sink();
        s.shape->discard = (rnd() % 4 == 0) ? (CcPolyProcess*)clip_test::new_sink() : nullptr;
        CcPolyVertex* t[3];
        clip_test::new_triangle(t, 1);
        // around the outline
        float lo[2] = {3e38f, 3e38f}, hi[2] = {-3e38f, -3e38f};
        for (CcCSPoint* q = s.shape->points; q; q = q->next) {
            if (q->x < lo[0]) lo[0] = q->x;
            if (q->x > hi[0]) hi[0] = q->x;
            if (q->y < lo[1]) lo[1] = q->y;
            if (q->y > hi[1]) hi[1] = q->y;
        }
        for (int k = 0; k < 3; ++k) {
            const float wx = hi[0] - lo[0], wy = hi[1] - lo[1];
            t[k]->gt.sx = uniform(lo[0] - wx * 0.5, hi[0] + wx * 0.5);
            t[k]->gt.sy = uniform(lo[1] - wy * 0.5, hi[1] + wy * 0.5);
            const CcCSPoint* q = s.shape->points;
            t[k]->gt.rhw = q->z + uniform(-0.05, 0.05);
        }
        u32 stage = 0;
        if (rnd() % 3 == 0) {  // a later edge
            CcCSPoint* q = s.shape->points;
            for (u32 n = rnd() % 5; n && q->next; --n) q = q->next;
            stage = (u32)q;
        }
        a[0] = (u32)t[0], a[1] = (u32)t[1], a[2] = (u32)t[2], a[3] = stage, na = 4;
        break;
    }
    case S_CLIPLINE: {
        CcPolyVertex* t[3];
        clip_test::new_triangle(t, 1);
        a[0] = (u32)t[0], a[1] = (u32)t[1], a[2] = (u32)t[2], a[3] = bits_of(maybe_special_t()), na = 4;
        break;
    }
    case E_ASSIGN: case V_ASSIGN: self = fresh(0x10), a[0] = (u32)fresh(0x10), na = 1, ret_val = true; break;
    case P_ASSIGN: self = fresh(0x28), a[0] = (u32)fresh(0x28), na = 1, ret_val = true; break;
    case E_CTOR0: case V_CTOR0: case P_CTOR0: self = fresh(0x28), ret_val = true; break;
    case E_CTOR: case V_CTOR: case P_CTOR: self = fresh(0x28), a[0] = (u32)s.shape, na = 1, ret_val = true; break;
    case E_DTOR: case V_DTOR: case P_DTOR: {  // a list of the shape's, or a lone one
        void* head = op == E_DTOR ? (void*)s.shape->edges : op == V_DTOR ? (void*)s.shape->verts : (void*)s.shape->points;
        if (!head) {
            u32* p = fresh(0x28);
            p[0] = 0;
            head = p;
        }
        self = head;
        break;
    }
    case B_ASSIGN: case B_COPY: self = fresh(0x10), a[0] = s.builder ? (u32)s.builder : (u32)fresh(0x10), na = 1, ret_val = true; break;
    case B_CTOR: self = fresh(0x10), a[0] = (u32)s.cam, na = 1, ret_val = true; break;
    case B_DTOR: if (!s.builder) { s.builder = fresh(0x10); s.builder[3] = (u32)s.shape; } self = s.builder; break;
    case B_PROCESS: {
        if (!s.builder) { s.builder = fresh(0x10); s.builder[3] = (u32)s.shape; }
        CcPolyVertex* t[3];
        clip_test::new_triangle(t, 1);
        CcCSVertex* w = s.shape->verts;
        for (int k = 0; k < 3 && w; ++k, w = w->next)  // on existing corners now and then
            if (rnd() % 3 == 0) memcpy(&t[k]->gt.sx, &w->x, 8), memcpy(&t[k]->gt.rhw, &w->z, 4);
        self = s.builder, a[0] = (u32)t[0], a[1] = (u32)t[1], a[2] = (u32)t[2], na = 4;
        break;
    }
    default: break;
    }
    clip_test::g_case_hi = g_arena + g_arena_used;
    set_cw(cw);
    srt_test::paint_stack();
    const u32 sink_before = clip_test::g_cov[0];
    u32 ret;
    if (cdecl_call) ret = ((u32(__cdecl*)(u32))g_fn[v][op])(a[0]);
    else ret = call_thiscall(g_fn[v][op], self, a, na, nullptr);
    const bool leak = fpu_tags() != 0xffff;
    if (leak) fpu_reset(cw);
    if (ret_bool) ret &= 0xff;
    if (!ret_val && !ret_bool) ret = 0;
    if (clip_test::g_cov[0] != sink_before) ++g_cov[3];
    g_arena_on = false;
    g_arena_words = g_arena_used / 4;
    int k = 0;
    const u32* w = (const u32*)g_arena;
    for (u32 i = 0; i < g_arena_used / 4; ++i) out[k++] = token(v, w[i]);
    for (int p = 0; p < 4; ++p) {
        const u32 maxc = g_counters[v][(p == 0 ? 3 : p == 1 ? 9 : p == 2 ? 6 : 0) + 2];
        const u32* q = (const u32*)(g_pool[v] + kPoolOff[p]);
        out[k++] = maxc;
        for (u32 i = 0; i < maxc * kPoolSlot[p] / 4 && i < kPoolCount[p] * kPoolSlot[p] / 4; ++i) out[k++] = token(v, q[i]);
    }
    for (int i = 0; i < 12; ++i) out[k++] = g_counters[v][i];
    for (int i = 0; i < 4; ++i) out[k++] = token(v, (u32)g_next[v][i]);
    out[k++] = token(v, ret);
    out[k++] = leak;
    out[k++] = (u32)clip_test::g_nlog;
    for (int i = 0; i < clip_test::g_nlog; ++i) out[k++] = clip_test::g_log[i];
    return k;
}

static int run_shapes(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < SHAPE_COUNT; ++op) {
        g_fn[0][op] = GetProcAddress(orig, kShapeOps[op].name);
        g_fn[1][op] = GetProcAddress(ours, kShapeOps[op].name);
        if (!g_fn[0][op] || !g_fn[1][op]) {
            printf("%-42s missing export\n", kShapeOps[op].label);
            return 1;
        }
        if (g_fn[0][op] != g_fn[1][op] && (!filter || filter_hit(kShapeOps[op].label, filter))) any = true;
    }
    if (!any) return 0;
    for (int d = 0; d < 2; ++d)
        for (int c = 0; c < kVft; ++c) g_vft[d][c] = (u32)GetProcAddress(d ? ours : orig, kShapeVft[c]);
    if (!find_pools(orig, ours)) return 1;
    if (!hook_heap(orig, ours)) {  // also fills the arena with its pattern
        printf("%-42s imports not found: skipped\n", "CcClippingShape");
        return 1;
    }
    {
        void (clip_test::Sink::*p)(CcPolyVertex*, CcPolyVertex*, CcPolyVertex*, int) = &clip_test::Sink::process;
        bool (clip_test::Sink::*q)(CcPolyVertex*, CcPolyVertex*, CcPolyVertex*) = &clip_test::Sink::discard;
        memcpy(&clip_test::g_sink_vft[0], &p, 4);
        memcpy(&clip_test::g_sink_vft[1], &q, 4);
    }
    int failures = 0;
    for (int op = 0; op < SHAPE_COUNT; ++op) {
        if (filter && !filter_hit(kShapeOps[op].label, filter)) continue;
        if (g_fn[0][op] == g_fn[1][op]) continue;
        printf("%-42s ", kShapeOps[op].label);
        fflush(nullptr);
        Stat sd = {};
        int shown = 0;
        for (u32& c : g_cov) c = 0;
        const bool big = op == S_ADDTRI || op == S_FINISH || op == S_GETV || op == S_ISOBJ || op == S_ISPOINT ||
                         op == S_PROCESS || op == S_CLIPLINE || op == B_PROCESS;
        const int n = big ? iterations : iterations / 10;
        for (int it = 0; it < n; ++it) {
            static u32 wa[1 << 17], wb[1 << 17];
            const u64 seed = 0x5a9eu ^ cw ^ ((u64)op << 36) ^ ((u64)it << 12);
            g_rng = seed;
            int na = 0;
            if (!guard_orig([&] { na = shape_run(0, op, wa, cw); })) continue;
            u32 keep[6];
            memcpy(keep, g_cov, sizeof keep);
            g_rng = seed;
            int nb = 0;
            guard_ours([&] { nb = shape_run(1, op, wb, cw); });
            memcpy(g_cov, keep, sizeof keep);
            arena_reset();
            const Diff dd = con_diff(wa, na, wb, nb);
            add(sd, dd);
            if (!dd.exact && shown < examples) {
                ++shown;
                printf("\n  mismatch %d (%d vs %d words, arena %u):\n", it, na, nb, g_arena_words);
                for (int i = 0, mm = 0; i < na && i < nb && mm < 8; ++i)
                    if (wa[i] != wb[i]) printf("    word %d (+0x%x): %08x vs %08x\n", i, i * 4, wa[i], wb[i]), ++mm;
            }
        }
        clear_pools();
        const bool ok = sd.exact == sd.n;
        if (!ok) ++failures;
        printf("%8u %12s %22s %22s  (%u outlines kept; %u cases reached the sink)\n", sd.n, ok ? "exact" : "DIFF", "(arena, pools)",
               "", g_cov[1], g_cov[3]);
        fflush(nullptr);
    }
    return failures;
}

}  // namespace shape_test
using shape_test::run_shapes;
