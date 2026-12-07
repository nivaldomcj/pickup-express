// Included by ccdiff.cpp after line.inc. PhSphere (docs/port/cc-replacement.md,
// "Step 3.3"): the shape tests (triangle, segment, sphere, OBB) on random
// geometry around the sphere, and the BSP walk on the town line.inc loads.
//
// GetBspCollision and TraceBspNode build lists in the original's fixed pools
// (PhCollidedPoly: 2,048 entries, no bounds check), so a case is only run
// when a conservative count of the node polygons the sphere can reach stays
// under 1,500, and every variant's lists are freed before the next variant
// runs: the pools are stacks, so each variant gets the same slots and the
// lists can be compared pointer for pointer (as pool offsets: our DLL has its
// own pools, collided.inc).

enum SphereOp {
    S_CTOR, S_COPY, S_ASSIGN, S_DTOR, S_POLYLIST, S_TRI, S_LINE, S_SPHERE, S_OBB, S_OBBFREE, S_TRACE, S_BSP, S_COUNT
};
static const char* const kSphereLabels[S_COUNT] = {
    "PhSphere::PhSphere", "PhSphere::PhSphere(const PhSphere&)", "PhSphere::operator=", "PhSphere::~PhSphere",
    "PhSphere::GetPolyList", "PhSphere::GetCollision(v0, v1, v2, n)", "PhSphere::GetCollision(PhLine&)",
    "PhSphere::GetCollision(PhSphere&)", "PhSphere::GetCollision(PhOBB&)", "PhSphere::GetCollisionAndFree",
    "PhSphere::TraceBspNode", "PhSphere::GetBspCollision"};
static const char* const kSphereNames[S_COUNT] = {
    "??0PhSphere@@QAE@XZ", "??0PhSphere@@QAE@ABV0@@Z", "??4PhSphere@@QAEAAV0@AAV0@@Z", "??1PhSphere@@UAE@XZ",
    "?GetPolyList@PhSphere@@QAEPAVPhCollidedPolyList@@XZ", "?GetCollision@PhSphere@@QAE_NAAVCcCoord3d@@000@Z",
    "?GetCollision@PhSphere@@QAE_NAAVPhLine@@@Z", "?GetCollision@PhSphere@@QAE_NAAV1@@Z",
    "?GetCollision@PhSphere@@QAE_NAAVPhOBB@@@Z", "?GetCollisionAndFree@PhSphere@@QAE_NAAVPhOBB@@AAVCcCoord3d@@@Z",
    "?TraceBspNode@PhSphere@@IAE_NPAVCcBspNode@@@Z", "?GetBspCollision@PhSphere@@QAE_NXZ"};

static const u32 kTokenSphere = 0x5f5e0000;
static u32 g_sphere_vft[2];  // orig, ours
static float g_srt[14];      // a CcSRT for TraceBspNode's world-space output

struct SphereCase {
    u32 s[14];    // the sphere (garbage where the constructor leaves it)
    u32 b[27];    // second object: PhSphere (14 words), PhLine (19) or PhOBB (27)
    CcCoord3d v[4];
    BspNode* node;
    int list;  // S_DTOR: give the sphere real (empty) lists
};

static PhSphere& sph(u32* w) { return *reinterpret_cast<PhSphere*>(w); }

static void rand_dir(double* v) {
    double len = 0;
    for (int k = 0; k < 3; ++k) v[k] = unit() * 2 - 1, len += v[k] * v[k];
    len = __builtin_sqrt(len) + 1e-9;
    for (int k = 0; k < 3; ++k) v[k] /= len;
}
static CcCoord3d around(const CcCoord3d& c, double r) {
    double d[3];
    rand_dir(d);
    const double f = r * unit();
    return {(float)(c.x + d[0] * f), (float)(c.y + d[1] * f), (float)(c.z + d[2] * f)};
}

// Node polygons whose bounding sphere the test sphere reaches (BSP queries).
static int g_poly_budget;
static void count_reach(BspNode* n, const CcCoord3d& c, double r) {
    for (; n && g_poly_budget > 0;) {
        for (BspNodePoly* p = n->polys; p; p = p->next) {
            const double e1 = (double)p->e1.x * p->e1.x + (double)p->e1.y * p->e1.y + (double)p->e1.z * p->e1.z;
            const double ax = (double)p->e1.x + p->e2.x, ay = (double)p->e1.y + p->e2.y, az = (double)p->e1.z + p->e2.z;
            const double e2 = ax * ax + ay * ay + az * az;
            const double R = __builtin_sqrt(e1 > e2 ? e1 : e2) + r + 1;
            const double dx = (double)p->v0.x - c.x, dy = (double)p->v0.y - c.y, dz = (double)p->v0.z - c.z;
            if (dx * dx + dy * dy + dz * dz <= R * R) --g_poly_budget;
        }
        count_reach(n->neg, c, r);
        n = n->pos;
    }
}
// True if the sphere's BSP query stays well inside the pools: every room's
// trees (rooms behind portals can be reached) and every dynamic BSP.
static bool fits_pools(const CcCoord3d& c, double r, BspNode* only) {
    g_poly_budget = 1500;
    if (!(r < 1e6) || !(c.x * c.x + c.y * c.y + c.z * c.z < 1e30)) return false;
    if (only) {
        count_reach(only, c, r);
        return g_poly_budget > 0;
    }
    for (int i = 0; i < g_nrooms && g_poly_budget > 0; ++i)
        for (BspTree* t = RoomView::static_bsp(g_rooms[i].room); t; t = t->next) count_reach(t->root, c, r);
    for (int i = 0; i < g_ndyn && g_poly_budget > 0; ++i) {  // object space: all of a tree in reach
        const CcCoord3d& p = ObjectView::pos(g_dyn[i]);
        const double R = (double)g_current_radius(g_dyn[i]) + r + 1;
        const double dx = (double)p.x - c.x, dy = (double)p.y - c.y, dz = (double)p.z - c.z;
        if (dx * dx + dy * dy + dz * dz <= R * R) count_reach(ObjectView::dynamic_bsp(g_dyn[i])->root, {0, 0, 0}, 1e9);
    }
    return g_poly_budget > 0;
}

static void gen_sphere(u32* w, const CcCoord3d& c, float r) {
    for (int k = 0; k < 14; ++k) w[k] = rnd();
    PhSphere& s = sph(w);
    s.center = c;
    s.radius = r;
}

static void gen_obb(u32* w, const CcCoord3d& near, double reach) {
    for (int k = 0; k < 27; ++k) w[k] = rnd();
    ObbView& o = *reinterpret_cast<ObbView*>(w);
    gen_rotation(o.rows, (rnd() % 4) ? 1 : 0.5 + 1.5 * unit());
    o.ext = {uniform(0.1, 4), uniform(0.1, 4), uniform(0.1, 4)};
    const double e = __builtin_sqrt((double)o.ext.x * o.ext.x + (double)o.ext.y * o.ext.y + (double)o.ext.z * o.ext.z);
    o.center = around(near, (reach + e) * 1.3);
}

static void gen_sphere_case(SphereOp op, SphereCase& sc) {
    sc.node = nullptr;
    sc.list = 0;
    for (u32& x : sc.b) x = rnd();
    const CcCoord3d c0 = {uniform(-60, 60), uniform(-60, 60), uniform(-60, 60)};
    float r = (rnd() % 20) ? uniform(0.05, 6) : (rnd() & 1 ? 0.0f : special());
    if (op != S_BSP && op != S_TRACE) {
        gen_sphere(sc.s, c0, r);
        PhSphere& s = sph(sc.s);
        s.follow = rnd() & 1, s.dynamic = rnd() & 1;
        if (rnd() % 25 == 0) s.center = {gen_float(), gen_float(), gen_float()};
    }
    PhSphere& s = sph(sc.s);
    switch (op) {
    case S_COPY:
    case S_ASSIGN:
        for (u32& x : sc.b) x = rnd();
        break;
    case S_DTOR:
        sc.list = rnd() % 3;
        break;
    case S_TRI: {
        for (int k = 0; k < 3; ++k) sc.v[k] = around(s.center, r * 2.5 + 0.01);
        if (rnd() % 6 == 0) sc.v[rnd() % 3] = sc.v[rnd() % 3];  // degenerate
        const double ax = (double)sc.v[1].x - sc.v[0].x, ay = (double)sc.v[1].y - sc.v[0].y,
                     az = (double)sc.v[1].z - sc.v[0].z;
        const double bx = (double)sc.v[2].x - sc.v[0].x, by = (double)sc.v[2].y - sc.v[0].y,
                     bz = (double)sc.v[2].z - sc.v[0].z;
        double n[3] = {ay * bz - az * by, az * bx - ax * bz, ax * by - ay * bx};
        double len = __builtin_sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (len < 1e-12 || rnd() % 5 == 0) rand_dir(n), len = 1;
        sc.v[3] = {(float)(n[0] / len), (float)(n[1] / len), (float)(n[2] / len)};
        if (rnd() % 30 == 0) sc.v[rnd() % 4] = {gen_float(), gen_float(), gen_float()};
        break;
    }
    case S_LINE: {
        PhLine& L = *reinterpret_cast<PhLine*>(sc.b);
        L.start = around(s.center, r * 3 + 1);
        L.end = (rnd() % 3) ? around(s.center, r * 3 + 1) : L.start;
        if (rnd() % 30 == 0) L.end = {gen_float(), gen_float(), gen_float()};
        break;
    }
    case S_SPHERE: {
        const float r2 = uniform(0.05, 6);
        gen_sphere(sc.b, around(s.center, (r + r2) * 1.5), r2);
        if (rnd() % 20 == 0) sph(sc.b).radius = (rnd() & 1) ? 0.0f : special();
        break;
    }
    case S_OBB:
    case S_OBBFREE: {
        gen_obb(sc.b, s.center, r);
        double d[3];
        rand_dir(d);
        const double m = (rnd() % 4) ? 0.1 + 5 * unit() : 0;
        sc.v[0] = {(float)(d[0] * m), (float)(d[1] * m), (float)(d[2] * m)};
        if (rnd() % 4 == 0) (&sc.v[0].x)[rnd() % 3] = 0;
        break;
    }
    case S_TRACE:
    case S_BSP: {
        // Near a polygon of a room: on its plane's either side, or anywhere in the room.
        for (int tries = 0;; ++tries) {
            const SceneRoom& rm = g_rooms[g_room_with_nodes[rnd() % (u32)g_nrwn]];
            BspNode* node = nullptr;
            BspNodePoly* p = pick_poly(rm, &node);
            CcCoord3d c;
            if (p && rnd() % 5) {
                double a = unit(), b = unit();
                if (a + b > 1) a = 1 - a, b = 1 - b;
                const double off = (unit() * 3 - 1) * r;
                c = {(float)(p->v0.x + (a + b) * p->e1.x + b * p->e2.x - p->normal.x * off),
                     (float)(p->v0.y + (a + b) * p->e1.y + b * p->e2.y - p->normal.y * off),
                     (float)(p->v0.z + (a + b) * p->e1.z + b * p->e2.z - p->normal.z * off)};
            } else {
                point_in(rm, 0, c);
            }
            if (rnd() % 8 == 0 && g_ndyn) {
                char* o = g_dyn[rnd() % (u32)g_ndyn];
                c = around(ObjectView::pos(o), (double)g_current_radius(o) + r);
            }
            gen_sphere(sc.s, c, r);
            PhSphere& t = sph(sc.s);
            t.room = rm.room;
            const u32 f = rnd();
            t.follow = (f & 3) != 0, t.dynamic = (f & 12) != 0;
            t.polys = nullptr, t.rooms = nullptr;
            if (op == S_TRACE) {
                BspTree* tr = RoomView::static_bsp(rm.room);
                sc.node = (tr && (rnd() & 1)) ? tr->root : node;
                if (rnd() % 12 == 0) sc.node = nullptr;
                if (rnd() % 3 == 0) {
                    gen_rotation(g_srt, (rnd() & 1) ? 1 : 0.5 + unit());
                    g_srt[9] = 1, g_srt[10] = 1;
                    g_srt[11] = uniform(-50, 50), g_srt[12] = uniform(-50, 50), g_srt[13] = uniform(-50, 50);
                    t.srt = g_srt;
                } else {
                    t.srt = nullptr;
                }
            }
            if (fits_pools(c, r, op == S_TRACE ? sc.node : nullptr)) break;
            r *= 0.5f;
            if (tries > 20) r = 0;
        }
        break;
    }
    default:
        break;
    }
}

// Snapshot of a poly list: count, then each poly's address and its fields
// +0x10..+0x4c and +0x88.
static int snap_polys(CollidedPolyList* l, u32* out) {
    int k = 0;
    out[k++] = (u32)l;
    if (!l) return k;
    out[k++] = (u32)l->count;
    for (CollidedPoly* p = l->head; p && k < 30000; p = p->next) {
        out[k++] = (u32)p;
        memcpy(&out[k], &p->poly, 16 * 4);
        k += 16;
        out[k++] = (u32)p->unknown_88;
    }
    return k;
}
static int snap_rooms(CollidedRoom* r, u32* out) {
    int k = 0;
    for (; r && k < 64; r = r->next) out[k++] = (u32)r->room, out[k++] = r->processed;
    out[k++] = 0xffffffff;
    return k;
}

// One case through a DLL export (fn) or a port (fn == nullptr, Coll<X>).
template <class X>
static int sphere_run(const void* fn, SphereOp op, const SphereCase& sc, u32* out) {
    using CL = Coll<X, TestEnv>;
    alignas(16) static u32 s[14], b[27];
    alignas(16) static CcCoord3d v[4];
    memcpy(s, sc.s, sizeof s);
    memcpy(b, sc.b, sizeof b);
    memcpy(v, sc.v, sizeof v);
    PhSphere& S = sph(s);
    u32 ret = 0;
    if (op == S_DTOR) {
        S.polys = sc.list ? TestEnv::new_poly_list() : nullptr;
        S.rooms = nullptr;
        if (sc.list == 2) TestEnv::new_room(nullptr, &S.rooms);
    }
    if (op == S_TRACE) {
        S.polys = TestEnv::new_poly_list();
        S.rooms = nullptr;
        TestEnv::new_room(S.room, &S.rooms);
    }
    if (fn) {
        switch (op) {
        case S_CTOR:
        case S_DTOR:
        case S_POLYLIST:
        case S_BSP:
            ret = call_thiscall(fn, s, nullptr, 0, nullptr);
            break;
        case S_COPY:
        case S_ASSIGN:
        case S_LINE:
        case S_SPHERE:
        case S_OBB: {
            const u32 a = (u32)b;
            ret = call_thiscall(fn, s, &a, 1, nullptr);
            break;
        }
        case S_TRI: {
            const u32 a[4] = {(u32)&v[0], (u32)&v[1], (u32)&v[2], (u32)&v[3]};
            ret = call_thiscall(fn, s, a, 4, nullptr);
            break;
        }
        case S_OBBFREE: {
            const u32 a[2] = {(u32)b, (u32)&v[0]};
            ret = call_thiscall(fn, s, a, 2, nullptr);
            break;
        }
        case S_TRACE: {
            const u32 a = (u32)sc.node;
            ret = call_thiscall(fn, s, &a, 1, nullptr);
            break;
        }
        default:
            break;
        }
        if (op == S_CTOR || op == S_COPY || op == S_ASSIGN) ret = ret == (u32)s;  // returns this
        else if (op != S_POLYLIST && op != S_DTOR) ret &= 0xff;                    // bool
        if (op == S_DTOR) ret = 0;
    } else {
        switch (op) {
        case S_CTOR:
            S.polys = nullptr, S.rooms = nullptr, S.room = nullptr, S.follow = true, S.dynamic = true;
            memcpy(s, &kTokenSphere, 4);
            ret = 1;
            break;
        case S_COPY:
            memcpy(&s[1], &b[1], 13 * 4 - 2);  // not the padding after the two flags
            memcpy(s, &kTokenSphere, 4);
            ret = 1;
            break;
        case S_ASSIGN: {
            const PhSphere& B = sph(b);
            S.polys = nullptr, S.rooms = nullptr;
            S.center = B.center, S.radius = B.radius, S.room = B.room, S.follow = B.follow, S.dynamic = B.dynamic;
            ret = 1;
            break;
        }
        case S_DTOR:
            if (S.polys) vdelete(S.polys), S.polys = nullptr;
            if (S.rooms) vdelete(S.rooms), S.rooms = nullptr;
            memcpy(s, &kTokenSphere, 4);
            break;
        case S_POLYLIST:
            ret = (u32)S.polys;
            break;
        case S_TRI:
            ret = CL::sphere_tri(S, v[0], v[1], v[2], v[3]);
            break;
        case S_LINE:
            ret = CL::sphere_line(S, *reinterpret_cast<PhLine*>(b));
            break;
        case S_SPHERE:
            ret = CL::sphere_sphere(S, sph(b));
            break;
        case S_OBB:
            ret = CL::sphere_obb(S, *reinterpret_cast<ObbView*>(b));
            break;
        case S_OBBFREE:
            ret = CL::sphere_obb_free(S, *reinterpret_cast<ObbView*>(b), v[0]);
            break;
        case S_TRACE:
            ret = CL::sphere_trace(S, sc.node);
            break;
        case S_BSP:
            ret = CL::sphere_bsp(S);
            break;
        default:
            break;
        }
    }
    if (op == S_CTOR || op == S_COPY || op == S_DTOR) {
        for (u32 t : g_sphere_vft)
            if (s[0] == t) s[0] = kTokenSphere;
    }
    int k = 0;
    memcpy(out, s, sizeof s);
    k += 14;
    out[k++] = ret;
    if (op == S_LINE) memcpy(&out[k], b, 19 * 4), k += 19;
    if (op == S_SPHERE) memcpy(&out[k], b, 14 * 4), k += 14;
    if (op == S_TRACE || op == S_BSP) {
        k += snap_polys(S.polys, &out[k]);
        k += snap_rooms(S.rooms, &out[k]);
        if (S.rooms) vdelete(S.rooms), S.rooms = nullptr;
        if (S.polys) vdelete(S.polys), S.polys = nullptr;
    }
    for (int i = 0; i < k; ++i) out[i] = norm_pool(out[i]);  // ours and the original's pools
    return k;
}

static int run_spheres(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < S_COUNT; ++op) {
        const void* fo = GetProcAddress(orig, kSphereNames[op]);
        const void* fn = GetProcAddress(ours, kSphereNames[op]);
        if (fo && fn && fo != fn && (!filter || filter_hit(kSphereLabels[op], filter))) any = true;
    }
    if (!any) return 0;
    if (!load_scene(orig)) {
        printf("%-42s scene not loaded: skipped\n", "PhSphere");
        return 1;
    }
    if (!find_pools(orig, ours)) {
        printf("%-42s pools not found: skipped\n", "PhSphere");
        return 1;
    }
    g_sphere_vft[0] = (u32)GetProcAddress(orig, "??_7PhSphere@@6B@");
    g_sphere_vft[1] = (u32)GetProcAddress(ours, "??_7PhSphere@@6B@");
    int failures = 0;
    for (int op = 0; op < S_COUNT; ++op) {
        if (filter && !filter_hit(kSphereLabels[op], filter)) continue;
        const void* fo = GetProcAddress(orig, kSphereNames[op]);
        const void* fn = GetProcAddress(ours, kSphereNames[op]);
        if (!fo || !fn || fo == fn) continue;
        printf("%-42s ", kSphereLabels[op]);
        fflush(nullptr);
        g_rng = 0x5bea7u ^ cw ^ ((u64)op << 40);
        Stat sd = {}, s2 = {}, s1 = {};
        int shown = 0, shown_float = 0, hits = 0;
        u32 most = 0;
        const int n = (op == S_BSP || op == S_TRACE) ? iterations / 4 : iterations;
        for (int it = 0; it < n; ++it) {
            static SphereCase sc;
            gen_sphere_case((SphereOp)op, sc);
            static u32 wa[32768], wb[32768], wx[32768], wy[32768];
            set_cw(cw);
            const int na = sphere_run<long double>(fo, (SphereOp)op, sc, wa);
            if (fpu_tags() != 0xffff) ++sd.leaks, fpu_reset(cw);
            use_pools(1);
            const int nb = sphere_run<long double>(fn, (SphereOp)op, sc, wb);
            use_pools(0);
            if (fpu_tags() != 0xffff) ++sd.leaks, fpu_reset(cw);
            const int nx = sphere_run<double>(nullptr, (SphereOp)op, sc, wx);
            const int ny = sphere_run<float>(nullptr, (SphereOp)op, sc, wy);
            set_cw(cw);
            if (wa[14] == 1) ++hits;
            if ((op == S_BSP || op == S_TRACE) && na > 16 && wa[15] && wa[16] > most) most = wa[16];
            const Diff dd = con_diff(wa, na, wb, nb);
            add(sd, dd);
            add(s2, con_diff(wa, na, wx, nx));
            const Diff df = con_diff(wa, na, wy, ny);
            add(s1, df);
            if (!df.exact && dd.exact && shown_float < examples && cw == 0x007f) {  // the float variant's misses at pc24
                ++shown_float;
                printf("\n  float variant miss %d:\n    in   ", it);
                for (int i = 0; i < 14; ++i) printf(" %08x", sc.s[i]);
                printf("\n    box  ");
                for (int i = 0; i < 27; ++i) printf(" %08x", sc.b[i]);
                printf("\n    v     %08x %08x %08x", bits_of(sc.v[0].x), bits_of(sc.v[0].y), bits_of(sc.v[0].z));
                printf("\n    orig ");
                for (int i = 0; i < na && i < 16; ++i) printf(" %08x", wa[i]);
                printf("\n    float");
                for (int i = 0; i < ny && i < 16; ++i) printf(" %08x", wy[i]);
                printf("\n");
            }
            if (!dd.exact && shown < examples) {
                ++shown;
                printf("  mismatch %d (%d vs %d words):\n    in  ", it, na, nb);
                for (int i = 0; i < 14; ++i) printf(" %08x", sc.s[i]);
                printf("\n    orig");
                for (int i = 0; i < na && i < 40; ++i) printf(" %08x", wa[i]);
                printf("\n    dll ");
                for (int i = 0; i < nb && i < 40; ++i) printf(" %08x", wb[i]);
                printf("\n");
                for (int i = 0; i < na && i < nb; ++i)
                    if (wa[i] != wb[i]) {
                        printf("    first difference at word %d\n", i);
                        break;
                    }
            }
        }
        const bool ok = sd.exact == sd.n && !sd.leaks;
        if (!ok) ++failures;
        printf("%8u %12s %9.4f%% %6u %6I64d %9.4f%% %6u %6I64d", sd.n, ok ? "exact" : sd.leaks ? "LEAK" : "DIFF",
               100.0 * s2.exact / s2.n, s2.over1, s2.max_ulp, 100.0 * s1.exact / s1.n, s1.over1, s1.max_ulp);
        if (op >= S_TRI) printf("  (%d true)", hits);
        if (op == S_BSP || op == S_TRACE) printf("  (up to %u polygons)", most);
        printf("\n");
        fflush(nullptr);
    }
    return failures;
}
