// Included by ccdiff.cpp after polylist.inc. PhPoint, PhEdge, PhPoly, PhMesh,
// PhWorld and the two CreatePhysMesh (docs/port/cc-replacement.md, "PhMesh and
// PhWorld").
//
// These objects live on the msvcrt heap. Here both DLLs' imports of msvcrt's
// operator new and delete go to an arena, filled with a pattern and reset
// before each run, so every variant builds at the same addresses: the whole
// used arena is compared (uninitialised fields too, vftables as tokens), with
// the deletes in the order they happen. Meshes come from the town's objects
// (CreatePhysMesh) and from random triangles sharing vertices (AddPoly).

#include "../phmesh_impl.h"

extern "C" __declspec(dllimport) int __stdcall VirtualProtect(void*, size_t, u32, u32*);

// ---- the arena ---------------------------------------------------------------

static const u32 kArenaSize = 4u << 20;  // the default arena (loadtest.inc switches to a big one)
alignas(16) static unsigned char g_arena_small[kArenaSize];
static unsigned char* g_arena = g_arena_small;
static u32 g_arena_cap = kArenaSize;
static u32 g_arena_used;
static bool g_arena_on;
static const int kMaxDels = 1 << 20;
static u32 g_dels[kMaxDels];
static int g_ndel;
static void*(__cdecl* g_heap_new)(unsigned);
static void(__cdecl* g_heap_delete)(void*);
static char*(__cdecl* g_heap_strdup)(const char*);  // strings.inc
static void(__cdecl* g_heap_free)(void*);

static void* arena_alloc(unsigned n) {
    n = (n + 7) & ~7u;
    if (g_arena_used + n > g_arena_cap) {
        printf("\narena full\n");
        exit(3);
    }
    void* p = g_arena + g_arena_used;
    g_arena_used += n;
    return p;
}
static void* __cdecl hook_new(unsigned n) { return g_arena_on ? arena_alloc(n) : g_heap_new(n); }
static void __cdecl hook_delete(void* p) {
    const u32 off = (u32)((unsigned char*)p - g_arena);
    if (off < g_arena_cap) {
        if (g_ndel < kMaxDels) g_dels[g_ndel++] = off;
        return;
    }
    if (p) g_heap_delete(p);
}
// The used part back to the pattern, and a margin past it: PUE1's CcBspPoly::Split can
// write vertices past its pieces (docs/port/pue1.md, "The engine"), past the used end
// too, and those bytes would reach a later case's allocations in one run only.
static void arena_reset() {
    const u32 margin = 0x10000;
    memset(g_arena, 0xcd, g_arena_used + margin < g_arena_cap ? g_arena_used + margin : g_arena_cap);
    g_arena_used = 0;
    g_ndel = 0;
}

static bool same_name(const char* a, const char* b) {
    for (;; ++a, ++b) {
        char x = *a, y = *b;
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return false;
        if (!x) return true;
    }
}
// The IAT slot of an import by name of a loaded module.
static void** find_import(void* mod, const char* dll, const char* name) {
    char* b = (char*)mod;
    const u32 pe = *(u32*)(b + 0x3c);
    const u32 imp = *(u32*)(b + pe + 0x80);  // data directory 1
    for (const u32* d = (const u32*)(b + imp); d[3]; d += 5) {
        if (!same_name(b + d[3], dll)) continue;
        const u32* names = (const u32*)(b + (d[0] ? d[0] : d[4]));
        void** iat = (void**)(b + d[4]);
        for (int i = 0; names[i]; ++i)
            if (!(names[i] & 0x80000000u) && same_name(b + names[i] + 2, name)) return &iat[i];
    }
    return nullptr;
}
static bool hook_heap(void* orig, void* ours) {
    static bool done;
    if (done) return true;
    void* const mods[2] = {orig, ours};
    void** slot[2][2];
    for (int d = 0; d < 2; ++d) {
        slot[d][0] = find_import(mods[d], "msvcrt.dll", "??2@YAPAXI@Z");
        slot[d][1] = find_import(mods[d], "msvcrt.dll", "??3@YAXPAX@Z");
        if (!slot[d][0] || !slot[d][1]) return false;
    }
    g_heap_new = (void*(__cdecl*)(unsigned))*slot[0][0];
    g_heap_delete = (void(__cdecl*)(void*))*slot[0][1];
    for (int d = 0; d < 2; ++d) {
        void* const hooks[2] = {(void*)&hook_new, (void*)&hook_delete};
        for (int k = 0; k < 2; ++k) {
            u32 old;
            VirtualProtect(slot[d][k], 4, 0x04, &old);  // PAGE_READWRITE
            *slot[d][k] = hooks[k];
            VirtualProtect(slot[d][k], 4, old, &old);
        }
    }
    memset(g_arena, 0xcd, g_arena_cap);
    done = true;
    return true;
}

// ---- classes, vftables and the test's own allocations ------------------------

enum { MC_POINT, MC_EDGE, MC_POLY, MC_MESH, MC_WORLD };
static const u32 kMeshSize[5] = {0x14, 0x24, 0x44, 0x68, 0x20};
static const char* const kMeshVft[5] = {"??_7PhPoint@@6B@", "??_7PhEdge@@6B@", "??_7PhPoly@@6B@", "??_7PhMesh@@6B@",
                                        "??_7PhWorld@@6B@"};
static u32 g_mesh_vft[3][5];  // the original's, ours, tokens
// Other classes' vftables that end up in the arena (the copies' blueprints
// and nodes made by CcNull::Duplicate and the like), as tokens too.
static const char* const kMeshOtherVft[5] = {"??_7CcBlueprint@@6B@", "??_7CcSrtNode@@6B@", "??_7CcNamedSrtNode@@6B@",
                                             "??_7CcNull@@6B@", "??_7CcObjPolygon@@6B@"};
static u32 g_mesh_other_vft[2][5];
static int g_mv;              // whose vftables the test's objects get

struct MeshTestEnv : TestEnv {
    static u32* obj(int cls) {
        u32* p = (u32*)arena_alloc(kMeshSize[cls]);
        p[0] = g_mesh_vft[g_mv][cls];
        return p;
    }
    static MeshPoint* new_point() {
        auto p = (MeshPoint*)obj(MC_POINT);
        p->next = nullptr;
        return p;
    }
    static MeshEdge* new_edge() {
        auto e = (MeshEdge*)obj(MC_EDGE);
        e->next = nullptr;
        return e;
    }
    static MeshPoly* new_mesh_poly() {
        auto q = (MeshPoly*)obj(MC_POLY);
        q->next = nullptr;
        return q;
    }
    static MeshView* new_mesh();
    static void mesh_note(int what);
};
// PhMesh::GetCollision(p, r): front face, back face, edge, point (0-3); the box
// queries: the separating axis (4-16, 18-30) or an overlap (17, 31).
static u32 g_mesh_notes[32];
static bool g_count_notes;
void MeshTestEnv::mesh_note(int what) {
    if (g_count_notes) ++g_mesh_notes[what & 31];
}
MeshView* MeshTestEnv::new_mesh() {
    auto m = (MeshView*)obj(MC_MESH);
    MeshColl<long double, MeshTestEnv>::mesh_init(*m);
    return m;
}
using MTL = MeshColl<long double, MeshTestEnv>;

// The arena after a run: vftables as tokens, then the deletes.
static int mesh_snapshot(u32* out) {
    int k = 0;
    const u32* w = (const u32*)g_arena;
    for (u32 i = 0; i < g_arena_used / 4; ++i) {
        u32 x = w[i];
        for (int d = 0; d < 2; ++d)
            for (int c = 0; c < 5; ++c)
                if (x == g_mesh_vft[d][c]) x = g_mesh_vft[2][c];
        for (int d = 0; d < 2; ++d)
            for (int c = 0; c < 5; ++c)
                if (x == g_mesh_other_vft[d][c]) x = 0xe0000010u | (u32)c;
        out[k++] = norm_pool(x);
    }
    out[k++] = (u32)g_ndel;
    for (int i = 0; i < g_ndel; ++i) out[k++] = g_dels[i];
    return k;
}

// ---- scene meshes --------------------------------------------------------------

static char* g_mesh_objs[1024];  // the town's objects with a CcMesh of 1..400 polys
static int g_nmesh_objs;
static void find_mesh_objects() {
    if (g_nmesh_objs) return;
    int polys = 0, most = 0;
    for (int i = 0; i < g_nrooms; ++i)
        for (char* o = *(char**)((char*)g_rooms[i].room + 8); o && g_nmesh_objs < 1024; o = *(char**)(o + 0x104)) {
            char* mesh = *(char**)(o + 0x118);
            const int n = mesh ? *(int*)(mesh + 0x118) : 0;
            if (n < 1 || n > 400 || !*(char**)(mesh + 0x11c)) continue;
            g_mesh_objs[g_nmesh_objs++] = o;
            polys += n;
            if (n > most) most = n;
        }
    printf("%-42s %d objects with a mesh (1-400 polys, %d in all, up to %d)\n", "meshes:", g_nmesh_objs, polys, most);
}

// Query scenarios: a world of 1-3 meshes from the town's objects, built once
// (with the test's long double port) and copied into the arena before each run.
struct MeshScenario {
    u32 off, size;  // image in g_scen_store
    WorldView* world;
    MeshView* mesh[3];
    char* obj[3];
    int n;
};
static const int kMeshScenarios = 24;
static MeshScenario g_scen[kMeshScenarios];
static unsigned char g_scen_store[6u << 20];
static u32 g_scen_used;
static bool g_scen_built;

static void build_scenarios() {
    if (g_scen_built) return;
    g_mv = 2;
    for (int s = 0; s < kMeshScenarios; ++s) {
        MeshScenario& sc = g_scen[s];
        arena_reset();
        sc.world = (WorldView*)MeshTestEnv::obj(MC_WORLD);
        sc.world->meshes = nullptr, sc.world->unknown_1c = 0;
        sc.n = 1 + (int)(rnd() % 3);
        for (int i = 0; i < sc.n; ++i) {
            char* o = g_mesh_objs[rnd() % (u32)g_nmesh_objs];
            MeshView* m = MTL::create_from_object(o, (rnd() % 4) != 0);
            sc.mesh[i] = m, sc.obj[i] = o;
            m->next = sc.world->meshes;
            sc.world->meshes = m;
        }
        sc.off = g_scen_used, sc.size = g_arena_used;
        if (g_scen_used + sc.size > sizeof g_scen_store) {
            printf("scenario store full\n");
            exit(3);
        }
        memcpy(g_scen_store + sc.off, g_arena, sc.size);
        g_scen_used += sc.size;
    }
    arena_reset();
    g_scen_built = true;
}
static void load_scenario(const MeshScenario& sc) {
    arena_reset();
    memcpy(g_arena, g_scen_store + sc.off, sc.size);
    g_arena_used = sc.size;
}

// ---- the operations --------------------------------------------------------------

enum MeshOp {
    // per class (5 x 4): constructor, copy constructor, operator=, destructor
    MS_INIT = 20, MS_ADDPOLY, MS_REFRESH, MS_ADDMESH, MS_CPM_MESH, MS_CPM_OBJ,
    MS_SEGMENT, MS_SPHERE, MS_W_SEGMENT, MS_W_SPHERE, MS_BOX, MS_BOX_LIST, MS_W_BOX, MS_W_BOX_LIST, MS_COUNT
};
static const char* const kMeshLabels[MS_COUNT] = {
    "PhPoint::PhPoint", "PhPoint::PhPoint(const&)", "PhPoint::operator=", "PhPoint::~PhPoint",
    "PhEdge::PhEdge", "PhEdge::PhEdge(const&)", "PhEdge::operator=", "PhEdge::~PhEdge",
    "PhPoly::PhPoly", "PhPoly::PhPoly(const&)", "PhPoly::operator=", "PhPoly::~PhPoly",
    "PhMesh::PhMesh", "PhMesh::PhMesh(const&)", "PhMesh::operator=", "PhMesh::~PhMesh",
    "PhWorld::PhWorld", "PhWorld::PhWorld(const&)", "PhWorld::operator=", "PhWorld::~PhWorld",
    "PhPoly::Initialize", "PhMesh::AddPoly", "PhMesh::RefreshSrt", "PhWorld::AddMesh",
    "CcMesh::CreatePhysMesh", "CcObject::CreatePhysMesh",
    "PhMesh::GetCollision(a, d, world)", "PhMesh::GetCollision(p, r)",
    "PhWorld::GetCollision(a, d)", "PhWorld::GetCollision(p, r)",
    "PhMesh::GetCollision(CcSRT&)", "PhMesh::GetCollisionList", "PhWorld::GetCollision(CcSRT&)",
    "PhWorld::GetCollisionList"};
static const char* const kMeshNames[MS_COUNT] = {
    "??0PhPoint@@QAE@XZ", "??0PhPoint@@QAE@ABV0@@Z", "??4PhPoint@@QAEAAV0@ABV0@@Z", "??1PhPoint@@UAE@XZ",
    "??0PhEdge@@QAE@XZ", "??0PhEdge@@QAE@ABV0@@Z", "??4PhEdge@@QAEAAV0@ABV0@@Z", "??1PhEdge@@UAE@XZ",
    "??0PhPoly@@QAE@XZ", "??0PhPoly@@QAE@ABV0@@Z", "??4PhPoly@@QAEAAV0@ABV0@@Z", "??1PhPoly@@UAE@XZ",
    "??0PhMesh@@QAE@XZ", "??0PhMesh@@QAE@ABV0@@Z", "??4PhMesh@@QAEAAV0@ABV0@@Z", "??1PhMesh@@UAE@XZ",
    "??0PhWorld@@QAE@XZ", "??0PhWorld@@QAE@ABV0@@Z", "??4PhWorld@@QAEAAV0@ABV0@@Z", "??1PhWorld@@UAE@XZ",
    "?Initialize@PhPoly@@QAEXMMMMMMMMM@Z", "?AddPoly@PhMesh@@QAEXMMMMMMMMM@Z", "?RefreshSrt@PhMesh@@IAEXXZ",
    "?AddMesh@PhWorld@@QAEXPAVPhMesh@@@Z", "?CreatePhysMesh@CcMesh@@QAEPAVPhMesh@@XZ",
    "?CreatePhysMesh@CcObject@@QAEPAVPhMesh@@_N@Z",
    "?GetCollision@PhMesh@@QAEHAAVCcCoord3d@@0PAVPhWorld@@@Z", "?GetCollision@PhMesh@@QAEHAAVCcCoord3d@@M@Z",
    "?GetCollision@PhWorld@@QAEHVCcCoord3d@@0@Z", "?GetCollision@PhWorld@@QAEHAAVCcCoord3d@@M@Z",
    "?GetCollision@PhMesh@@QAEHAAVCcSRT@@@Z", "?GetCollisionList@PhMesh@@QAEXAAVCcSRT@@PAVPhCollidedPolyList@@@Z",
    "?GetCollision@PhWorld@@QAEHAAVCcSRT@@@Z", "?GetCollisionList@PhWorld@@QAEPAVPhCollidedPolyList@@AAVCcSRT@@@Z"};
static bool mesh_op_fp(int op) { return op >= MS_INIT && op != MS_REFRESH && op != MS_ADDMESH; }

struct MeshCase {
    u32 a[26], b[26];  // object words (garbage / source)
    int chain;         // destructor: objects after the first (meshes: polys each)
    float v[9 * 48];   // AddPoly: triangles; Initialize: v[0..8]
    int npolys;
    char* obj;
    int follow;
    int scen, mesh;  // queries
    CcCoord3d p, d;
    u32 r;          // radius / world t (bits)
    float srt[14];  // box queries: rows (half axes), scale, 1/scale^2, centre
};
static MeshCase g_mc;

static void rand_words(u32* w, int n) {
    for (int i = 0; i < n; ++i) w[i] = (rnd() % 8) ? bits_of(uniform(-4, 4)) : rnd();
}

// Random triangles over a small set of vertices, so that points and edges are
// shared; -0 for +0, NaN and repeated vertices now and then.
static void gen_triangles(MeshCase& mc, int n) {
    float pool[12][3];
    const int np = 3 + (int)(rnd() % 10);
    for (int i = 0; i < np; ++i)
        for (int k = 0; k < 3; ++k) {
            const u32 r = rnd() % 40;
            pool[i][k] = r == 0 ? 0.0f : r == 1 ? -0.0f : r == 2 ? special() : uniform(-3, 3);
        }
    mc.npolys = n;
    for (int t = 0; t < n; ++t)
        for (int j = 0; j < 3; ++j) {
            const int i = (int)(rnd() % (u32)np);
            for (int k = 0; k < 3; ++k) {
                float x = pool[i][k];
                if (x == 0 && rnd() % 3 == 0) x = -x;
                mc.v[9 * t + 3 * j + k] = x;
            }
            if (rnd() % 30 == 0) mc.v[9 * t + 3 * j + rnd() % 3] = uniform(-3, 3);
        }
}

// A point of the poly (barycentric a, b), moved off it along the normal.
static void poly_point(const MeshPoly* q, double a, double b, double off, double* out) {
    const CcCoord3d &p0 = q->p[0]->p, &p1 = q->p[1]->p, &p2 = q->p[2]->p;
    const double c = 1 - a - b;
    out[0] = c * p0.x + a * p1.x + b * p2.x + off * q->normal.x;
    out[1] = c * p0.y + a * p1.y + b * p2.y + off * q->normal.y;
    out[2] = c * p0.z + a * p1.z + b * p2.z + off * q->normal.z;
}
// Mesh space to world space: pos + M^T l (M = rotation x scale, so
// M^T M = scale^2: the inverse of m (p - pos) / scale^2).
static CcCoord3d to_world(const MeshView& m, const double* l) {
    const float* M = m.rot;
    double w[3];
    for (int k = 0; k < 3; ++k) w[k] = (&m.pos.x)[k] + M[k] * l[0] + M[3 + k] * l[1] + M[6 + k] * l[2];
    return {(float)w[0], (float)w[1], (float)w[2]};
}
static CcCoord3d dir_to_world(const MeshView& m, const double* l) {
    const float* M = m.rot;
    double w[3];
    for (int k = 0; k < 3; ++k) w[k] = M[k] * l[0] + M[3 + k] * l[1] + M[6 + k] * l[2];
    return {(float)w[0], (float)w[1], (float)w[2]};
}

static void gen_mesh_case(int op, MeshCase& mc) {
    rand_words(mc.a, 26);
    rand_words(mc.b, 26);
    mc.chain = (int)(rnd() % 4);
    mc.obj = g_mesh_objs[rnd() % (u32)g_nmesh_objs];
    mc.follow = rnd() & 1;
    mc.npolys = 0;
    switch (op) {
    case MS_INIT:
        if (rnd() % 8 == 0) {
            for (int k = 0; k < 9; ++k) mc.v[k] = gen_float();
        } else {
            gen_triangles(mc, 1);
        }
        break;
    case 15:  // PhMesh::~PhMesh: polys in each mesh
    case 19:  // PhWorld::~PhWorld: meshes
    case MS_ADDPOLY:
        gen_triangles(mc, op == MS_ADDPOLY ? 1 + (int)(rnd() % 48) : (int)(rnd() % 5));
        break;
    case MS_REFRESH:
        if (rnd() % 4 == 0) mc.obj = nullptr;
        break;
    case MS_SEGMENT:
    case MS_SPHERE:
    case MS_W_SEGMENT:
    case MS_W_SPHERE:
    case MS_BOX:
    case MS_BOX_LIST:
    case MS_W_BOX:
    case MS_W_BOX_LIST: {
        mc.scen = (int)(rnd() % kMeshScenarios);
        const MeshScenario& sc = g_scen[mc.scen];
        mc.mesh = (int)(rnd() % (u32)sc.n);
        // Find the poly in the stored image (pointers are arena addresses).
        const unsigned char* img = g_scen_store + sc.off;
        auto at = [&](const void* p) { return img + ((const unsigned char*)p - g_arena); };
        const MeshView& m = *(const MeshView*)at(sc.mesh[mc.mesh]);
        int npoly = 0;
        for (const MeshPoly* q = m.polys; q; q = ((const MeshPoly*)at(q))->next) ++npoly;
        const MeshPoly* q = m.polys;
        for (int i = (int)(rnd() % (u32)npoly); i > 0; --i) q = ((const MeshPoly*)at(q))->next;
        // A copy of the poly with its points read from the image.
        MeshPoly qq = *(const MeshPoly*)at(q);
        MeshPoint pts[3];
        for (int j = 0; j < 3; ++j) pts[j] = *(const MeshPoint*)at(qq.p[j]), qq.p[j] = &pts[j];
        double a = unit() * 1.2 - 0.1, b = unit() * 1.2 - 0.1;
        const u32 where = rnd() % 4;  // inside, on an edge, at a vertex, anywhere
        if (where == 1) b = 0;
        if (where == 2) a = (rnd() & 1), b = 0;
        double ext = 0;
        for (int j = 0; j < 3; ++j) {
            const double dx = pts[j].p.x - pts[0].p.x, dy = pts[j].p.y - pts[0].p.y, dz = pts[j].p.z - pts[0].p.z;
            const double e = __builtin_sqrt(dx * dx + dy * dy + dz * dz);
            if (e > ext) ext = e;
        }
        ext += 0.1;
        double l[3], t[3];
        if (op >= MS_BOX) {
            // A box near the poly (mesh space), three in four touching its
            // plane within 5% of the box's reach along the normal.
            poly_point(&qq, a, b, 0, t);
            if (where == 3) {
                double d[3];
                rand_dir(d);
                for (int k = 0; k < 3; ++k) t[k] += d[k] * ext * unit();
            }
            float rot[9];
            gen_rotation(rot, 1);
            double rows[3][3], reach = 0;
            for (int i = 0; i < 3; ++i) {
                const double e = ext * (0.03 + 0.6 * unit());
                for (int k = 0; k < 3; ++k) rows[i][k] = rot[3 * i + k] * e;
                reach += __builtin_fabs(rows[i][0] * qq.normal.x + rows[i][1] * qq.normal.y + rows[i][2] * qq.normal.z);
            }
            const double off = (rnd() % 4) ? reach * (0.95 + 0.1 * unit()) : reach * 2 * unit();
            const double sgn = (rnd() & 1) ? 1 : -1;
            const double n3[3] = {qq.normal.x, qq.normal.y, qq.normal.z};
            for (int k = 0; k < 3; ++k) l[k] = t[k] + n3[k] * off * sgn;
            const CcCoord3d c = to_world(m, l);
            for (int i = 0; i < 3; ++i) {
                const CcCoord3d r = dir_to_world(m, rows[i]);
                mc.srt[3 * i] = r.x, mc.srt[3 * i + 1] = r.y, mc.srt[3 * i + 2] = r.z;
            }
            mc.srt[9] = bits(rnd()), mc.srt[10] = bits(rnd());
            mc.srt[11] = c.x, mc.srt[12] = c.y, mc.srt[13] = c.z;
            if (rnd() % 40 == 0) mc.srt[rnd() % 14] = (rnd() & 1) ? 0.0f : special();
            break;
        }
        const bool sphere = op == MS_SPHERE || op == MS_W_SPHERE;
        const double rr = ext * (0.02 + 0.5 * unit());
        poly_point(&qq, a, b, sphere ? (unit() * 2 - 1) * rr * 1.5 : 0, t);
        if (where == 3) {
            double d[3];
            rand_dir(d);
            for (int k = 0; k < 3; ++k) t[k] += d[k] * ext * unit();
        }
        if (sphere) {
            for (int k = 0; k < 3; ++k) l[k] = t[k];
            mc.r = (rnd() % 30) ? bits_of((float)rr) : (rnd() & 1) ? 0 : bits_of(special());
        } else {
            double d[3];
            rand_dir(d);
            if (rnd() & 1)  // along the normal
                d[0] = qq.normal.x * ((rnd() & 1) ? 1 : -1), d[1] = qq.normal.y, d[2] = qq.normal.z;
            const double before = ext * (0.1 + unit()), len = before * (0.5 + 2 * unit());
            for (int k = 0; k < 3; ++k) l[k] = t[k] - d[k] * before, t[k] = d[k] * len;
            mc.r = (rnd() % 4) ? 0x7f7fffffu : bits_of(uniform(0, 2));
        }
        if (op == MS_W_SEGMENT || op == MS_W_SPHERE) {
            const MeshView& mm = m;
            mc.p = to_world(mm, l);
            mc.d = dir_to_world(mm, t);
        } else {
            mc.p = {(float)l[0], (float)l[1], (float)l[2]};
            mc.d = {(float)t[0], (float)t[1], (float)t[2]};
        }
        if (rnd() % 40 == 0) mc.p = {gen_float(), gen_float(), gen_float()};
        break;
    }
    default:
        break;
    }
}

struct MeshApi {
    const void* fn[MS_COUNT];
    bool load(void* m) {
        for (int i = 0; i < MS_COUNT; ++i)
            if (!(fn[i] = GetProcAddress(m, kMeshNames[i]))) return false;
        return true;
    }
};

// The port's destructor: the same deletes, in the same order (each object's
// children first, then the object), as the deleting destructors make.
static void port_destroy(u32* p, int cls) {
    p[0] = g_mesh_vft[2][cls];
    static const int kids[5][4][2] = {{{0x10, MC_POINT}}, {{0x20, MC_EDGE}}, {{0x40, MC_POLY}},
                                      {{0x60, MC_MESH}, {0x54, MC_POLY}, {0x58, MC_EDGE}, {0x5c, MC_POINT}},
                                      {{0x04, MC_MESH}}};
    for (const auto& k : kids[cls]) {
        if (!k[0]) break;
        u32* c = *(u32**)((char*)p + k[0]);
        if (!c) continue;
        port_destroy(c, k[1]);
        hook_delete(c);
    }
}

// The test's mesh with n triangles from v (the port's AddPoly, the variant's vftables).
static MeshView* test_mesh(const float* v, int n) {
    MeshView* m = MeshTestEnv::new_mesh();
    for (int t = 0; t < n; ++t) MTL::add_poly(*m, v + 9 * t);
    return m;
}

static u32 g_mesh_ret;  // the last run's result (hit counts)

// One run: api = a DLL (g_mv 0 or 1) or null for the port (g_mv 2).
template <class X>
static int mesh_run(const MeshApi* api, int op, const MeshCase& mc, u32* out) {
    using MC = MeshColl<X, MeshTestEnv>;
    const void* fn = api ? api->fn[op] : nullptr;
    u32 ret = 0;
    CollidedPolyList* list = nullptr;
    if (op < MS_INIT) {
        const int cls = op / 4, kind = op % 4;
        const u32 words = kMeshSize[cls] / 4;
        arena_reset();
        g_arena_on = true;
        u32* a = MeshTestEnv::obj(cls);
        if (kind == 3) {  // destructor: a list (meshes with polys)
            if (cls == MC_MESH || cls == MC_WORLD) {
                if (cls == MC_WORLD) memcpy(a + 1, mc.a + 1, (words - 1) * 4);
                else MTL::mesh_init(*(MeshView*)a);
                u32* prev = a;
                for (int i = 0; i < mc.chain; ++i) {
                    MeshView* m = test_mesh(mc.v, mc.npolys);
                    if (prev == a && cls == MC_WORLD) ((WorldView*)a)->meshes = m;
                    else ((MeshView*)prev)->next = m;
                    prev = (u32*)m;
                }
                if (cls == MC_MESH) {
                    for (int t = 0; t < mc.npolys; ++t) MTL::add_poly(*(MeshView*)a, mc.v + 9 * t);
                } else if (!mc.chain) {
                    ((WorldView*)a)->meshes = nullptr;
                }
            } else {
                memcpy(a + 1, mc.a + 1, (words - 1) * 4);
                const u32 next = kMeshSize[cls] - 4;
                u32* prev = a;
                for (int i = 0; i < mc.chain; ++i) {
                    u32* o = MeshTestEnv::obj(cls);
                    memcpy(o + 1, mc.b + 1, (words - 1) * 4);
                    *(u32**)((char*)prev + next) = o;
                    prev = o;
                }
                *(u32**)((char*)prev + next) = nullptr;
            }
            if (fn) call_thiscall(fn, a, nullptr, 0, nullptr);
            else port_destroy(a, cls);
        } else if (kind == 0) {  // constructor on garbage
            memcpy(a, mc.a, words * 4);
            if (fn) {
                ret = call_thiscall(fn, a, nullptr, 0, nullptr) == (u32)a;
            } else {
                a[0] = g_mesh_vft[2][cls];
                if (cls == MC_MESH) MC::mesh_init(*(MeshView*)a);
                else if (cls == MC_WORLD) ((WorldView*)a)->meshes = nullptr, ((WorldView*)a)->unknown_1c = 0;
                else a[words - 1] = 0;
                ret = 1;
            }
        } else {  // copy constructor / operator=
            u32* b = MeshTestEnv::obj(cls);
            memcpy(a + (kind == 1 ? 0 : 1), mc.a + (kind == 1 ? 0 : 1), (words - (kind == 1 ? 0 : 1)) * 4);
            memcpy(b + 1, mc.b + 1, (words - 1) * 4);
            if (fn) {
                const u32 x = (u32)b;
                ret = call_thiscall(fn, a, &x, 1, nullptr) == (u32)a;
            } else {
                for (u32 i = 1; i < words; ++i)
                    if (!(cls == MC_EDGE && i == 7)) a[i] = b[i];
                if (cls == MC_EDGE) ((unsigned char*)a)[0x1c] = ((unsigned char*)b)[0x1c];
                if (kind == 1) a[0] = g_mesh_vft[2][cls];
                ret = 1;
            }
        }
        g_arena_on = false;
    } else if (op <= MS_CPM_OBJ) {
        arena_reset();
        g_arena_on = true;
        switch (op) {
        case MS_INIT: {
            u32* q = MeshTestEnv::obj(MC_POLY);
            memcpy(q + 1, mc.a + 1, 0x40);
            if (fn) {
                u32 x[9];
                memcpy(x, mc.v, 36);
                call_thiscall(fn, q, x, 9, nullptr);
            } else {
                MC::poly_init(*(MeshPoly*)q, mc.v, mc.v + 3, mc.v + 6);
            }
            break;
        }
        case MS_ADDPOLY: {
            MeshView* m = MeshTestEnv::new_mesh();
            for (int t = 0; t < mc.npolys; ++t) {
                if (fn) {
                    u32 x[9];
                    memcpy(x, mc.v + 9 * t, 36);
                    call_thiscall(fn, m, x, 9, nullptr);
                } else {
                    MC::add_poly(*m, mc.v + 9 * t);
                }
            }
            break;
        }
        case MS_REFRESH: {
            MeshView* m = MeshTestEnv::new_mesh();
            memcpy(m->rot, mc.a, 14 * 4);
            m->node = mc.obj;
            if (fn) call_thiscall(fn, m, nullptr, 0, nullptr);
            else MC::refresh(*m);
            break;
        }
        case MS_ADDMESH: {
            u32* w = MeshTestEnv::obj(MC_WORLD);
            u32* m = MeshTestEnv::obj(MC_MESH);
            memcpy(w + 1, mc.a + 1, 0x1c);
            memcpy(m + 1, mc.b + 1, 0x64);
            if (fn) {
                const u32 x = (u32)m;
                call_thiscall(fn, w, &x, 1, nullptr);
            } else {
                ((MeshView*)m)->next = ((WorldView*)w)->meshes;
                ((WorldView*)w)->meshes = (MeshView*)m;
            }
            break;
        }
        case MS_CPM_MESH: {
            char* mesh = *(char**)(mc.obj + 0x118);
            ret = fn ? call_thiscall(fn, mesh, nullptr, 0, nullptr) : (u32)MC::create_from_mesh(mesh);
            break;
        }
        case MS_CPM_OBJ: {
            const u32 x = (u32)mc.follow;
            ret = fn ? call_thiscall(fn, mc.obj, &x, 1, nullptr) : (u32)MC::create_from_object(mc.obj, mc.follow != 0);
            break;
        }
        default:
            break;
        }
        g_arena_on = false;
    } else {
        const MeshScenario& sc = g_scen[mc.scen];
        load_scenario(sc);
        MeshView* m = sc.mesh[mc.mesh];
        WorldView* w = sc.world;
        alignas(16) static float srt[14];
        memcpy(srt, mc.srt, sizeof srt);
        alignas(16) static CcCoord3d p, d;
        p = mc.p, d = mc.d;
        float r;
        memcpy(&r, &mc.r, 4);
        switch (op) {
        case MS_SEGMENT:
            memcpy(&w->t, &mc.r, 4);
            if (fn) {
                const u32 x[3] = {(u32)&p, (u32)&d, (u32)w};
                ret = call_thiscall(fn, m, x, 3, nullptr);
            } else {
                ret = (u32)MC::mesh_segment(*m, p, d, *w);
            }
            break;
        case MS_SPHERE:
            if (fn) {
                const u32 x[2] = {(u32)&p, mc.r};
                ret = call_thiscall(fn, m, x, 2, nullptr);
            } else {
                ret = (u32)MC::mesh_sphere(*m, p, r);
            }
            break;
        case MS_W_SEGMENT:
            if (fn) {
                u32 x[6];
                memcpy(x, &p, 12);
                memcpy(x + 3, &d, 12);
                ret = call_thiscall(fn, w, x, 6, nullptr);
            } else {
                ret = (u32)MC::world_segment(*w, p, d);
            }
            break;
        case MS_W_SPHERE:
            if (fn) {
                const u32 x[2] = {(u32)&p, mc.r};
                ret = call_thiscall(fn, w, x, 2, nullptr);
            } else {
                ret = (u32)MC::world_sphere(*w, p, r);
            }
            break;
        case MS_BOX:
        case MS_W_BOX: {
            const u32 x = (u32)srt;
            void* self = op == MS_BOX ? (void*)m : (void*)w;
            if (fn) ret = call_thiscall(fn, self, &x, 1, nullptr);
            else if (op == MS_BOX) ret = (u32)MC::mesh_box(*m, *(const CcSRT*)srt);
            else ret = (u32)MC::world_box(*w, *(const CcSRT*)srt);
            break;
        }
        case MS_BOX_LIST:
            list = MeshTestEnv::new_poly_list();
            if (fn) {
                const u32 x[2] = {(u32)srt, (u32)list};
                call_thiscall(fn, m, x, 2, nullptr);
            } else {
                MC::mesh_box_list(*m, *(const CcSRT*)srt, list);
            }
            ret = (u32)list->count;
            break;
        case MS_W_BOX_LIST:
            if (fn) {
                const u32 x = (u32)srt;
                list = (CollidedPolyList*)call_thiscall(fn, w, &x, 1, nullptr);
            } else {
                list = MC::world_box_list(*w, *(const CcSRT*)srt);
            }
            ret = list ? (u32)list->count : 0;
            break;
        default:
            break;
        }
    }
    g_mesh_ret = ret;
    int k = mesh_snapshot(out);
    out[k++] = ret;
    if (op == MS_BOX_LIST || op == MS_W_BOX_LIST) {  // the list and its polys (the fields the call writes)
        const int k0 = k;
        out[k++] = (u32)list;
        if (list) {
            out[k++] = (u32)list->head;
            for (CollidedPoly* p = list->head; p && k < (1 << 19) - 64; p = p->next) {
                memcpy(&out[k], (const u32*)p + 1, 0x64);
                k += 25;
                out[k++] = (u32)p->unknown_88;
            }
            vdelete(list);
        }
        for (int i = k0; i < k; ++i) out[i] = norm_pool(out[i]);
    }
    return k;
}

static int run_meshes(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    static MeshApi api[2];
    bool any = false;
    for (int op = 0; op < MS_COUNT; ++op) {
        const void* fo = GetProcAddress(orig, kMeshNames[op]);
        const void* fn = GetProcAddress(ours, kMeshNames[op]);
        if (fo && fn && fo != fn && (!filter || filter_hit(kMeshLabels[op], filter))) any = true;
    }
    if (!any) return 0;
    if (!api[0].load(orig) || !api[1].load(ours)) {
        printf("%-42s missing exports\n", "PhMesh");
        return 1;
    }
    if (!load_scene(orig) || !find_pools(orig, ours)) {
        printf("%-42s scene not loaded: skipped\n", "PhMesh");
        return 1;
    }
    if (!hook_heap(orig, ours)) {
        printf("%-42s msvcrt operator new/delete imports not found: skipped\n", "PhMesh");
        return 1;
    }
    void* const dll[2] = {orig, ours};
    for (int d = 0; d < 2; ++d)
        for (int c = 0; c < 5; ++c) g_mesh_vft[d][c] = (u32)GetProcAddress(dll[d], kMeshVft[c]);
    for (int d = 0; d < 2; ++d)
        for (int c = 0; c < 5; ++c) g_mesh_other_vft[d][c] = (u32)GetProcAddress(dll[d], kMeshOtherVft[c]);
    for (int c = 0; c < 5; ++c) g_mesh_vft[2][c] = 0xe0000000u | (u32)c;
    find_mesh_objects();
    if (!g_nmesh_objs) return 1;
    {
        const u64 saved = g_rng;
        g_rng = 0x5ce7a110u;
        build_scenarios();
        g_rng = saved;
    }
    int failures = 0;
    for (int op = 0; op < MS_COUNT; ++op) {
        if (filter && !filter_hit(kMeshLabels[op], filter)) continue;
        const void* fo = api[0].fn[op];
        const void* fn = api[1].fn[op];
        if (fo == fn) continue;
        printf("%-42s ", kMeshLabels[op]);
        fflush(nullptr);
        g_rng = 0x3e54u ^ cw ^ ((u64)op << 40);
        Stat sd = {}, s2 = {}, s1 = {};
        int shown = 0, hits = 0;
        const int n = op >= MS_SEGMENT ? iterations : op >= MS_CPM_MESH ? iterations / 50 : iterations / 10;
        const bool fp = mesh_op_fp(op);
        for (int it = 0; it < n; ++it) {
            gen_mesh_case(op, g_mc);
            static u32 wa[1 << 19], wb[1 << 19], wx[1 << 19], wy[1 << 19];
            set_cw(cw);
            g_mv = 0;
            const int na = mesh_run<long double>(&api[0], op, g_mc, wa);
            if (op >= MS_SEGMENT && g_mesh_ret) ++hits;
            if (op == MS_SPHERE || op == MS_W_SPHERE || op >= MS_BOX) {  // coverage, with the port
                g_mv = 2, g_count_notes = true;
                mesh_run<long double>(nullptr, op, g_mc, wx);
                g_mv = 0, g_count_notes = false;
            }
            if (fpu_tags() != 0xffff) ++sd.leaks, fpu_reset(cw);
            g_mv = 1;
            use_pools(1);
            const int nb = mesh_run<long double>(&api[1], op, g_mc, wb);
            use_pools(0);
            if (fpu_tags() != 0xffff) ++sd.leaks, fpu_reset(cw);
            g_mv = 2;
            int nx = 0, ny = 0;
            if (fp) {
                nx = mesh_run<double>(nullptr, op, g_mc, wx);
                ny = mesh_run<float>(nullptr, op, g_mc, wy);
            } else {
                nx = mesh_run<long double>(nullptr, op, g_mc, wx);
            }
            set_cw(cw);
            arena_reset();
            const Diff dd = con_diff(wa, na, wb, nb);
            add(sd, dd);
            add(s2, con_diff(wa, na, wx, nx));
            if (fp) add(s1, con_diff(wa, na, wy, ny));
            if (!dd.exact && shown < examples) {
                ++shown;
                printf("  mismatch %d (%d vs %d words):\n", it, na, nb);
                if (op == MS_INIT || op == MS_ADDPOLY) {
                    printf("    v");
                    for (int i = 0; i < 9 * (op == MS_INIT ? 1 : g_mc.npolys) && i < 72; ++i) printf(" %08x", bits_of(g_mc.v[i]));
                    printf("\n");
                }
                if (op >= MS_SEGMENT)
                    printf("    scen %d mesh %d p %08x %08x %08x d %08x %08x %08x r %08x\n", g_mc.scen, g_mc.mesh,
                           bits_of(g_mc.p.x), bits_of(g_mc.p.y), bits_of(g_mc.p.z), bits_of(g_mc.d.x),
                           bits_of(g_mc.d.y), bits_of(g_mc.d.z), g_mc.r);
                for (int i = 0, n = 0; i < na && i < nb && n < 8; ++i)
                    if (wa[i] != wb[i]) {
                        printf("    word %d (arena +%x): %08x vs %08x\n", i, i * 4, wa[i], wb[i]);
                        ++n;
                    }
            }
        }
        const bool ok = sd.exact == sd.n && !sd.leaks;
        if (!ok) ++failures;
        printf("%8u %12s", sd.n, ok ? "exact" : sd.leaks ? "LEAK" : "DIFF");
        if (fp)
            printf(" %9.4f%% %6u %6I64d %9.4f%% %6u %6I64d", 100.0 * s2.exact / s2.n, s2.over1, s2.max_ulp,
                   100.0 * s1.exact / s1.n, s1.over1, s1.max_ulp);
        else
            printf(" %22s %22s", s2.exact == s2.n ? "(no floats) port ok" : "port DIFF", "");
        if (op >= MS_SEGMENT) printf("  (%d true)", hits);
        printf("\n");
        if (op == MS_SPHERE || op == MS_W_SPHERE)
            printf("  deepest contact: front face %u, back face %u, edge %u, point %u (updates)\n", g_mesh_notes[0],
                   g_mesh_notes[1], g_mesh_notes[2], g_mesh_notes[3]);
        if (op >= MS_BOX) {
            const int base = (op == MS_BOX || op == MS_W_BOX) ? 4 : 18;
            printf("  separated by: plane %u, box axes %u %u %u, crosses", g_mesh_notes[base], g_mesh_notes[base + 1],
                   g_mesh_notes[base + 2], g_mesh_notes[base + 3]);
            for (int i = 4; i < 13; ++i) printf(" %u", g_mesh_notes[base + i]);
            printf("; overlaps %u (polys)\n", g_mesh_notes[base + 13]);
        }
        for (u32& c : g_mesh_notes) c = 0;
        fflush(nullptr);
    }
    return failures;
}
