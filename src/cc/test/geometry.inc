// Included by ccdiff.cpp after loadscene.inc. CcMaterial, CcVertex,
// CcPolygon, CcMappingCoords and CcMesh (docs/port/cc-replacement.md, "Step
// 4d3"), in the mesh test's arena.
//
// Meshes are made by either DLL's constructor (mixed in our DLL's run) and
// filled through the original's AddVertex and AddPolygon: 0-12 vertices on a
// coarse grid or random (special values now and then), 0-16 triangles with
// materials (the original's CcMaterial, smooth or not), mapping coordinates
// and test paint objects (vftable slot 2 answers the paint type 0-5); some
// are taken out of build state by the original's SetBuildState (index
// arrays, vertex normals), some get a blueprint. Clone, CalcSphere and the
// getters also run on the town's meshes (read only). Meshes with object
// instances (+0x104) are not built: detaching them needs the original's
// CcObject.

#include "../mesh.h"

namespace geo_test {

#define GEO_OPS(X)                                                                                                  \
    X(MC_ASSIGN, "CcMappingCoords::operator=", "??4CcMappingCoords@@QAEAAV0@ABV0@@Z")                               \
    X(V_CTOR, "CcVertex::CcVertex", "??0CcVertex@@QAE@XZ")                                                          \
    X(V_DTOR, "CcVertex::~CcVertex", "??1CcVertex@@QAE@XZ")                                                         \
    X(V_ASSIGN, "CcVertex::operator=", "??4CcVertex@@QAEAAV0@ABV0@@Z")                                              \
    X(V_ADD, "CcVertex::AddToMesh", "?AddToMesh@CcVertex@@QAEHAAVCcMesh@@@Z")                                       \
    X(P_CTOR, "CcPolygon::CcPolygon", "??0CcPolygon@@QAE@XZ")                                                       \
    X(P_DTOR, "CcPolygon::~CcPolygon", "??1CcPolygon@@QAE@XZ")                                                      \
    X(P_ASSIGN, "CcPolygon::operator=", "??4CcPolygon@@QAEAAV0@ABV0@@Z")                                            \
    X(P_RESET, "CcPolygon::ResetMembers", "?ResetMembers@CcPolygon@@IAEXXZ")                                        \
    X(P_ADD, "CcPolygon::AddToMesh", "?AddToMesh@CcPolygon@@QAEHAAVCcMesh@@@Z")                                     \
    X(P_SETUV1, "CcPolygon::SetMappingCoord", "?SetMappingCoord@CcPolygon@@QAEXHMM@Z")                              \
    X(P_SETUV, "CcPolygon::SetMappingCoords", "?SetMappingCoords@CcPolygon@@QAEXMMMMMM@Z")                          \
    X(P_GETUV, "CcPolygon::GetMappingCoords", "?GetMappingCoords@CcPolygon@@QAEPAVCcMappingCoords@@XZ")             \
    X(M_CTOR, "CcMaterial::CcMaterial", "??0CcMaterial@@QAE@XZ")                                                    \
    X(M_DTOR, "CcMaterial::~CcMaterial", "??1CcMaterial@@QAE@XZ")                                                   \
    X(M_ASSIGN, "CcMaterial::operator=", "??4CcMaterial@@QAEAAV0@AAV0@@Z")                                          \
    X(M_EQ, "CcMaterial::operator==", "??8CcMaterial@@QAE_NAAV0@@Z")                                                \
    X(M_RESET, "CcMaterial::ResetMembers", "?ResetMembers@CcMaterial@@IAEXXZ")                                      \
    X(M_DELETE, "CcMaterial::DeleteMembers", "?DeleteMembers@CcMaterial@@IAEXXZ")                                   \
    X(M_ADDW, "CcMaterial::AddToWorld", "?AddToWorld@CcMaterial@@QAEPAV1@PAVCcWorld@@@Z")                           \
    X(M_ATTW, "CcMaterial::AttachToWorld", "?AttachToWorld@CcMaterial@@QAEXPAVCcWorld@@@Z")                         \
    X(S_CTOR, "CcMesh::CcMesh", "??0CcMesh@@QAE@XZ")                                                                \
    X(S_COPY, "CcMesh::CcMesh(const&)", "??0CcMesh@@QAE@ABV0@@Z")                                                   \
    X(S_DTOR, "CcMesh::~CcMesh", "??1CcMesh@@UAE@XZ")                                                               \
    X(S_ASSIGN, "CcMesh::operator=", "??4CcMesh@@QAEAAV0@AAV0@@Z")                                                  \
    X(S_BP, "CcMesh::GetBlueprint", "?GetBlueprint@CcMesh@@UAEPAVCcBlueprint@@XZ")                                  \
    X(S_SETVAMP, "CcMesh::SetVampireMode", "?SetVampireMode@CcMesh@@UAEXW4CC_VAMPIREMODE@@_N@Z")                    \
    X(S_GETVAMP, "CcMesh::GetVampireMode", "?GetVampireMode@CcMesh@@QAE?AW4CC_VAMPIREMODE@@XZ")                     \
    X(S_INVERT, "CcMesh::InvertNormals", "?InvertNormals@CcMesh@@QAEXXZ")                                           \
    X(S_CLONE, "CcMesh::Clone", "?Clone@CcMesh@@QAEPAV1@XZ")                                                        \
    X(S_ADDW, "CcMesh::AddToWorld", "?AddToWorld@CcMesh@@QAEPAV1@PAVCcWorld@@@Z")                                   \
    X(S_ATTW, "CcMesh::AttachToWorld", "?AttachToWorld@CcMesh@@QAEXPAVCcWorld@@@Z")                                 \
    X(S_PORTAL, "CcMesh::SetPortal", "?SetPortal@CcMesh@@QAEXXZ")                                                   \
    X(S_BACKDROP, "CcMesh::SetBackdrop", "?SetBackdrop@CcMesh@@QAEXXZ")                                             \
    X(S_TYPE, "CcMesh::GetType", "?GetType@CcMesh@@QAE?AW4CC_MESHTYPE@@XZ")                                         \
    X(S_ADDV, "CcMesh::AddVertex", "?AddVertex@CcMesh@@QAEHAAVCcVertex@@@Z")                                        \
    X(S_ADDP, "CcMesh::AddPolygon", "?AddPolygon@CcMesh@@QAEHAAVCcPolygon@@@Z")                                     \
    X(S_NORMALS, "CcMesh::RecalcVertexNormals", "?RecalcVertexNormals@CcMesh@@QAEXXZ")                              \
    X(S_NBV, "CcMesh::GetNbVertices", "?GetNbVertices@CcMesh@@QAEHXZ")                                              \
    X(S_NBP, "CcMesh::GetNbPolygons", "?GetNbPolygons@CcMesh@@QAEHXZ")                                              \
    X(S_NEXTV, "CcMesh::GetNextVertex", "?GetNextVertex@CcMesh@@QAEPAVCcVertex@@PAV2@@Z")                           \
    X(S_GETV, "CcMesh::GetVertex", "?GetVertex@CcMesh@@QAEPAVCcVertex@@H@Z")                                        \
    X(S_GETP, "CcMesh::GetPolygon", "?GetPolygon@CcMesh@@QAEPAVCcPolygon@@H@Z")                                     \
    X(S_RADIUS, "CcMesh::GetRadius", "?GetRadius@CcMesh@@QAEMXZ")                                                   \
    X(S_RESET, "CcMesh::ResetMembers", "?ResetMembers@CcMesh@@IAEXXZ")                                              \
    X(S_DESTROY, "CcMesh::DestroyMembers", "?DestroyMembers@CcMesh@@IAEXXZ")                                        \
    X(S_BUILD, "CcMesh::SetBuildState", "?SetBuildState@CcMesh@@IAEX_N@Z")                                          \
    X(S_SPHERE, "CcMesh::CalcSphere", "?CalcSphere@CcMesh@@IAEMXZ")
enum GeoOpId {
#define GEO_ID(id, label, name) id,
    GEO_OPS(GEO_ID)
#undef GEO_ID
        GEO_COUNT
};
static const struct {
    const char* label;
    const char* name;
} kGeoOps[GEO_COUNT] = {
#define GEO_DEF(id, label, name) {label, name},
    GEO_OPS(GEO_DEF)
#undef GEO_DEF
};
static const void* g_fn[2][GEO_COUNT];
static const int kGeoVfts = 8;
static u32 g_vft[2][kGeoVfts];  // CcMesh, CcBlueprint, CcSrtNode, CcNamedSrtNode, the paints (Clone's copies), CcObjPolygon
static const char* const kGeoVft[kGeoVfts] = {"??_7CcMesh@@6B@",          "??_7CcBlueprint@@6B@",   "??_7CcSrtNode@@6B@",
                                              "??_7CcNamedSrtNode@@6B@",  "??_7CcPolyPaintFlat@@6B@", "??_7CcPolyPaintTri@@6B@",
                                              "??_7CcPolyPaintTriF@@6B@", "??_7CcObjPolygon@@6B@"};
static const void* g_bp_mesh_ctor;  // the original's CcBlueprint(CcMesh*, CcWorld*)

// Paint objects: slot 2 gives the type (the original's Clone rebuilds them).
static u32 g_paint_vft[3];
struct FakePaint {
    int type();
};
int FakePaint::type() { return ((int*)this)[1] & 7; }

static float geo_coord(int src) {
    if (src == 0) return (float)((int)(rnd() % 9) - 4) * 0.5f;
    const u32 r = rnd() % 100;
    if (r < 90) return uniform(-10, 10);
    if (r < 98) return uniform(-1e4, 1e4);
    return special();
}
static int pick2(int v) {
    const bool own = (rnd() & 1) != 0;
    return (v == 1 && own) ? 1 : 0;
}

struct GeoScene {
    u32* world;
    CcMaterial* mats[4];
    int nmats;
    CcMesh* mesh;
    bool town;
};

static CcMaterial* new_material(int v) {
    CcMaterial* m = (CcMaterial*)arena_alloc(0x60);
    call_thiscall(g_fn[pick2(v)][M_CTOR], m, nullptr, 0, nullptr);
    if (rnd() & 1) m->unknown_50 = 1;
    if (rnd() & 1) m->flag = 1;
    if (rnd() % 4 == 0) m->colors[rnd() % 7] = uniform(0, 1);
    if (rnd() % 8 == 0) m->unknown_04 = (int)(rnd() % 3);
    m->name().name = arena_str((rnd() % 3) ? (int)(rnd() % (u32)kStrPoolN) : -1);
    return m;
}

// A mesh filled through the original's AddVertex / AddPolygon.
static CcMesh* new_mesh(int v, GeoScene& s) {
    CcMesh* m = (CcMesh*)arena_alloc(0x144);
    call_thiscall(g_fn[pick2(v)][S_CTOR], m, nullptr, 0, nullptr);
    const int src = (int)(rnd() % 2);
    m->name().name = arena_str((rnd() % 4) ? (int)(rnd() % (u32)kStrPoolN) : -1);
    m->pos.x = geo_coord(1), m->pos.y = geo_coord(1), m->pos.z = geo_coord(1);
    const int nv = (int)(rnd() % 13);
    for (int i = 0; i < nv; ++i) {
        alignas(4) static unsigned char tb[0x18];  // a CcVertex (no constructor here)
        CcVertex& t = *(CcVertex*)tb;
        t.x = geo_coord(src), t.y = geo_coord(src), t.z = geo_coord(src);
        t.next = nullptr;
        t.normal = nullptr, t.extra = nullptr;
        if (rnd() % 4 == 0) {
            t.normal = (float*)arena_alloc(12);
            for (int k = 0; k < 3; ++k) t.normal[k] = uniform(-1, 1);
        }
        if (rnd() % 4 == 0) {
            t.extra = (float*)arena_alloc(12);
            for (int k = 0; k < 3; ++k) t.extra[k] = uniform(-1, 1);
        }
        const u32 a = (u32)&t;
        call_thiscall(g_fn[0][S_ADDV], m, &a, 1, nullptr);
    }
    const int np = nv ? (int)(rnd() % 17) : 0;
    for (int i = 0; i < np; ++i) {
        alignas(4) static unsigned char pb[0x20];  // a CcPolygon
        CcPolygon& p = *(CcPolygon*)pb;
        p.next = nullptr;
        pick_tri(nv, p.a, p.b, p.c);
        p.material = s.mats[rnd() % (u32)s.nmats];
        p.uv = nullptr, p.paint = nullptr, p.index = (int)rnd();
        if (rnd() & 1) {
            p.uv = (CcMappingCoords*)arena_alloc(0x18);
            for (float& f : p.uv->uv) f = uniform(0, 1);
        }
        if (rnd() % 3) {
            u32* q = (u32*)arena_alloc(0x34);
            for (int k = 0; k < 13; ++k) q[k] = rnd();
            q[0] = (u32)g_paint_vft;
            p.paint = q;
        }
        const u32 a = (u32)&p;
        call_thiscall(g_fn[0][S_ADDP], m, &a, 1, nullptr);
    }
    if (rnd() % 3) {  // out of build state (the original's)
        const u32 a = 0;
        call_thiscall(g_fn[0][S_BUILD], m, &a, 1, nullptr);
    }
    if (rnd() % 4 == 0) {
        void* b = arena_alloc(0x20);
        const u32 a[2] = {(u32)m, (u32)s.world};
        call_thiscall(g_bp_mesh_ctor, b, a, 2, nullptr);
        m->blueprint = (CcBlueprint*)b;
    }
    m->vampire = (int)(rnd() % 4);
    m->unknown_f0 = (rnd() & 1) != 0;
    return m;
}

static int geo_run(int v, const void* fn, int op, u32* out, unsigned short cw) {
    arena_reset();
    g_arena_on = true;
    set_cw(cw);
    static GeoScene s;
    s.world = srt_test::arena_zero(0x80);
    s.nmats = 1 + (int)(rnd() % 4);
    for (int i = 0; i < s.nmats; ++i) s.mats[i] = new_material(v);
    s.town = (op == S_CLONE || op == S_SPHERE || op == S_RADIUS || op == S_NBV || op == S_NBP || op == S_GETV ||
              op == S_GETP || op == S_NEXTV || op == S_TYPE) &&
             g_nmesh_objs && (rnd() % 3 == 0);
    s.mesh = s.town ? *(CcMesh**)(g_mesh_objs[rnd() % (u32)g_nmesh_objs] + 0x118) : new_mesh(v, s);
    CcMesh* const m = s.mesh;
    auto fresh = [&](u32 size) {
        u32* p = (u32*)arena_alloc(size);
        for (u32 k = 0; k < size / 4; ++k) p[k] = rnd();
        return p;
    };
    void* self = m;
    u32 a[6] = {0, 0, 0, 0, 0, 0};
    int na = 0;
    bool ret_val = false, ret_float = false;
    switch (op) {
    case MC_ASSIGN: case V_ASSIGN: self = fresh(0x18), a[0] = (u32)fresh(0x18), na = 1, ret_val = true; break;
    case P_ASSIGN: self = fresh(0x20), a[0] = (u32)fresh(0x20), na = 1, ret_val = true; break;
    case V_CTOR: self = fresh(0x18), ret_val = true; break;
    case P_CTOR: self = fresh(0x20), ret_val = true; break;
    case P_RESET: self = fresh(0x20); break;
    case V_DTOR: self = m->vertices ? (void*)m->vertices : (void*)srt_test::arena_zero(0x18); break;
    case P_DTOR: self = m->polygons ? (void*)m->polygons : (void*)srt_test::arena_zero(0x20); break;
    case V_ADD: case S_ADDV: {
        CcVertex* t = (CcVertex*)srt_test::arena_zero(0x18);
        t->x = geo_coord(1), t->y = geo_coord(1), t->z = geo_coord(1);
        if (rnd() & 1) t->normal = (float*)fresh(12);
        if (op == V_ADD) self = t, a[0] = (u32)m;
        else a[0] = (u32)t;
        na = 1, ret_val = true;
        break;
    }
    case P_ADD: case S_ADDP: {
        CcPolygon* p = (CcPolygon*)fresh(0x20);
        p->next = nullptr;
        p->material = s.mats[0];
        if (op == P_ADD) self = p, a[0] = (u32)m;
        else a[0] = (u32)p;
        na = 1, ret_val = true;
        break;
    }
    case P_SETUV1: {
        CcPolygon* p = (CcPolygon*)srt_test::arena_zero(0x20);
        if (rnd() & 1) p->uv = (CcMappingCoords*)fresh(0x18);
        self = p, a[0] = rnd() % 4, a[1] = bits_of(uniform(0, 1)), a[2] = bits_of(special()), na = 3;
        break;
    }
    case P_SETUV: {
        CcPolygon* p = (CcPolygon*)srt_test::arena_zero(0x20);
        if (rnd() & 1) p->uv = (CcMappingCoords*)fresh(0x18);
        self = p, na = 6;
        for (int k = 0; k < 6; ++k) a[k] = bits_of((rnd() % 8) ? uniform(0, 1) : special());
        break;
    }
    case P_GETUV: self = m->polygons ? (void*)m->polygons : (void*)fresh(0x20), ret_val = true; break;
    case M_CTOR: self = fresh(0x60), ret_val = true; break;
    case M_DTOR: case M_RESET: case M_DELETE: self = s.mats[rnd() % (u32)s.nmats]; break;
    case M_ASSIGN: case M_EQ:
        self = s.mats[rnd() % (u32)s.nmats], a[0] = (u32)s.mats[rnd() % (u32)s.nmats], na = 1, ret_val = true;
        break;
    case M_ADDW: case M_ATTW: {
        CcMaterial* mm = s.mats[rnd() % (u32)s.nmats];
        if (rnd() % 4 == 0) {  // already in a world
            const u32 w = (u32)s.world;
            call_thiscall(g_fn[0][M_ATTW], mm, &w, 1, nullptr);
        }
        self = mm, a[0] = (rnd() % 4) ? (u32)s.world : 0, na = 1, ret_val = op == M_ADDW;
        break;
    }
    case S_CTOR: self = fresh(0x144), ret_val = true; break;
    case S_COPY: self = fresh(0x144), a[0] = (u32)m, na = 1, ret_val = true; break;
    case S_ASSIGN: self = new_mesh(v, s), a[0] = (u32)m, na = 1, ret_val = true; break;
    case S_SETVAMP: a[0] = rnd() % 4, a[1] = rnd() & 1, na = 2; break;
    case S_ADDW: case S_ATTW: a[0] = (u32)s.world, na = 1, ret_val = op == S_ADDW; break;
    case S_NEXTV: a[0] = (rnd() & 1) && m->vertices ? (u32)m->vertices : 0, na = 1, ret_val = true; break;
    case S_GETV: case S_GETP: {
        // in range, past the end, or (with an array) a little before it
        const bool has_array = !m->build && (op == S_GETV ? m->vert_end : m->poly_end);
        a[0] = rnd() % 14;
        if (has_array && rnd() % 8 == 0) a[0] = (u32)-(int)(1 + rnd() % 3);
        if (!has_array) a[0] = (u32)(op == S_GETV ? m->nvertices : m->npolygons) + a[0] % 3;
        na = 1, ret_val = true;
        break;
    }
    case S_BUILD: a[0] = rnd() & 1, na = 1; break;
    case S_RADIUS: case S_SPHERE: ret_float = true; break;
    case S_BP: case S_GETVAMP: case S_TYPE: case S_NBV: case S_NBP: case S_CLONE: ret_val = true; break;
    case S_NORMALS: if (m->build) { g_arena_on = false; out[0] = 0; return 1; } break;  // needs the arrays
    default: break;
    }
    set_cw(cw);
    srt_test::paint_stack();
    long double st0 = 0;
    u32 ret = call_thiscall(fn, self, a, na, ret_float ? &st0 : nullptr);
    const bool leak = fpu_tags() != 0xffff;
    if (leak) fpu_reset(cw);
    if (op == M_EQ) ret &= 0xff;
    if (!ret_val) ret = 0;
    g_arena_on = false;
    int k = 0;
    const u32* w = (const u32*)g_arena;
    for (u32 i = 0; i < g_arena_used / 4; ++i) {
        u32 x = w[i];
        for (int d = 0; d < 2; ++d)
            for (int c = 0; c < kGeoVfts; ++c)
                if (x == g_vft[d][c]) x = 0x7ff7c000u + (u32)c;
        out[k++] = x;
    }
    out[k++] = (u32)g_ndel;
    for (int i = 0; i < g_ndel; ++i) out[k++] = g_dels[i];
    out[k++] = ret;
    out[k++] = leak;
    u32 st[3] = {0, 0, 0};
    memcpy(st, &st0, 10);
    out[k++] = st[0], out[k++] = st[1], out[k++] = st[2] & 0xffff;
    return k;
}

static int run_geometry(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < GEO_COUNT; ++op) {
        g_fn[0][op] = GetProcAddress(orig, kGeoOps[op].name);
        g_fn[1][op] = GetProcAddress(ours, kGeoOps[op].name);
        if (!g_fn[0][op] || !g_fn[1][op]) {
            printf("%-42s missing export\n", kGeoOps[op].label);
            return 1;
        }
        if (g_fn[0][op] != g_fn[1][op] && (!filter || filter_hit(kGeoOps[op].label, filter))) any = true;
    }
    if (!any) return 0;
    for (int d = 0; d < 2; ++d)
        for (int c = 0; c < kGeoVfts; ++c) g_vft[d][c] = (u32)GetProcAddress(d ? ours : orig, kGeoVft[c]);
    g_bp_mesh_ctor = GetProcAddress(orig, "??0CcBlueprint@@IAE@PAVCcMesh@@PAVCcWorld@@@Z");
    {
        int (FakePaint::*f)() = &FakePaint::type;
        memcpy(&g_paint_vft[2], &f, 4);
    }
    if (!hook_heap(orig, ours) || !hook_strings(orig, ours) || !g_bp_mesh_ctor) {
        printf("%-42s imports not found: skipped\n", "CcMesh");
        return 1;
    }
    load_scene(orig);
    find_mesh_objects();
    int failures = 0;
    for (int op = 0; op < GEO_COUNT; ++op) {
        if (filter && !filter_hit(kGeoOps[op].label, filter)) continue;
        if (g_fn[0][op] == g_fn[1][op]) continue;
        printf("%-42s ", kGeoOps[op].label);
        fflush(nullptr);
        Stat sd = {};
        int shown = 0;
        u32 nonzero = 0;
        const int n = iterations / 10;
        for (int it = 0; it < n; ++it) {
            static u32 wa[1 << 17], wb[1 << 17];
            const u64 seed = 0x6e0u ^ cw ^ ((u64)op << 36) ^ ((u64)it << 12);
            g_rng = seed;
            int na = 0;
            if (!guard_orig([&] { na = geo_run(0, g_fn[0][op], op, wa, cw); })) continue;
            g_rng = seed;
            int nb = 0;
            guard_ours([&] { nb = geo_run(1, g_fn[1][op], op, wb, cw); });
            arena_reset();
            if (na > 5 && (wa[na - 5] || wa[na - 3] || wa[na - 2])) ++nonzero;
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
        printf("%8u %12s %22s %22s  (%u non-zero results)\n", sd.n, ok ? "exact" : "DIFF", "(arena)", "", nonzero);
        fflush(nullptr);
    }
    return failures;
}

}  // namespace geo_test
using geo_test::run_geometry;
