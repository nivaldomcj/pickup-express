// Included by ccdiff.cpp after sphere.inc. PhOBB (docs/port/cc-replacement.md,
// "Step 3.3"): box against segment, box and moving box on random geometry, and
// the BSP walk on the town, with the same pool precautions as sphere.inc.

enum ObbOp {
    O_CTOR, O_COPY, O_ASSIGN, O_DTOR, O_CLEAR, O_POLYLIST, O_LINE, O_OBB, O_ROUGH, O_FREE, O_TRACE, O_BSP, O_COUNT
};
static const char* const kObbLabels[O_COUNT] = {
    "PhOBB::PhOBB", "PhOBB::PhOBB(const PhOBB&)", "PhOBB::operator=", "PhOBB::~PhOBB", "PhOBB::ClearPolyList",
    "PhOBB::GetPolyList", "PhOBB::GetCollision(PhLine&, bool)", "PhOBB::GetCollision(PhOBB&)",
    "PhOBB::GetRoughCollision", "PhOBB::GetCollisionAndFree", "PhOBB::TraceBspNode", "PhOBB::GetBspCollision"};
static const char* const kObbNames[O_COUNT] = {
    "??0PhOBB@@QAE@XZ", "??0PhOBB@@QAE@ABV0@@Z", "??4PhOBB@@QAEAAV0@AAV0@@Z", "??1PhOBB@@UAE@XZ",
    "?ClearPolyList@PhOBB@@QAEXXZ", "?GetPolyList@PhOBB@@QAEPAVPhCollidedPolyList@@XZ",
    "?GetCollision@PhOBB@@QAE_NAAVPhLine@@_N@Z", "?GetCollision@PhOBB@@QAE_NAAV1@@Z",
    "?GetRoughCollision@PhOBB@@QAE_NAAV1@@Z", "?GetCollisionAndFree@PhOBB@@QAE_NAAV1@AAVCcCoord3d@@@Z",
    "?TraceBspNode@PhOBB@@IAE_NPAVCcBspNode@@@Z", "?GetBspCollision@PhOBB@@QAE_NXZ"};

static const u32 kTokenObb = 0x0bb00000;
static u32 g_obb_vft[2];

struct ObbCase {
    u32 a[27];  // the box (garbage where the constructor leaves it)
    u32 b[27];  // second object: PhOBB (27 words) or PhLine (19)
    CcCoord3d v;
    BspNode* node;
    int list;
    int clip;
};
static ObbView& obb(u32* w) { return *reinterpret_cast<ObbView*>(w); }

static double obb_reach(const ObbView& o) {  // generous: half diagonal, scale down to 0.5
    const double e = __builtin_sqrt((double)o.ext.x * o.ext.x + (double)o.ext.y * o.ext.y + (double)o.ext.z * o.ext.z);
    return e * 2 + 1;
}

static void gen_obb_case(ObbOp op, ObbCase& oc) {
    oc.node = nullptr;
    oc.list = 0;
    oc.clip = rnd() & 1;
    for (u32& x : oc.b) x = rnd();
    const CcCoord3d c0 = {uniform(-60, 60), uniform(-60, 60), uniform(-60, 60)};
    if (op != O_BSP && op != O_TRACE) {
        gen_obb(oc.a, c0, 0);
        ObbView& o = obb(oc.a);
        o.center = c0;
        o.follow = rnd() & 1, o.dynamic = rnd() & 1;
        if (rnd() % 25 == 0) (&o.ext.x)[rnd() % 3] = (rnd() & 1) ? 0.0f : special();
    }
    ObbView& o = obb(oc.a);
    switch (op) {
    case O_DTOR:
    case O_CLEAR:
        oc.list = rnd() % 3;
        break;
    case O_LINE: {
        PhLine& L = *reinterpret_cast<PhLine*>(oc.b);
        const double r = obb_reach(o);
        L.start = around(o.center, r * 1.5);
        L.end = (rnd() % 4) ? around(o.center, r * 1.5) : L.start;
        if (rnd() % 30 == 0) L.end = {gen_float(), gen_float(), gen_float()};
        break;
    }
    case O_OBB:
    case O_ROUGH:
    case O_FREE: {
        gen_obb(oc.b, o.center, obb_reach(o) * 0.5);
        if (rnd() % 4 == 0) memcpy(obb(oc.b).rows, o.rows, 9 * 4);  // parallel axes
        double d[3];
        rand_dir(d);
        const double m = (rnd() % 4) ? 0.1 + 5 * unit() : 0;
        oc.v = {(float)(d[0] * m), (float)(d[1] * m), (float)(d[2] * m)};
        if (rnd() % 4 == 0) (&oc.v.x)[rnd() % 3] = 0;
        break;
    }
    case O_TRACE:
    case O_BSP: {
        float scale = 1;
        for (int tries = 0;; ++tries) {
            const SceneRoom& rm = g_rooms[g_room_with_nodes[rnd() % (u32)g_nrwn]];
            BspNode* node = nullptr;
            BspNodePoly* p = pick_poly(rm, &node);
            CcCoord3d c;
            if (p && rnd() % 5) {
                double a = unit(), b = unit();
                if (a + b > 1) a = 1 - a, b = 1 - b;
                const double off = (unit() * 3 - 1);
                c = {(float)(p->v0.x + (a + b) * p->e1.x + b * p->e2.x - p->normal.x * off),
                     (float)(p->v0.y + (a + b) * p->e1.y + b * p->e2.y - p->normal.y * off),
                     (float)(p->v0.z + (a + b) * p->e1.z + b * p->e2.z - p->normal.z * off)};
            } else {
                point_in(rm, 0, c);
            }
            if (rnd() % 8 == 0 && g_ndyn) {
                char* ob = g_dyn[rnd() % (u32)g_ndyn];
                c = around(ObjectView::pos(ob), (double)g_current_radius(ob) + 2);
            }
            gen_obb(oc.a, c, 0);
            ObbView& t = obb(oc.a);
            t.center = c;
            t.ext = {t.ext.x * scale, t.ext.y * scale, t.ext.z * scale};
            t.room = rm.room;
            const u32 f = rnd();
            t.follow = (f & 3) != 0, t.dynamic = (f & 12) != 0;
            t.polys = nullptr, t.rooms = nullptr;
            if (op == O_TRACE) {
                BspTree* tr = RoomView::static_bsp(rm.room);
                oc.node = (tr && (rnd() & 1)) ? tr->root : node;
                if (rnd() % 12 == 0) oc.node = nullptr;
                if (rnd() % 3 == 0) {
                    gen_rotation(g_srt, (rnd() & 1) ? 1 : 0.5 + unit());
                    g_srt[9] = 1, g_srt[10] = 1;
                    g_srt[11] = uniform(-50, 50), g_srt[12] = uniform(-50, 50), g_srt[13] = uniform(-50, 50);
                    t.srt = g_srt;
                } else {
                    t.srt = nullptr;
                }
            }
            if (fits_pools(c, obb_reach(t), op == O_TRACE ? oc.node : nullptr)) break;
            scale *= 0.5f;
            if (tries > 20) scale = 0;
        }
        break;
    }
    default:
        break;
    }
}

template <class X>
static int obb_run(const void* fn, ObbOp op, const ObbCase& oc, u32* out) {
    using CL = Coll<X, TestEnv>;
    alignas(16) static u32 a[27], b[27];
    alignas(16) static CcCoord3d v;
    memcpy(a, oc.a, sizeof a);
    memcpy(b, oc.b, sizeof b);
    v = oc.v;
    ObbView& A = obb(a);
    u32 ret = 0;
    if (op == O_DTOR || op == O_CLEAR) {
        A.polys = oc.list ? TestEnv::new_poly_list() : nullptr;
        A.rooms = nullptr;
        if (oc.list == 2) TestEnv::new_room(nullptr, &A.rooms);
    }
    if (op == O_TRACE) {
        A.polys = TestEnv::new_poly_list();
        A.rooms = nullptr;
        TestEnv::new_room(A.room, &A.rooms);
    }
    if (fn) {
        switch (op) {
        case O_COPY:
        case O_ASSIGN:
        case O_OBB:
        case O_ROUGH: {
            const u32 x = (u32)b;
            ret = call_thiscall(fn, a, &x, 1, nullptr);
            break;
        }
        case O_LINE: {
            const u32 x[2] = {(u32)b, (u32)oc.clip};
            ret = call_thiscall(fn, a, x, 2, nullptr);
            break;
        }
        case O_FREE: {
            const u32 x[2] = {(u32)b, (u32)&v};
            ret = call_thiscall(fn, a, x, 2, nullptr);
            break;
        }
        case O_TRACE: {
            const u32 x = (u32)oc.node;
            ret = call_thiscall(fn, a, &x, 1, nullptr);
            break;
        }
        default:
            ret = call_thiscall(fn, a, nullptr, 0, nullptr);
            break;
        }
        if (op == O_CTOR || op == O_COPY || op == O_ASSIGN) ret = ret == (u32)a;
        else if (op == O_DTOR || op == O_CLEAR) ret = 0;
        else if (op != O_POLYLIST) ret &= 0xff;
    } else {
        switch (op) {
        case O_CTOR:
            A.room = nullptr, A.polys = nullptr, A.rooms = nullptr, A.follow = true, A.dynamic = true;
            memcpy(a, &kTokenObb, 4);
            ret = 1;
            break;
        case O_COPY:
            memcpy(&a[1], &b[1], 26 * 4 - 2);
            memcpy(a, &kTokenObb, 4);
            ret = 1;
            break;
        case O_ASSIGN: {
            const ObbView& B = obb(b);
            A.polys = nullptr, A.rooms = nullptr, A.dynamic = B.dynamic, A.follow = B.follow;
            memcpy(&a[0x58 / 4], &b[0x58 / 4], 16);  // centre and room
            memcpy(&a[0x20 / 4], &b[0x20 / 4], 44);  // axes, scale
            memcpy(&a[0x4c / 4], &b[0x4c / 4], 12);  // extents
            ret = 1;
            break;
        }
        case O_DTOR:
        case O_CLEAR:
            if (A.polys) vdelete(A.polys), A.polys = nullptr;
            if (op == O_DTOR) {
                if (A.rooms) vdelete(A.rooms), A.rooms = nullptr;
                memcpy(a, &kTokenObb, 4);
            }
            break;
        case O_POLYLIST:
            ret = (u32)A.polys;
            break;
        case O_LINE:
            ret = CL::obb_line(A, *reinterpret_cast<PhLine*>(b), oc.clip != 0);
            break;
        case O_OBB:
            ret = CL::obb_obb(A, obb(b));
            break;
        case O_ROUGH:
            ret = CL::obb_rough(A, obb(b));
            break;
        case O_FREE:
            ret = CL::obb_obb_free(A, obb(b), v);
            break;
        case O_TRACE:
            ret = CL::obb_trace(A, oc.node);
            break;
        case O_BSP:
            ret = CL::obb_bsp(A);
            break;
        default:
            break;
        }
    }
    if (op == O_CTOR || op == O_COPY || op == O_DTOR)
        for (u32 t : g_obb_vft)
            if (a[0] == t) a[0] = kTokenObb;
    int k = 0;
    memcpy(out, a, sizeof a);
    k += 27;
    out[k++] = ret;
    if (op == O_LINE) memcpy(&out[k], b, 19 * 4), k += 19;
    if (op == O_CLEAR) {  // the room list is left alone; free it here
        out[k++] = (u32)A.rooms;
        if (A.rooms) vdelete(A.rooms), A.rooms = nullptr;
    }
    if (op == O_TRACE || op == O_BSP) {
        k += snap_polys(A.polys, &out[k]);
        k += snap_rooms(A.rooms, &out[k]);
        if (A.rooms) vdelete(A.rooms), A.rooms = nullptr;
        if (A.polys) vdelete(A.polys), A.polys = nullptr;
    }
    for (int i = 0; i < k; ++i) out[i] = norm_pool(out[i]);  // ours and the original's pools
    return k;
}

static int run_obbs(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < O_COUNT; ++op) {
        const void* fo = GetProcAddress(orig, kObbNames[op]);
        const void* fn = GetProcAddress(ours, kObbNames[op]);
        if (fo && fn && fo != fn && (!filter || filter_hit(kObbLabels[op], filter))) any = true;
    }
    if (!any) return 0;
    if (!load_scene(orig)) {
        printf("%-42s scene not loaded: skipped\n", "PhOBB");
        return 1;
    }
    if (!find_pools(orig, ours)) {
        printf("%-42s pools not found: skipped\n", "PhOBB");
        return 1;
    }
    g_obb_vft[0] = (u32)GetProcAddress(orig, "??_7PhOBB@@6B@");
    g_obb_vft[1] = (u32)GetProcAddress(ours, "??_7PhOBB@@6B@");
    int failures = 0;
    for (int op = 0; op < O_COUNT; ++op) {
        if (filter && !filter_hit(kObbLabels[op], filter)) continue;
        const void* fo = GetProcAddress(orig, kObbNames[op]);
        const void* fn = GetProcAddress(ours, kObbNames[op]);
        if (!fo || !fn || fo == fn) continue;
        printf("%-42s ", kObbLabels[op]);
        fflush(nullptr);
        g_rng = 0x0bb5u ^ cw ^ ((u64)op << 40);
        Stat sd = {}, s2 = {}, s1 = {};
        int shown = 0, shown_float = 0, hits = 0;
        u32 most = 0;
        const int n = (op == O_BSP || op == O_TRACE) ? iterations / 4 : iterations;
        for (int it = 0; it < n; ++it) {
            static ObbCase oc;
            gen_obb_case((ObbOp)op, oc);
            static u32 wa[32768], wb[32768], wx[32768], wy[32768];
            set_cw(cw);
            const int na = obb_run<long double>(fo, (ObbOp)op, oc, wa);
            if (fpu_tags() != 0xffff) ++sd.leaks, fpu_reset(cw);
            use_pools(1);
            const int nb = obb_run<long double>(fn, (ObbOp)op, oc, wb);
            use_pools(0);
            if (fpu_tags() != 0xffff) ++sd.leaks, fpu_reset(cw);
            const int nx = obb_run<double>(nullptr, (ObbOp)op, oc, wx);
            const int ny = obb_run<float>(nullptr, (ObbOp)op, oc, wy);
            set_cw(cw);
            if (wa[27] == 1) ++hits;
            if ((op == O_BSP || op == O_TRACE) && na > 29 && wa[28] && wa[29] > most) most = wa[29];
            const Diff dd = con_diff(wa, na, wb, nb);
            add(sd, dd);
            add(s2, con_diff(wa, na, wx, nx));
            const Diff df = con_diff(wa, na, wy, ny);
            add(s1, df);
            if (!df.exact && dd.exact && shown_float < examples && cw == 0x007f) {  // the float variant's misses at pc24
                ++shown_float;
                printf("\n  float variant miss %d (%d vs %d words):", it, na, ny);
                for (int i = 0, m = 0; i < na && i < ny && m < 8; ++i)
                    if (wa[i] != wy[i]) printf(" [%d] %08x/%08x", i, wa[i], wy[i]), ++m;
                printf("\n    orig ");
                for (int i = 0; i < na && i < 28; ++i) printf(" %08x", wa[i]);
                printf("\n");
            }
            if (!dd.exact && shown < examples) {
                ++shown;
                printf("  mismatch %d (%d vs %d words):\n    in  ", it, na, nb);
                for (int i = 0; i < 27; ++i) printf(" %08x", oc.a[i]);
                printf("\n    orig");
                for (int i = 0; i < na && i < 48; ++i) printf(" %08x", wa[i]);
                printf("\n    dll ");
                for (int i = 0; i < nb && i < 48; ++i) printf(" %08x", wb[i]);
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
        if (op >= O_LINE) printf("  (%d true)", hits);
        if (op == O_BSP || op == O_TRACE) printf("  (up to %u polygons)", most);
        printf("\n");
        fflush(nullptr);
    }
    return failures;
}
