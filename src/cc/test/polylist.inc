// Included by ccdiff.cpp after obb.inc. PhCollidedPolyList's queries
// (docs/port/cc-replacement.md, "Step 3.3") on lists of random triangles around a
// segment or a box, the way the BSP walks leave them: v0, e1, e1 + e2, the
// area normal e1 x (e1 + e2) and the negated unit normal, the rest of each
// poly and of the list (the fields the queries write) random. Each variant
// builds the list in its DLL's pools (ports: the original's), runs the query
// and records the result, every list word after the links and every poly's
// words +0x10..+0x88; the list is then freed.

enum ListOp { Q_SEGMENT, Q_PLANE_FREE, Q_OBB, Q_FREE, Q_BEST, Q_COUNT };
static const char* const kListLabels[Q_COUNT] = {"PhCollidedPolyList::GetCollision(a, b)",
                                                  "PhCollidedPolyList::GetPlaneCollisionAndFree",
                                                  "PhCollidedPolyList::GetCollision(PhOBB&, bool)",
                                                  "PhCollidedPolyList::GetCollisionAndFree",
                                                  "PhCollidedPolyList::GetCollisionAndBestFree"};
static const char* const kListNames[Q_COUNT] = {
    "?GetCollision@PhCollidedPolyList@@QAE_NAAVCcCoord3d@@0@Z",
    "?GetPlaneCollisionAndFree@PhCollidedPolyList@@QAEHAAVPhOBB@@AAVCcCoord3d@@@Z",
    "?GetCollision@PhCollidedPolyList@@QAEHAAVPhOBB@@_N@Z",
    "?GetCollisionAndFree@PhCollidedPolyList@@QAEHAAVPhOBB@@_NAAVCcCoord3d@@@Z",
    "?GetCollisionAndBestFree@PhCollidedPolyList@@QAEHAAVPhOBB@@@Z"};

static const int kListPolys = 48;
struct ListCase {
    int n;
    u32 poly[kListPolys][0x8c / 4];  // words 4.. used
    u32 list[0x48 / 4];              // words 3.. used
    u32 box[27];
    CcCoord3d a, b, v;
    int flag;
};

static void cross3(const double* u, const double* w, double* r) {
    r[0] = u[1] * w[2] - u[2] * w[1], r[1] = u[2] * w[0] - u[0] * w[2], r[2] = u[0] * w[1] - u[1] * w[0];
}

// A triangle through point c (or near it), with its BSP-walk fields.
static void gen_tri(u32* w, const double* c, double size) {
    for (int i = 4; i < 0x8c / 4; ++i) w[i] = rnd();
    double e1[3], e2[3], n[3];
    rand_dir(e1), rand_dir(e2);
    const double s1 = size * (0.2 + unit()), s2 = size * (0.2 + unit());
    for (int k = 0; k < 3; ++k) e1[k] *= s1, e2[k] *= s2;
    if (rnd() % 12 == 0)
        for (int k = 0; k < 3; ++k) e2[k] = e1[k] * (unit() * 2 - 1);  // degenerate
    // c = v0 + a e1 + b e12 with a, b mostly inside the triangle
    double a = unit() * 1.4 - 0.2, b = unit() * 1.4 - 0.2;
    if (a + b > 1.2) a = 1.2 - a, b = 1.2 - b;
    float* f = (float*)w;
    double e12[3];
    for (int k = 0; k < 3; ++k) e12[k] = e1[k] + e2[k];
    for (int k = 0; k < 3; ++k) {
        f[5 + k] = (float)(c[k] - a * e1[k] - b * e12[k]);  // v0 (+0x14)
        f[8 + k] = (float)e1[k];                            // e1 (+0x20)
        f[11 + k] = (float)e12[k];                          // e1 + e2 (+0x2c)
    }
    const double fe1[3] = {f[8], f[9], f[10]}, fe12[3] = {f[11], f[12], f[13]};
    cross3(fe1, fe12, n);
    double len = __builtin_sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (len < 1e-30) len = 1;
    const double sign = (rnd() % 8) ? -1 : 1;  // the walks store the negated unit normal
    for (int k = 0; k < 3; ++k) {
        f[14 + k] = (float)n[k];                     // area normal (+0x38)
        f[17 + k] = (float)(sign * n[k] / len);      // unit normal (+0x44)
    }
    if (rnd() % 40 == 0) f[5 + rnd() % 15] = special();
    if (rnd() % 60 == 0) f[17 + rnd() % 3] = gen_float();
}

static void gen_list_case(ListOp op, ListCase& lc) {
    for (u32& x : lc.list) x = rnd();
    lc.flag = rnd() & 1;
    lc.n = (int)(rnd() % 10 == 0 ? rnd() % 3 : rnd() % kListPolys);
    if (op == Q_SEGMENT) {
        lc.a = {uniform(-20, 20), uniform(-20, 20), uniform(-20, 20)};
        const double len = (rnd() % 10) ? 0.1 + 6 * unit() : 0;
        double d[3];
        rand_dir(d);
        lc.b = {(float)(lc.a.x + d[0] * len), (float)(lc.a.y + d[1] * len), (float)(lc.a.z + d[2] * len)};
        for (int i = 0; i < lc.n; ++i) {
            const double t = unit() * 1.4 - 0.2;
            double c[3] = {lc.a.x + (lc.b.x - lc.a.x) * t, lc.a.y + (lc.b.y - lc.a.y) * t, lc.a.z + (lc.b.z - lc.a.z) * t};
            if (rnd() % 4 == 0)
                for (double& x : c) x += unit() - 0.5;
            gen_tri(lc.poly[i], c, 0.2 + 3 * unit());
        }
        if (rnd() % 30 == 0) (&lc.b.x)[rnd() % 3] = gen_float();
    } else {
        gen_obb(lc.box, {uniform(-20, 20), uniform(-20, 20), uniform(-20, 20)}, 0);
        ObbView& o = *reinterpret_cast<ObbView*>(lc.box);
        o.center = {uniform(-20, 20), uniform(-20, 20), uniform(-20, 20)};
        const double r = obb_reach(o);
        // Half diagonal in world units (the axes carry the scale).
        double hd = 0;
        for (int k = 0; k < 3; ++k) {
            const float* m = o.rows + 3 * k;
            const double e = (&o.ext.x)[k];
            hd += e * e * ((double)m[0] * m[0] + (double)m[1] * m[1] + (double)m[2] * m[2]);
        }
        hd = __builtin_sqrt(hd);
        for (int i = 0; i < lc.n; ++i) {
            if ((op == Q_OBB || op == Q_FREE || op == Q_BEST) && rnd() % 4) {
                // grazing: a small triangle around a point near the box's
                // surface (a face centre pushed out or in a little)
                const int k = (int)(rnd() % 3);
                const float* m = o.rows + 3 * k;
                const double sgn = (rnd() & 1) ? 1 : -1, f = (&o.ext.x)[k] * (0.9 + 0.25 * unit());
                double c[3] = {o.center.x + sgn * f * m[0], o.center.y + sgn * f * m[1], o.center.z + sgn * f * m[2]};
                for (int j = 0; j < 3; ++j) c[j] += (unit() - 0.5) * hd * 0.5;
                gen_tri(lc.poly[i], c, 0.05 + hd * unit());
                continue;
            }
            const CcCoord3d p = around(o.center, r * (rnd() % 3 ? 0.8 : 2.0));
            const double c[3] = {p.x, p.y, p.z};
            gen_tri(lc.poly[i], c, 0.3 + 4 * unit());
        }
        double d[3];
        rand_dir(d);
        const double m = (rnd() % 6) ? 0.05 + 3 * unit() : 0;
        lc.v = {(float)(d[0] * m), (float)(d[1] * m), (float)(d[2] * m)};
        if (rnd() % 5 == 0) (&lc.v.x)[rnd() % 3] = 0;
        if (rnd() % 30 == 0) (&lc.v.x)[rnd() % 3] = special();
    }
}

// One case on a DLL (d = 0 original, 1 ours; fn its export) or a port
// (fn == nullptr, the original's pools).
template <class X>
static int list_run(int d, const void* fn, ListOp op, const ListCase& lc, u32* out) {
    using CL = Coll<X, TestEnv>;
    use_pools(d);
    CollidedPolyList* l = TestEnv::new_poly_list();
    use_pools(0);
    memcpy((u32*)l + 3, lc.list + 3, 0x48 - 12);
    // Pushed at the head: create in reverse so that the list runs 0..n-1.
    for (int i = lc.n - 1; i >= 0; --i) {
        use_pools(d);
        CollidedPoly* p = TestEnv::new_poly(l);
        use_pools(0);
        memcpy((u32*)p + 4, lc.poly[i] + 4, 0x8c - 16);
    }
    alignas(16) static u32 box[27];
    alignas(16) static CcCoord3d a, b, v;
    memcpy(box, lc.box, sizeof box);
    a = lc.a, b = lc.b, v = lc.v;
    u32 ret = 0;
    if (fn) {
        if (op == Q_SEGMENT) {
            const u32 args[2] = {(u32)&a, (u32)&b};
            ret = call_thiscall(fn, l, args, 2, nullptr) & 0xff;
        } else if (op == Q_PLANE_FREE) {
            const u32 args[2] = {(u32)box, (u32)&v};
            ret = call_thiscall(fn, l, args, 2, nullptr);
        } else if (op == Q_OBB) {
            const u32 args[2] = {(u32)box, (u32)lc.flag};
            ret = call_thiscall(fn, l, args, 2, nullptr);
        } else if (op == Q_FREE) {
            const u32 args[3] = {(u32)box, (u32)lc.flag, (u32)&v};
            ret = call_thiscall(fn, l, args, 3, nullptr);
        } else {
            const u32 arg = (u32)box;
            ret = call_thiscall(fn, l, &arg, 1, nullptr);
        }
    } else {
        if (op == Q_SEGMENT) ret = CL::list_segment(*l, a, b);
        else if (op == Q_PLANE_FREE) ret = (u32)CL::list_plane_free(*l, *reinterpret_cast<ObbView*>(box), v);
        else if (op == Q_OBB) ret = (u32)CL::list_obb(*l, *reinterpret_cast<ObbView*>(box), lc.flag != 0);
        else if (op == Q_FREE) ret = (u32)CL::list_free(*l, *reinterpret_cast<ObbView*>(box), lc.flag != 0, v);
        else ret = (u32)CL::list_best_free(*l, *reinterpret_cast<ObbView*>(box));
    }
    int k = 0;
    out[k++] = ret;
    out[k++] = (u32)l->count;
    for (int i = 3; i < 0x48 / 4; ++i) out[k++] = ((u32*)l)[i];
    for (CollidedPoly* p = l->head; p && k < 4000; p = p->next)
        for (int i = 4; i < 0x8c / 4; ++i) out[k++] = ((u32*)p)[i];
    if (op != Q_SEGMENT) out[k++] = box[0] == lc.box[0] && !memcmp(box + 1, lc.box + 1, 26 * 4);
    vdelete(l);
    for (int i = 0; i < k; ++i) out[i] = norm_pool(out[i]);
    return k;
}

static int run_polylists(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < Q_COUNT; ++op) {
        const void* fo = GetProcAddress(orig, kListNames[op]);
        const void* fn = GetProcAddress(ours, kListNames[op]);
        if (fo && fn && fo != fn && (!filter || filter_hit(kListLabels[op], filter))) any = true;
    }
    if (!any) return 0;
    if (!find_pools(orig, ours)) {
        printf("%-42s pools not found: skipped\n", "PhCollidedPolyList");
        return 1;
    }
    int failures = 0;
    for (int op = 0; op < Q_COUNT; ++op) {
        if (filter && !filter_hit(kListLabels[op], filter)) continue;
        const void* fo = GetProcAddress(orig, kListNames[op]);
        const void* fn = GetProcAddress(ours, kListNames[op]);
        if (!fo || !fn || fo == fn) continue;
        printf("%-42s ", kListLabels[op]);
        fflush(nullptr);
        g_rng = 0x1157u ^ cw ^ ((u64)op << 40);
        memset(g_best_axis, 0, sizeof g_best_axis);
        Stat sd = {}, s2 = {}, s1 = {};
        int shown = 0, shown_float = 0, hits = 0;
        for (int it = 0; it < iterations; ++it) {
            static ListCase lc;
            gen_list_case((ListOp)op, lc);
            static u32 wa[4096], wb[4096], wx[4096], wy[4096];
            set_cw(cw);
            const int na = list_run<long double>(0, fo, (ListOp)op, lc, wa);
            if (fpu_tags() != 0xffff) ++sd.leaks, fpu_reset(cw);
            const int nb = list_run<long double>(1, fn, (ListOp)op, lc, wb);
            if (fpu_tags() != 0xffff) ++sd.leaks, fpu_reset(cw);
            if (op == Q_BEST) {  // coverage: the long double port, counting the winning axes
                g_count_axes = true;
                list_run<long double>(0, nullptr, (ListOp)op, lc, wx);
                g_count_axes = false;
            }
            const int nx = list_run<double>(0, nullptr, (ListOp)op, lc, wx);
            const int ny = list_run<float>(0, nullptr, (ListOp)op, lc, wy);
            set_cw(cw);
            if (wa[0]) ++hits;
            const Diff dd = con_diff(wa, na, wb, nb);
            add(sd, dd);
            add(s2, con_diff(wa, na, wx, nx));
            const Diff df = con_diff(wa, na, wy, ny);
            add(s1, df);
            if (!df.exact && dd.exact && shown_float < examples && cw == 0x007f) {  // the float variant's misses at pc24
                ++shown_float;
                printf("\n  float variant miss %d (%d polys; %d vs %d words):", it, lc.n, na, ny);
                for (int i = 0, m = 0; i < na && i < ny && m < 6; ++i)
                    if (wa[i] != wy[i]) printf(" [%d] %08x/%08x", i, wa[i], wy[i]), ++m;
                printf("\n    box");
                for (int i = 0; i < 27; ++i) printf(" %08x", lc.box[i]);
                printf("\n");
            }
            if (!dd.exact && shown < examples) {
                ++shown;
                printf("  mismatch %d (%d vs %d words, %d polys):\n", it, na, nb, lc.n);
                for (int i = 0; i < na && i < nb; ++i)
                    if (wa[i] != wb[i]) {
                        printf("    first difference at word %d: %08x vs %08x\n", i, wa[i], wb[i]);
                        break;
                    }
            }
        }
        const bool ok = sd.exact == sd.n && !sd.leaks;
        if (!ok) ++failures;
        printf("%8u %12s %9.4f%% %6u %6I64d %9.4f%% %6u %6I64d  (%d true)\n", sd.n, ok ? "exact" : sd.leaks ? "LEAK" : "DIFF",
               100.0 * s2.exact / s2.n, s2.over1, s2.max_ulp, 100.0 * s1.exact / s1.n, s1.over1, s1.max_ulp, hits);
        if (op == Q_BEST) {  // the long double port's winning axes: id (plane 0, axes 1-3, crosses 4-12) +/-
            printf("  axes:");
            for (int a = 0; a < 13; ++a) printf(" %d:%u/%u", a, g_best_axis[a][0], g_best_axis[a][1]);
            printf("\n");
        }
        fflush(nullptr);
    }
    return failures;
}
