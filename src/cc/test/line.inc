// Included by ccdiff.cpp. PhLine (docs/port/cc-replacement.md, "Step 3.3") on a real
// town: the original Cc.dll loads the scene the way Pickup.exe does
// (CcRoom::LoadScene on a CcWorld, no renderer: a GtTextureGroup without search
// paths, so no texture is loaded), and every variant queries that same scene.
// The segments are built from the rooms' BSP polygons so that most of them hit
// or graze something: through a polygon along its normal (both ways), through
// it at an angle, between two polygons, across rooms, around objects with a
// dynamic BSP, degenerate ones (zero length, starting on a plane) and random
// floats. Compared: the whole PhLine after the call and the result.

#include "../ph_impl.h"

// PUE1 and PUE2 have no Country: their scene tests load Suburb (PUE2's Cc.dll is
// PT-BR's code, so only the town differs from PT-BR's run).
#if defined(PUX_PUE1) || defined(PUX_PUE2)
static const char* kScenePath = "Towns\\Suburb\\suburb-express.ccf";
#else
static const char* kScenePath = "Towns\\Country\\country-express.ccf";
#endif

struct SceneRoom {
    CcRoom* room;
    int n0, n1;  // its BSP nodes (static and portal trees) in g_nodes
    float lo[3], hi[3];
};
static const int kMaxRooms = 256, kMaxNodes = 1 << 18, kMaxDyn = 1024;
static SceneRoom g_rooms[kMaxRooms];
static int g_nrooms, g_nnodes, g_ndyn, g_room_with_nodes[kMaxRooms], g_nrwn;
static BspNode* g_nodes[kMaxNodes];
static char* g_dyn[kMaxDyn];  // objects with an enabled dynamic BSP
static int g_dyn_room[kMaxDyn];
static bool g_scene_tried, g_scene_ok;

// The original's functions the collision code calls (ph_impl.h's Env).
static int(__thiscall* g_portal_type)(CcObjPolygon*);
static CcRoom*(__thiscall* g_portal_room)(CcObjPolygon*);
static bool(__thiscall* g_object_visible)(CcObjPolygon*);
static bool(__thiscall* g_world_relation)(char*);
static long double(__thiscall* g_current_radius)(char*);
static void*(__cdecl* g_new_poly_list)(unsigned);
static void*(__cdecl* g_new_room)(unsigned);
static void*(__cdecl* g_new_poly)(unsigned);
static void*(__thiscall* g_poly_list_ctor)(void*);
static void*(__thiscall* g_room_ctor)(void*, CcRoom*, void**);
static void*(__thiscall* g_poly_ctor)(void*, void*);
static u32 g_best_axis[16][2];  // GetCollisionAndBestFree's winning axes (coverage runs)
static bool g_count_axes;
struct TestEnv {
    static int portal_type(CcObjPolygon* p) { return g_portal_type(p); }
    static CcRoom* portal_room(CcObjPolygon* p) { return g_portal_room(p); }
    static bool object_visible(CcObjPolygon* p) { return g_object_visible(p); }
    static void world_relation(char* o) { g_world_relation(o); }
    static long double current_radius(char* o) { return g_current_radius(o); }
    static CollidedPolyList* new_poly_list() { return (CollidedPolyList*)g_poly_list_ctor(g_new_poly_list(0x48)); }
    static CollidedRoom* new_room(CcRoom* r, Ptr32<CollidedRoom>* head) {
        return (CollidedRoom*)g_room_ctor(g_new_room(0x10), r, (void**)head);
    }
    static CollidedPoly* new_poly(CollidedPolyList* l) { return (CollidedPoly*)g_poly_ctor(g_new_poly(0x8c), l); }
    static void best_axis(int id, bool flip) {
        if (g_count_axes) ++g_best_axis[id & 15][flip];
    }
};

static void grow(SceneRoom& r, const CcCoord3d& v) {
    const float p[3] = {v.x, v.y, v.z};
    for (int k = 0; k < 3; ++k) {
        if (p[k] < r.lo[k]) r.lo[k] = p[k];
        if (p[k] > r.hi[k]) r.hi[k] = p[k];
    }
}

static void collect(BspNode* n, SceneRoom& r) {
    if (!n || g_nnodes >= kMaxNodes) return;
    g_nodes[g_nnodes++] = n;
    for (BspNodePoly* p = n->polys; p; p = p->next) {
        const CcCoord3d v1 = {p->v0.x + p->e1.x, p->v0.y + p->e1.y, p->v0.z + p->e1.z};
        grow(r, p->v0);
        grow(r, v1);
        grow(r, {v1.x + p->e2.x, v1.y + p->e2.y, v1.z + p->e2.z});
    }
    collect(n->neg, r);
    collect(n->pos, r);
}

static void add_room(CcRoom* room) {
    if (g_nrooms >= kMaxRooms) return;
    SceneRoom& r = g_rooms[g_nrooms];
    r.room = room;
    r.n0 = g_nnodes;
    for (int k = 0; k < 3; ++k) r.lo[k] = 3e38f, r.hi[k] = -3e38f;
    for (BspTree* t = RoomView::static_bsp(room); t; t = t->next) collect(t->root, r);
    for (BspTree* t = RoomView::portal_bsp(room); t; t = t->next) collect(t->root, r);
    r.n1 = g_nnodes;
    if (r.n1 > r.n0) g_room_with_nodes[g_nrwn++] = g_nrooms;
    for (char* o = RoomView::dynamic_objects(room); o && g_ndyn < kMaxDyn; o = ObjectView::next_dynamic(o))
        if (ObjectView::dynamic_bsp_enabled(o) && ObjectView::dynamic_bsp(o)) {
            g_world_relation(o);
            g_dyn_room[g_ndyn] = g_nrooms;
            g_dyn[g_ndyn++] = o;
        }
    ++g_nrooms;
}

// Loads the town once (into the original's world; never freed).
static bool load_scene(void* orig) {
    if (g_scene_tried) return g_scene_ok;
    g_scene_tried = true;
    const void* world_ctor = GetProcAddress(orig, "??0CcWorld@@QAE@XZ");
    const void* group_ctor = GetProcAddress(orig, "??0GtTextureGroup@@QAE@PAVGtDevice@@@Z");
    const void* load = GetProcAddress(orig, "?LoadScene@CcRoom@@QAEPAVCcLoadedScene@@PADPAVGtTextureGroup@@HPAVCcCallback@@@Z");
    const void* first = GetProcAddress(orig, "?GetFirstRoom@CcWorld@@QAEPAVCcRoom@@XZ");
    const void* next = GetProcAddress(orig, "?GetNextRoom@CcRoom@@QAEPAV1@XZ");
    *(const void**)&g_portal_type = GetProcAddress(orig, "?GetPortalType@CcObjPolygon@@QAE?AW4CC_PORTALTYPE@@XZ");
    *(const void**)&g_portal_room = GetProcAddress(orig, "?GetPortalRoom@CcObjPolygon@@QAEPAVCcRoom@@XZ");
    *(const void**)&g_object_visible = GetProcAddress(orig, "?GetObjectVisible@CcObjPolygon@@QAE_NXZ");
    *(const void**)&g_world_relation = GetProcAddress(orig, "?GetWorldRelation@CcSrtNode@@QAE_NXZ");
    *(const void**)&g_current_radius = GetProcAddress(orig, "?GetCurrentRadius@CcObject@@QAEMXZ");
    *(const void**)&g_new_poly_list = GetProcAddress(orig, "??2PhCollidedPolyList@@SAPAXI@Z");
    *(const void**)&g_new_room = GetProcAddress(orig, "??2PhCollidedRoom@@SAPAXI@Z");
    *(const void**)&g_new_poly = GetProcAddress(orig, "??2PhCollidedPoly@@SAPAXI@Z");
    *(const void**)&g_poly_list_ctor = GetProcAddress(orig, "??0PhCollidedPolyList@@QAE@XZ");
    *(const void**)&g_room_ctor = GetProcAddress(orig, "??0PhCollidedRoom@@QAE@PAVCcRoom@@AAPAV0@@Z");
    *(const void**)&g_poly_ctor = GetProcAddress(orig, "??0PhCollidedPoly@@QAE@PAVPhCollidedPolyList@@@Z");
    if (!g_new_poly_list || !g_new_room || !g_new_poly || !g_poly_list_ctor || !g_room_ctor || !g_poly_ctor) return false;
    if (!world_ctor || !group_ctor || !load || !first || !next || !g_portal_type || !g_portal_room ||
        !g_object_visible || !g_world_relation || !g_current_radius)
        return false;
    printf("loading %s\n", kScenePath);
    fflush(nullptr);
    void* world = cc_new(0x100);
    memset(world, 0, 0x100);
    call_thiscall(world_ctor, world, nullptr, 0, nullptr);
    void* group = cc_new(0x18);
    const u32 no_device = 0;
    call_thiscall(group_ctor, group, &no_device, 1, nullptr);
    const u32 args[4] = {(u32)kScenePath, (u32)group, 0, 0};
    if (!call_thiscall(load, world, args, 4, nullptr)) {
        printf("could not load %s (run ccdiff in the game folder)\n", kScenePath);
        return false;
    }
    // No object on the disc has a dynamic BSP; the game creates and enables
    // them at run time (Pickup.exe imports CreateDynamicBsp and
    // EnableDynamicBsp). Do the same for some of the town's objects, with the
    // original's own code: CreateDynamicBsp (vftable slot 4) builds the tree
    // in the mesh's space, SetRoom (slot 1) to the world and back puts the
    // object on its room's dynamic list (as LoadScene does), EnableDynamicBsp
    // (slot 5) sets +0x164.
    static CcRoom* rooms[kMaxRooms];
    int nrooms = 0;
    rooms[nrooms++] = (CcRoom*)world;
    for (u32 r = call_thiscall(first, world, nullptr, 0, nullptr); r && nrooms < kMaxRooms;
         r = call_thiscall(next, (void*)r, nullptr, 0, nullptr))
        rooms[nrooms++] = (CcRoom*)r;
    static char* picked[64];
    static CcRoom* picked_room[64];
    int npicked = 0, seen = 0;
    for (int i = 0; i < nrooms; ++i)
        for (char* o = *(char**)((char*)rooms[i] + 8); o && npicked < 64; o = *(char**)(o + 0x104)) {
            char* mesh = *(char**)(o + 0x118);
            const int polys = mesh ? *(int*)(mesh + 0x118) : 0;
            if (polys < 4 || polys > 300 || *(void**)(o + 0x144) || (seen++ % 7)) continue;
            picked_room[npicked] = rooms[i];
            picked[npicked++] = o;
        }
    for (int i = 0; i < npicked; ++i) {
        char* o = picked[i];
        const u32* vft = *(const u32**)o;
        const u32 no = 0, to_world[2] = {(u32)world, 0}, back[2] = {(u32)picked_room[i], 0};
        call_thiscall((const void*)vft[4], o, &no, 1, nullptr);
        call_thiscall((const void*)vft[1], o, to_world, 2, nullptr);
        call_thiscall((const void*)vft[1], o, back, 2, nullptr);
        call_thiscall((const void*)vft[5], o, &no, 1, nullptr);
    }
    for (int i = 0; i < nrooms; ++i) add_room(rooms[i]);
    int polys = 0;
    for (int i = 0; i < g_nnodes; ++i)
        for (BspNodePoly* p = g_nodes[i]->polys; p; p = p->next) ++polys;
    printf("scene: %d rooms (%d with BSPs), %d BSP nodes, %d node polygons, %d objects with a dynamic BSP\n",
           g_nrooms, g_nrwn, g_nnodes, polys, g_ndyn);
    fflush(nullptr);
    g_scene_ok = g_nrwn > 0;
    return g_scene_ok;
}

// ---- cases ----------------------------------------------------------------

enum LineOp { L_CTOR, L_ASSIGN, L_TRACE, L_BSP, L_PORTAL, L_COUNT };
static const char* const kLineLabels[L_COUNT] = {"PhLine::PhLine", "PhLine::operator=", "PhLine::TraceBspNode",
                                                 "PhLine::GetBspCollision", "PhLine::GetPortalBspCollision"};

struct LineCase {
    u32 line[19];  // the PhLine before the call
    u32 src[19];   // operator='s source
    BspNode* node;
    float ta, tb;
};
static float g_rot[9];  // TraceBspNode with a rotation (as for a dynamic BSP)

static void point_in(const SceneRoom& r, double f, CcCoord3d& v) {
    float p[3];
    for (int k = 0; k < 3; ++k) {
        const double ext = (double)r.hi[k] - r.lo[k];
        p[k] = (float)(r.lo[k] - ext * f + ext * (1 + 2 * f) * unit());
    }
    v = {p[0], p[1], p[2]};
}

static BspNodePoly* pick_poly(const SceneRoom& r, BspNode** node) {
    BspNode* n = g_nodes[r.n0 + (int)(rnd() % (u32)(r.n1 - r.n0))];
    if (node) *node = n;
    int count = 0;
    for (BspNodePoly* p = n->polys; p; p = p->next) ++count;
    if (!count) return nullptr;
    BspNodePoly* p = n->polys;
    for (int k = (int)(rnd() % (u32)count); k > 0; --k) p = p->next;
    return p;
}

static void gen_segment(const SceneRoom& r, CcCoord3d& s, CcCoord3d& e) {
    double ext = 0;
    for (int k = 0; k < 3; ++k) ext = (double)r.hi[k] - r.lo[k] > ext ? (double)r.hi[k] - r.lo[k] : ext;
    const u32 k = rnd() % 100;
    BspNodePoly* p = pick_poly(r, nullptr);
    if (!p || k >= 92) {  // random floats
        s = {gen_float(), gen_float(), gen_float()};
        e = {gen_float(), gen_float(), gen_float()};
        return;
    }
    // A point inside the triangle (barycentric), and the triangle's normal.
    double a = unit(), b = unit();
    if (a + b > 1) a = 1 - a, b = 1 - b;
    const double c[3] = {p->v0.x + (a + b) * p->e1.x + b * p->e2.x, p->v0.y + (a + b) * p->e1.y + b * p->e2.y,
                         p->v0.z + (a + b) * p->e1.z + b * p->e2.z};
    const double n[3] = {p->normal.x, p->normal.y, p->normal.z};
    if (k < 40) {  // along the normal, through the polygon (half the time from its back side)
        const double d0 = ext * 0.05 * unit() + 1e-3, d1 = ext * 0.05 * unit() + 1e-3, sg = (rnd() & 1) ? 1 : -1;
        s = {(float)(c[0] - sg * n[0] * d0), (float)(c[1] - sg * n[1] * d0), (float)(c[2] - sg * n[2] * d0)};
        e = {(float)(c[0] + sg * n[0] * d1), (float)(c[1] + sg * n[1] * d1), (float)(c[2] + sg * n[2] * d1)};
    } else if (k < 55) {  // through the polygon at an angle
        double v[3], len = 0;
        for (double& x : v) x = unit() * 2 - 1, len += x * x;
        len = __builtin_sqrt(len) + 1e-9;
        const double d0 = ext * 0.2 * unit(), d1 = ext * 0.2 * unit();
        s = {(float)(c[0] - v[0] / len * d0), (float)(c[1] - v[1] / len * d0), (float)(c[2] - v[2] / len * d0)};
        e = {(float)(c[0] + v[0] / len * d1), (float)(c[1] + v[1] / len * d1), (float)(c[2] + v[2] / len * d1)};
    } else if (k < 70) {  // from this polygon to another one of the room
        BspNodePoly* q = pick_poly(r, nullptr);
        s = {(float)c[0], (float)c[1], (float)c[2]};
        e = q ? q->v0 : s;
        if (rnd() & 1) s = p->v0;
    } else if (k < 80) {  // long, possibly across rooms
        point_in(r, 0.1, s);
        point_in(g_rooms[g_room_with_nodes[rnd() % (u32)g_nrwn]], 0.1, e);
    } else if (k < 86) {  // near an object with a dynamic BSP
        if (!g_ndyn) {
            point_in(r, 0, s), point_in(r, 0, e);
            return;
        }
        char* o = g_dyn[rnd() % (u32)g_ndyn];
        const CcCoord3d& q = ObjectView::pos(o);
        const double rad = (double)g_current_radius(o) * 2 + 1;
        s = {(float)(q.x + rad * (unit() * 2 - 1)), (float)(q.y + rad * (unit() * 2 - 1)), (float)(q.z + rad * (unit() * 2 - 1))};
        e = {(float)(q.x + rad * (unit() * 2 - 1)), (float)(q.y + rad * (unit() * 2 - 1)), (float)(q.z + rad * (unit() * 2 - 1))};
    } else {  // degenerate: zero length, or starting exactly on the polygon's corner
        s = p->v0;
        e = (rnd() & 1) ? s : CcCoord3d{(float)(s.x + n[0] * 1e-3), (float)(s.y + n[1] * 1e-3), (float)(s.z + n[2] * 1e-3)};
        if (rnd() & 1) {
            const CcCoord3d t = s;
            s = e, e = t;
        }
    }
}

static void gen_line_case(LineOp op, LineCase& lc) {
    for (u32& w : lc.line) w = rnd();  // garbage, as an uninitialised PhLine
    for (u32& w : lc.src) w = rnd();
    PhLine& L = *reinterpret_cast<PhLine*>(lc.line);
    const int ri = g_room_with_nodes[rnd() % (u32)g_nrwn];
    const SceneRoom& r = g_rooms[ri];
    gen_segment(r, L.start, L.end);
    L.room = (rnd() % 50) ? r.room : nullptr;
    const u32 f = rnd();
    L.follow = (f & 3) != 0;
    L.dynamic = (f & 12) != 0;
    lc.node = nullptr;
    lc.ta = 0, lc.tb = 1;
    if (op == L_TRACE) {
        // A node of the segment's room (often a root), any part of [0, 1],
        // the best hit so far, and sometimes a rotation for the hit normal.
        BspTree* t = RoomView::static_bsp(r.room);
        lc.node = (t && (rnd() & 1)) ? t->root : g_nodes[r.n0 + (int)(rnd() % (u32)(r.n1 - r.n0))];
        if (rnd() % 10 == 0) lc.node = nullptr;
        L.dir = {F((double)L.end.x - L.start.x), F((double)L.end.y - L.start.y), F((double)L.end.z - L.start.z)};
        float a = (float)unit(), b = (float)unit();
        if (rnd() % 8) {
            if (a > b) {
                const float x = a;
                a = b, b = x;
            }
            if (rnd() & 1) a = 0, b = 1;
        }
        lc.ta = a, lc.tb = b;
        L.t = (rnd() % 3) ? 3.40282347e38f : (float)unit();
        if (rnd() % 3 == 0) {
            gen_rotation(g_rot, 1);
            L.rot = g_rot;
        } else {
            L.rot = nullptr;
        }
    }
}

// Runs one case through a DLL; out: the PhLine (19 words) and the result.
static void line_dll(const void* fn, LineOp op, const LineCase& lc, u32* out) {
    alignas(16) static u32 buf[19], src[19];
    memcpy(buf, lc.line, sizeof buf);
    memcpy(src, lc.src, sizeof src);
    u32 ret = 0;
    switch (op) {
    case L_CTOR:
        ret = call_thiscall(fn, buf, nullptr, 0, nullptr) == (u32)buf;
        break;
    case L_ASSIGN: {
        const u32 a = (u32)src;
        ret = call_thiscall(fn, buf, &a, 1, nullptr) == (u32)buf;
        break;
    }
    case L_TRACE: {
        const u32 a[3] = {(u32)lc.node, bits_of(lc.ta), bits_of(lc.tb)};
        ret = call_thiscall(fn, buf, a, 3, nullptr) & 0xff;
        break;
    }
    case L_BSP:
        ret = call_thiscall(fn, buf, nullptr, 0, nullptr) & 0xff;
        break;
    default:
        ret = call_thiscall(fn, buf, nullptr, 0, nullptr);
        break;
    }
    memcpy(out, buf, sizeof buf);
    out[19] = ret;
}

template <class X>
static void line_port(LineOp op, const LineCase& lc, u32* out) {
    using CL = Coll<X, TestEnv>;
    alignas(16) static u32 buf[19];
    memcpy(buf, lc.line, sizeof buf);
    PhLine& L = *reinterpret_cast<PhLine*>(buf);
    u32 ret = 0;
    switch (op) {
    case L_CTOR:
        L.room = nullptr, L.follow = true, L.dynamic = true, ret = 1;
        break;
    case L_ASSIGN:
        memcpy(buf, lc.src, sizeof buf), ret = 1;
        break;
    case L_TRACE:
        ret = CL::trace(L, lc.node, lc.ta, lc.tb);
        break;
    case L_BSP:
        ret = CL::get_bsp_collision(L);
        break;
    default:
        ret = (u32)CL::get_portal_bsp_collision(L);
        break;
    }
    memcpy(out, buf, sizeof buf);
    out[19] = ret;
}

static const char* const kLineNames[L_COUNT] = {"??0PhLine@@QAE@XZ", "??4PhLine@@QAEAAV0@ABV0@@Z",
                                                "?TraceBspNode@PhLine@@IAE_NPAVCcBspNode@@MM@Z",
                                                "?GetBspCollision@PhLine@@QAE_NXZ",
                                                "?GetPortalBspCollision@PhLine@@QAEPAVCcRoom@@XZ"};

static int run_lines(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < L_COUNT; ++op) {
        const void* fo = GetProcAddress(orig, kLineNames[op]);
        const void* fn = GetProcAddress(ours, kLineNames[op]);
        if (fo && fn && fo != fn && (!filter || filter_hit(kLineLabels[op], filter))) any = true;
    }
    if (!any) return 0;
    if (!load_scene(orig)) {
        printf("%-42s scene not loaded: skipped\n", "PhLine");
        return 1;
    }
    int failures = 0;
    for (int op = 0; op < L_COUNT; ++op) {
        if (filter && !filter_hit(kLineLabels[op], filter)) continue;
        const void* fo = GetProcAddress(orig, kLineNames[op]);
        const void* fn = GetProcAddress(ours, kLineNames[op]);
        if (!fo || !fn || fo == fn) continue;
        printf("%-42s ", kLineLabels[op]);
        fflush(nullptr);
        g_rng = 0x11e5u ^ cw ^ ((u64)op << 40);
        Stat sd = {}, s2 = {}, s1 = {};
        int shown = 0, shown_float = 0, hits = 0, moved = 0, dyn = 0;
        for (int it = 0; it < iterations; ++it) {
            static LineCase lc;
            gen_line_case((LineOp)op, lc);
            static u32 wa[20], wb[20], wx[20], wy[20];
            set_cw(cw);
            line_dll(fo, (LineOp)op, lc, wa);
            if (fpu_tags() != 0xffff) ++sd.leaks, fpu_reset(cw);
            line_dll(fn, (LineOp)op, lc, wb);
            if (fpu_tags() != 0xffff) ++sd.leaks, fpu_reset(cw);
            line_port<double>((LineOp)op, lc, wx);
            line_port<float>((LineOp)op, lc, wy);
            set_cw(cw);
            if ((op == L_TRACE || op == L_BSP) && wa[19]) ++hits;
            if (op == L_PORTAL && wa[19] != lc.line[11]) ++moved;
            if (op == L_BSP && wa[4]) ++dyn;  // rot left set: a dynamic BSP was traced
            const Diff dd = con_diff(wa, 20, wb, 20);
            add(sd, dd);
            add(s2, con_diff(wa, 20, wx, 20));
            const Diff df = con_diff(wa, 20, wy, 20);
            add(s1, df);
            if (!df.exact && dd.exact && shown_float < examples && cw == 0x007f) {  // the float variant's misses at pc24
                ++shown_float;
                printf("\n  float variant miss %d:\n    in   ", it);
                for (int i = 0; i < 19; ++i) printf(" %08x", lc.line[i]);
                printf("\n    orig ");
                for (int i = 0; i < 20; ++i) printf(" %08x", wa[i]);
                printf("\n    float");
                for (int i = 0; i < 20; ++i) printf(" %08x", wy[i]);
                printf("\n");
            }
            if (!dd.exact && shown < examples) {
                ++shown;
                printf("  mismatch %d:\n    in  ", it);
                for (int i = 0; i < 19; ++i) printf(" %08x", lc.line[i]);
                printf("  node %p ta %08x tb %08x\n    orig", (void*)lc.node, bits_of(lc.ta), bits_of(lc.tb));
                for (int i = 0; i < 20; ++i) printf(" %08x", wa[i]);
                printf("\n    dll ");
                for (int i = 0; i < 20; ++i) printf(" %08x", wb[i]);
                printf("\n");
            }
        }
        const bool ok = sd.exact == sd.n && !sd.leaks;
        if (!ok) ++failures;
        printf("%8u %12s %9.4f%% %6u %6I64d %9.4f%% %6u %6I64d", sd.n, ok ? "exact" : sd.leaks ? "LEAK" : "DIFF",
               100.0 * s2.exact / s2.n, s2.over1, s2.max_ulp, 100.0 * s1.exact / s1.n, s1.over1, s1.max_ulp);
        if (op == L_TRACE) printf("  (%d hits)", hits);
        if (op == L_BSP) printf("  (%d hits, %d traced a dynamic BSP)", hits, dyn);
        if (op == L_PORTAL) printf("  (%d changed room)", moved);
        printf("\n");
        fflush(nullptr);
    }
    return failures;
}
