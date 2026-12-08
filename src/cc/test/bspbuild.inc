// Included by ccdiff.cpp after srtnode.inc. The BSP classes
// (docs/port/cc-replacement.md, "Step 4.4.1"): CcBspTree, CcBspNode, CcBspNodePoly,
// CcBspPoly, CcBspPolyList, in the mesh test's arena.
//
// Triangles come from a coarse grid (many coplanar polygons and vertices on
// the splitting planes), from random floats (special values now and then) and
// from the town's BSP node polygons (line.inc). Polygons are built by the
// original's constructors or, in our DLL's run, at random by ours. Split and
// GetSplitSide also get polygons of 0-7 arbitrary vertices; CreateBspTree gets
// lists of 1-24 polygons and sometimes a progress callback; the destructors
// get trees built by either DLL's CreateBspTree. Compared: the whole used
// arena (vftables as tokens), the deletes in order, the result, the callback
// calls.

#include "../bsp.h"

namespace bsp_test {

enum BspOp {
    T_CTOR, T_COPY, T_DTOR, T_ASSIGN,
    N_CTOR, N_COPY, N_DTOR, N_ASSIGN,
    NP_CTOR, NP_COPY, NP_DTOR, NP_ASSIGN,
    P_CTOR_OBJ, P_CTOR_POLY, P_CTOR, P_COPY, P_DTOR, P_ASSIGN, P_ADDLIST, P_ADDNODE, P_SIDE, P_SPLIT,
    L_CTOR, L_COPY, L_DTOR, L_ASSIGN, L_CREATE,
    B_COUNT
};
struct BspOpDef {
    const char* label;
    const char* name;
};
static const BspOpDef kBspOps[B_COUNT] = {
    {"CcBspTree::CcBspTree", "??0CcBspTree@@QAE@PAV0@@Z"},
    {"CcBspTree::CcBspTree(const&)", "??0CcBspTree@@QAE@ABV0@@Z"},
    {"CcBspTree::~CcBspTree", "??1CcBspTree@@UAE@XZ"},
    {"CcBspTree::operator=", "??4CcBspTree@@QAEAAV0@ABV0@@Z"},
    {"CcBspNode::CcBspNode", "??0CcBspNode@@QAE@XZ"},
    {"CcBspNode::CcBspNode(const&)", "??0CcBspNode@@QAE@ABV0@@Z"},
    {"CcBspNode::~CcBspNode", "??1CcBspNode@@UAE@XZ"},
    {"CcBspNode::operator=", "??4CcBspNode@@QAEAAV0@ABV0@@Z"},
    {"CcBspNodePoly::CcBspNodePoly", "??0CcBspNodePoly@@QAE@XZ"},
    {"CcBspNodePoly::CcBspNodePoly(const&)", "??0CcBspNodePoly@@QAE@ABV0@@Z"},
    {"CcBspNodePoly::~CcBspNodePoly", "??1CcBspNodePoly@@UAE@XZ"},
    {"CcBspNodePoly::operator=", "??4CcBspNodePoly@@QAEAAV0@ABV0@@Z"},
    {"CcBspPoly::CcBspPoly(CcObjPolygon*)", "??0CcBspPoly@@QAE@PAVCcObjPolygon@@AAVCcCoord3d@@11@Z"},
    {"CcBspPoly::CcBspPoly(CcPolygon*)", "??0CcBspPoly@@QAE@PAVCcPolygon@@AAVCcCoord3d@@11@Z"},
    {"CcBspPoly::CcBspPoly", "??0CcBspPoly@@IAE@XZ"},
    {"CcBspPoly::CcBspPoly(const&)", "??0CcBspPoly@@QAE@ABV0@@Z"},
    {"CcBspPoly::~CcBspPoly", "??1CcBspPoly@@UAE@XZ"},
    {"CcBspPoly::operator=", "??4CcBspPoly@@QAEAAV0@ABV0@@Z"},
    {"CcBspPoly::AddToList", "?AddToList@CcBspPoly@@QAEXPAVCcBspPolyList@@@Z"},
    {"CcBspPoly::AddToNode", "?AddToNode@CcBspPoly@@QAEXPAVCcBspNode@@@Z"},
    {"CcBspPoly::GetSplitSide", "?GetSplitSide@CcBspPoly@@QAEHAAVCcCoord3d@@0@Z"},
    {"CcBspPoly::Split", "?Split@CcBspPoly@@QAE_NAAVCcCoord3d@@0AAPAV1@1@Z"},
    {"CcBspPolyList::CcBspPolyList", "??0CcBspPolyList@@QAE@XZ"},
    {"CcBspPolyList::CcBspPolyList(const&)", "??0CcBspPolyList@@QAE@ABV0@@Z"},
    {"CcBspPolyList::~CcBspPolyList", "??1CcBspPolyList@@UAE@XZ"},
    {"CcBspPolyList::operator=", "??4CcBspPolyList@@QAEAAV0@ABV0@@Z"},
    {"CcBspPolyList::CreateBspTree", "?CreateBspTree@CcBspPolyList@@QAEPAVCcBspNode@@PAVCcCallback@@@Z"},
};
static const char* const kBspVft[5] = {"??_7CcBspTree@@6B@", "??_7CcBspNode@@6B@", "??_7CcBspNodePoly@@6B@",
                                       "??_7CcBspPoly@@6B@", "??_7CcBspPolyList@@6B@"};
static u32 g_bsp_vft[2][5];
static const void* g_poly_ctor[2];   // CcBspPoly(CcObjPolygon*, ...)
static const void* g_list_ctor[2];
static const void* g_create[2];

// The progress callback: Callbackf formats the message and calls vftable
// slot 0 with (float, char*).
static u32 g_cb_calls, g_cb_hash;
struct FakeCallback {
    void report(float f, char* s);
};
void FakeCallback::report(float f, char* s) {
    ++g_cb_calls;
    g_cb_hash = g_cb_hash * 31 + bits_of(f);
    for (; *s; ++s) g_cb_hash = g_cb_hash * 31 + (unsigned char)*s;
}
static u32 g_cb_vft[1];
static u32 g_split_cov[5];  // Split: false, neg only, pos only, both, true with none
static u32 g_cb_obj[2];

// ---- inputs ---------------------------------------------------------------------

static int g_src;  // per case: 0 grid, 1 floats, 2 town
static float tri_coord() {
    if (g_src == 0) return (float)((int)(rnd() % 9) - 4) * 0.5f;
    const u32 r = rnd() % 100;
    if (r < 90) return uniform(-10, 10);
    if (r < 98) return uniform(-1e4, 1e4);
    return special();
}
static void make_tri(float* t) {  // 9 floats
    if (g_src == 2 && g_nnodes > 0) {
        const BspNode* n = g_nodes[rnd() % (u32)g_nnodes];
        const BspNodePoly* p = n->polys;
        for (u32 k = rnd() % 4; k && p->next; --k) p = p->next;
        t[0] = p->v0.x, t[1] = p->v0.y, t[2] = p->v0.z;
        t[3] = t[0] + p->e1.x, t[4] = t[1] + p->e1.y, t[5] = t[2] + p->e1.z;
        t[6] = t[3] + p->e2.x, t[7] = t[4] + p->e2.y, t[8] = t[5] + p->e2.z;
        return;
    }
    for (int k = 0; k < 9; ++k) t[k] = tri_coord();
}
// A polygon: the original's constructor, or (v == 1, at random) ours.
static CcBspPoly* new_poly(int v) {
    const bool own = (rnd() & 1) != 0;
    const int d = (v == 1 && own) ? 1 : 0;
    float* t = (float*)arena_alloc(36);
    make_tri(t);
    void* p = arena_alloc(0x48);
    const u32 a[4] = {rnd() & 0xfffc, (u32)t, (u32)(t + 3), (u32)(t + 6)};
    call_thiscall(g_poly_ctor[d], p, a, 4, nullptr);
    return (CcBspPoly*)p;
}
// The polygon's vertices replaced by 0-7 others (arbitrary, often near its plane).
static void reshape(CcBspPoly* p) {
    const int k = (int)(rnd() % 8);
    float* v = (float*)arena_alloc(k * 12 + 4);
    for (int i = 0; i < k * 3; ++i) v[i] = (rnd() & 1) ? tri_coord() : ((float*)p->verts)[i % 9];
    p->n = k;
    p->verts = (CcCoord3d*)v;
}
static CcBspPolyList* new_list(int v, int k) {
    const bool own = (rnd() & 1) != 0;
    const int d = (v == 1 && own) ? 1 : 0;
    void* l = arena_alloc(0xc);
    call_thiscall(g_list_ctor[d], l, nullptr, 0, nullptr);
    CcBspPolyList* L = (CcBspPolyList*)l;
    for (int i = 0; i < k; ++i) {
        CcBspPoly* p = new_poly(v);
        p->next = L->head;
        L->head = p;
        ++L->count;
    }
    return L;
}
// A tree built by the original's or (v == 1, at random) our CreateBspTree.
static CcBspNode* new_tree(int v) {
    CcBspPolyList* L = new_list(v, 1 + (int)(rnd() % 10));
    const bool own = (rnd() & 1) != 0;
    const u32 no_cb = 0;
    return (CcBspNode*)call_thiscall(g_create[(v == 1 && own) ? 1 : 0], L, &no_cb, 1, nullptr);
}
static void plane(float* nr, float* pt, int v) {  // from another polygon, or random
    if (rnd() % 4) {
        CcBspPoly* q = new_poly(v);
        memcpy(nr, &q->normal, 12);
        memcpy(pt, &q->v0, 12);
    } else {
        for (int k = 0; k < 3; ++k) nr[k] = uniform(-1, 1), pt[k] = tri_coord();
    }
}

static int bsp_run(int v, const void* fn, int op, u32* out, unsigned short cw) {
    arena_reset();
    g_arena_on = true;
    g_cb_calls = g_cb_hash = 0;
    g_src = (int)(rnd() % 3);
    set_cw(cw);
    u32* const scratch = (u32*)arena_alloc(0x80);
    for (int k = 0; k < 32; ++k) scratch[k] = rnd();
    static const u32 kSize[5] = {0xc, 0x28, 0x4c, 0x48, 0xc};
    const int cls = op < N_CTOR ? 0 : op < NP_CTOR ? 1 : op < P_CTOR_OBJ ? 2 : op < L_CTOR ? 3 : 4;
    void* self = nullptr;
    u32 a[4] = {0, 0, 0, 0};
    int na = 0;
    bool ret_val = false;
    switch (op) {
    case T_CTOR: case N_CTOR: case NP_CTOR: case P_CTOR: case L_CTOR:
    case T_COPY: case N_COPY: case NP_COPY: case P_COPY: case L_COPY:
    case T_ASSIGN: case N_ASSIGN: case NP_ASSIGN: case P_ASSIGN: case L_ASSIGN: {
        u32* p = (u32*)arena_alloc(kSize[cls]);
        u32* b = (u32*)arena_alloc(kSize[cls]);
        for (u32 k = 0; k < kSize[cls] / 4; ++k) p[k] = rnd(), b[k] = rnd();
        self = p;
        if (op == T_CTOR) a[0] = (rnd() & 1) ? (u32)b : 0, na = 1;
        else if (op != N_CTOR && op != NP_CTOR && op != P_CTOR && op != L_CTOR) a[0] = (u32)b, na = 1;
        ret_val = true;  // this
        break;
    }
    case P_CTOR_OBJ:
    case P_CTOR_POLY: {
        float* t = (float*)arena_alloc(36);
        make_tri(t);
        self = arena_alloc(0x48);
        a[0] = rnd() & 0xfffc, a[1] = (u32)t, a[2] = (u32)(t + 3), a[3] = (u32)(t + 6), na = 4, ret_val = true;
        break;
    }
    case T_DTOR: {  // a chain of 1-3 trees
        CcBspTree* t = nullptr;
        for (int k = 1 + (int)(rnd() % 3); k; --k) {
            CcBspTree* n = (CcBspTree*)arena_alloc(0xc);
            n->next = t;
            n->root = (rnd() % 4) ? new_tree(v) : nullptr;
            *(u32*)n = g_bsp_vft[0][0];
            t = n;
        }
        self = t;
        break;
    }
    case N_DTOR: self = new_tree(v); break;
    case NP_DTOR: {
        CcBspNode* n = new_tree(v);
        self = n->polys;
        break;
    }
    case P_DTOR: self = new_poly(v); break;
    case L_DTOR: self = new_list(v, (int)(rnd() % 8)); break;
    case P_ADDLIST: {
        self = new_poly(v);
        a[0] = (u32)new_list(v, (int)(rnd() % 3)), na = 1;
        break;
    }
    case P_ADDNODE: {
        self = new_poly(v);
        a[0] = (u32)new_tree(v), na = 1;
        break;
    }
    case P_SIDE:
    case P_SPLIT: {
        CcBspPoly* p = new_poly(v);
        if (rnd() % 3 == 0) reshape(p);
        float* nr = (float*)scratch;
        float* pt = nr + 3;
        plane(nr, pt, v);
        if (rnd() % 6 == 0) memcpy(pt, p->verts, 12);  // through a vertex
        if (rnd() % 8 == 0) memcpy(nr, &p->normal, 12), memcpy(pt, &p->v0, 12);  // its own plane
        self = p;
        a[0] = (u32)nr, a[1] = (u32)pt, na = 2, ret_val = true;
        if (op == P_SPLIT) a[2] = (u32)(scratch + 8), a[3] = (u32)(scratch + 9), na = 4;
        break;
    }
    case L_CREATE: {
        const u32 r = rnd() % 8;
        const int k = r == 0 ? 0 : r == 1 ? 1 : 2 + (int)(rnd() % (g_src == 0 ? 23 : 14));
        self = new_list(v, k);
        g_cb_vft[0] = 0;
        {
            void (FakeCallback::*f)(float, char*) = &FakeCallback::report;
            memcpy(&g_cb_vft[0], &f, 4);
        }
        g_cb_obj[0] = (u32)g_cb_vft;
        a[0] = (rnd() % 4 == 0) ? (u32)g_cb_obj : 0, na = 1, ret_val = true;
        break;
    }
    default: break;
    }
    set_cw(cw);
    u32 ret = call_thiscall(fn, self, a, na, nullptr);
    const bool leak = fpu_tags() != 0xffff;
    if (leak) fpu_reset(cw);
    if (op == P_SPLIT) {
        ret &= 0xff;
        if (v == 0) {
            const bool ng = scratch[8] != 0, ps = scratch[9] != 0;
            ++g_split_cov[!ret ? 0 : ng && ps ? 3 : ng ? 1 : ps ? 2 : 4];
        }
    }
    if (!ret_val) ret = 0;
    g_arena_on = false;
    int k = 0;
    const u32* w = (const u32*)g_arena;
    for (u32 i = 0; i < g_arena_used / 4; ++i) {
        u32 x = w[i];
        for (int d = 0; d < 2; ++d)
            for (int c = 0; c < 5; ++c)
                if (x == g_bsp_vft[d][c]) x = 0x7ff7e000u + (u32)c;
        out[k++] = x;
    }
    out[k++] = (u32)g_ndel;
    for (int i = 0; i < g_ndel; ++i) out[k++] = g_dels[i];
    out[k++] = ret;
    out[k++] = leak;
    out[k++] = g_cb_calls;
    out[k++] = g_cb_hash;
    return k;
}

static int run_bsp(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    const void* fns[2][B_COUNT];
    bool any = false;
    for (int op = 0; op < B_COUNT; ++op) {
        fns[0][op] = GetProcAddress(orig, kBspOps[op].name);
        fns[1][op] = GetProcAddress(ours, kBspOps[op].name);
        if (!fns[0][op] || !fns[1][op]) {
            printf("%-42s missing export\n", kBspOps[op].label);
            return 1;
        }
        if (fns[0][op] != fns[1][op] && (!filter || filter_hit(kBspOps[op].label, filter))) any = true;
    }
    if (!any) return 0;
    for (int d = 0; d < 2; ++d) {
        for (int c = 0; c < 5; ++c) g_bsp_vft[d][c] = (u32)GetProcAddress(d ? ours : orig, kBspVft[c]);
        g_poly_ctor[d] = fns[d][P_CTOR_OBJ];
        g_list_ctor[d] = fns[d][L_CTOR];
        g_create[d] = fns[d][L_CREATE];
    }
    if (!hook_heap(orig, ours)) {
        printf("%-42s imports not found: skipped\n", "CcBspPoly");
        return 1;
    }
    load_scene(orig);  // the town's node polygons (none: grid and random triangles only)
    int failures = 0;
    for (int op = 0; op < B_COUNT; ++op) {
        const BspOpDef& o = kBspOps[op];
        if (filter && !filter_hit(o.label, filter)) continue;
        if (fns[0][op] == fns[1][op]) continue;
        printf("%-42s ", o.label);
        fflush(nullptr);
        Stat sd = {};
        int shown = 0;
        u32 nonzero = 0, calls = 0;
        memset(g_split_cov, 0, sizeof g_split_cov);
        const int n = iterations / 10;
        for (int it = 0; it < n; ++it) {
            static u32 wa[1 << 17], wb[1 << 17];
            const u64 seed = 0xb5bu ^ cw ^ ((u64)op << 36) ^ ((u64)it << 12);
            g_rng = seed;
            int na = 0;
            if (!guard_orig([&] { na = bsp_run(0, fns[0][op], op, wa, cw); })) continue;
            g_rng = seed;
            int nb = 0;
            guard_ours([&] { nb = bsp_run(1, fns[1][op], op, wb, cw); });
            arena_reset();
            if (wa[na - 4]) ++nonzero;
            calls += wa[na - 2];
            const Diff dd = con_diff(wa, na, wb, nb);
            add(sd, dd);
            if (!dd.exact && shown < examples) {
                ++shown;
                printf("\n  mismatch %d (%d vs %d words):\n", it, na, nb);
                for (int i = 0, m = 0; i < na && i < nb && m < 8; ++i)
                    if (wa[i] != wb[i]) printf("    word %d (+0x%x): %08x vs %08x\n", i, i * 4, wa[i], wb[i]), ++m;
            }
        }
        const bool ok = sd.exact == sd.n;
        if (!ok) ++failures;
        printf("%8u %12s %22s %22s  (%u non-zero results", sd.n, ok ? "exact" : "DIFF", "(arena)", "", nonzero);
        if (op == L_CREATE) printf(", %u callbacks", calls);
        if (op == P_SPLIT)
            printf("; in plane %u, neg %u, pos %u, split %u, all tiny %u", g_split_cov[0], g_split_cov[1], g_split_cov[2],
                   g_split_cov[3], g_split_cov[4]);
        printf(")\n");
        fflush(nullptr);
    }
    return failures;
}

}  // namespace bsp_test
using bsp_test::run_bsp;
