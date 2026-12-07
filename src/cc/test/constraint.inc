// Included by ccdiff.cpp. CcConstraint / CcConstraintPlane: plane lists are
// built for each variant separately (pointers differ), and compared by
// structure: the planes in list order, each one's normal, owner, prev and
// active_next as list indices (docs/port/cc-replacement.md, "Step 3.2").

static const int kMaxPlanes = 8;

// A plain stand-in for CcConstraint (same layout): a static object of a class
// with a constructor and destructor would need the CRT's static init and atexit.
struct RawCon {
    CcConstraintPlane* head;
    operator CcConstraint&() { return *reinterpret_cast<CcConstraint*>(this); }
};

struct ConList {
    alignas(16) RawCon con;
    CcConstraintPlane* nodes[kMaxPlanes + 1];
    int n;
    int built;  // planes from the template; a plane added later has an unset active_next
};

static void* cc_new(size_t n) { return ::operator new(n); }  // msvcrt, as both DLLs

static void gen_normal(CcCoord3d& v) {
    const u32 r = rnd() % 100;
    if (r < 85) {
        double a[3], len = 0;
        for (double& x : a) x = unit() * 2 - 1, len += x * x;
        len = __builtin_sqrt(len) + 1e-9;
        v = {(float)(a[0] / len), (float)(a[1] / len), (float)(a[2] / len)};
    } else {
        v = {gen_float(), gen_float(), gen_float()};
    }
}

// Planes from the template normals; the list is built head first so that
// nodes[i] is the i-th plane in list order.
static void build(ConList& l, const CcCoord3d* normals, int n, const u32* active_garbage) {
    l.n = n;
    l.built = n;
    l.con.head = nullptr;
    for (int i = n - 1; i >= 0; --i) {
        auto* p = static_cast<CcConstraintPlane*>(cc_new(sizeof(CcConstraintPlane)));
        p->n = normals[i];
        p->owner = &static_cast<CcConstraint&>(l.con);
        p->next = l.con.head;
        if (p->next) p->next->prev = p;
        p->prev = nullptr;
        memcpy(&p->active_next, &active_garbage[i], 4);
        l.con.head = p;
        l.nodes[i] = p;
    }
}

static int index_of(const ConList& l, const CcConstraintPlane* p) {
    if (!p) return -1;
    for (int i = 0; i < l.n; ++i)
        if (l.nodes[i] == p) return i;
    return -2;  // not one of ours (garbage or new)
}

// The list as words: count, then per plane in list order the normal, owner
// flag, prev index and active_next index; for planes not reachable, nothing.
static int snapshot(const ConList& l, u32* w) {
    int k = 0;
    int count = 0;
    w[k++] = 0;
    for (const CcConstraintPlane* p = l.con.head; p && count < 16; p = p->next, ++count) {
        w[k++] = bits_of(p->n.x), w[k++] = bits_of(p->n.y), w[k++] = bits_of(p->n.z);
        w[k++] = (void*)p->owner == (void*)&l.con;
        w[k++] = (u32)index_of(l, p->prev);
        const int self = index_of(l, p);
        const int a = index_of(l, p->active_next);
        u32 raw;
        memcpy(&raw, &p->active_next, 4);
        w[k++] = (self < 0 || self >= l.built) ? 0 : a == -2 ? raw : (u32)a;
    }
    w[0] = (u32)count;
    return k;
}

static void free_list(ConList& l) {
    while (CcConstraintPlane* p = l.con.head) {
        l.con.head = p->next;
        ::operator delete(p);
    }
}

struct ConApi {
    const void *attempt, *add, *clear, *dtor, *overrides, *pctor, *pdtor;
    bool load(void* d) {
        attempt = GetProcAddress(d, "?AttemptMove@CcConstraint@@QAE?AVCcCoord3d@@V2@@Z");
        add = GetProcAddress(d, "?AddPlane@CcConstraint@@QAEXAAVCcCoord3d@@@Z");
        clear = GetProcAddress(d, "?ClearPlanes@CcConstraint@@QAEXXZ");
        dtor = GetProcAddress(d, "??1CcConstraint@@QAE@XZ");
        overrides = GetProcAddress(d, "?Overrides@CcConstraintPlane@@QAE_NPAV1@AAVCcCoord3d@@@Z");
        pctor = GetProcAddress(d, "??0CcConstraintPlane@@QAE@PAVCcConstraint@@@Z");
        pdtor = GetProcAddress(d, "??1CcConstraintPlane@@QAE@XZ");
        return attempt && add && clear && dtor && overrides && pctor && pdtor;
    }
};

enum ConOp { C_ATTEMPT, C_ADD, C_CLEAR, C_DTOR, C_OVERRIDES, C_PCTOR, C_PDTOR, C_COUNT };
static const char* const kConLabels[C_COUNT] = {
    "CcConstraint::AttemptMove", "CcConstraint::AddPlane", "CcConstraint::ClearPlanes",
    "CcConstraint::~CcConstraint", "CcConstraintPlane::Overrides", "CcConstraintPlane::CcConstraintPlane",
    "CcConstraintPlane::~CcConstraintPlane"};

struct ConCase {
    CcCoord3d normals[kMaxPlanes];
    u32 garbage[kMaxPlanes];
    int n;
    CcCoord3d v, extra;
    int pick;
};

static void gen_con_case(ConCase& c, ConOp op) {
    c.n = (int)(rnd() % (kMaxPlanes - 1));
    if (op == C_OVERRIDES && c.n < 2) c.n = 2;
    if (op == C_PDTOR && c.n < 1) c.n = 1;
    for (int i = 0; i < c.n; ++i) {
        gen_normal(c.normals[i]);
        if (i && rnd() % 6 == 0) {  // nearly parallel to an earlier one
            c.normals[i] = c.normals[rnd() % i];
            c.normals[i].x += uniform(-0.02, 0.02);
        }
        c.garbage[i] = rnd();
    }
    const u32 r = rnd() % 100;
    if (r < 70)
        c.v = {uniform(-5, 5), uniform(-5, 5), uniform(-5, 5)};
    else
        c.v = {gen_float(), gen_float(), gen_float()};
    gen_normal(c.extra);
    if (op == C_ADD && c.n && rnd() % 3 == 0) {  // near-duplicate normal
        c.extra = c.normals[rnd() % c.n];
        if (rnd() & 1) c.extra.y += uniform(-0.05, 0.05);
    }
    c.pick = c.n ? (int)(rnd() % c.n) : 0;
}

// One operation on a fresh list; result words: the returned vector or bool,
// then the list snapshot.
static int con_dll(const ConApi& api, ConOp op, const ConCase& cs, u32* w) {
    static ConList l;
    build(l, cs.normals, cs.n, cs.garbage);
    int k = 0;
    CcCoord3d v = cs.v, e = cs.extra;
    u32 out[3] = {0, 0, 0};
    switch (op) {
    case C_ATTEMPT: {
        u32 a[4] = {(u32)out, bits_of(v.x), bits_of(v.y), bits_of(v.z)};
        call_thiscall(api.attempt, &l.con, a, 4, nullptr);
        break;
    }
    case C_ADD: {
        u32 a[1] = {(u32)&e};
        call_thiscall(api.add, &l.con, a, 1, nullptr);
        if (l.con.head && index_of(l, l.con.head) == -2) l.nodes[l.n++] = l.con.head;
        break;
    }
    case C_CLEAR:
    case C_DTOR:
        call_thiscall(op == C_CLEAR ? api.clear : api.dtor, &l.con, nullptr, 0, nullptr);
        l.n = 0;
        break;
    case C_OVERRIDES: {
        u32 a[2] = {(u32)l.nodes[1], (u32)&v};
        out[0] = call_thiscall(api.overrides, l.nodes[0], a, 2, nullptr) & 0xff;
        break;
    }
    case C_PCTOR: {
        auto* p = static_cast<CcConstraintPlane*>(cc_new(sizeof(CcConstraintPlane)));
        p->n = e;
        memset(&p->owner, 0x5a, 16);
        u32 a[1] = {(u32)&l.con};
        call_thiscall(api.pctor, p, a, 1, nullptr);
        l.nodes[l.n++] = p;
        break;
    }
    case C_PDTOR: {
        CcConstraintPlane* p = l.nodes[cs.pick];
        call_thiscall(api.pdtor, p, nullptr, 0, nullptr);
        ::operator delete(p);
        l.nodes[cs.pick] = nullptr;
        break;
    }
    default:
        break;
    }
    w[k++] = out[0], w[k++] = out[1], w[k++] = out[2];
    k += snapshot(l, w + k);
    free_list(l);
    return k;
}

template <class X>
static int con_port(ConOp op, const ConCase& cs, u32* w) {
    using PP = Phys<X>;
    static ConList l;
    build(l, cs.normals, cs.n, cs.garbage);
    int k = 0;
    const CcCoord3d v = cs.v, e = cs.extra;
    u32 out[3] = {0, 0, 0};
    switch (op) {
    case C_ATTEMPT: {
        const CcCoord3d r = PP::con_attempt_move(l.con, v);
        out[0] = bits_of(r.x), out[1] = bits_of(r.y), out[2] = bits_of(r.z);
        break;
    }
    case C_ADD:
        PP::con_add_plane(l.con, e);
        if (l.con.head && index_of(l, l.con.head) == -2) l.nodes[l.n++] = l.con.head;
        break;
    case C_CLEAR:
    case C_DTOR:
        PP::con_clear(l.con);
        l.n = 0;
        break;
    case C_OVERRIDES:
        out[0] = PP::plane_overrides(*l.nodes[0], *l.nodes[1], v);
        break;
    case C_PCTOR: {
        auto* p = static_cast<CcConstraintPlane*>(cc_new(sizeof(CcConstraintPlane)));
        p->n = e;
        memset(&p->owner, 0x5a, 16);
        PP::plane_link(p, &static_cast<CcConstraint&>(l.con));
        l.nodes[l.n++] = p;
        break;
    }
    case C_PDTOR: {
        CcConstraintPlane* p = l.nodes[cs.pick];
        PP::plane_unlink(p);
        ::operator delete(p);
        l.nodes[cs.pick] = nullptr;
        break;
    }
    default:
        break;
    }
    w[k++] = out[0], w[k++] = out[1], w[k++] = out[2];
    k += snapshot(l, w + k);
    free_list(l);
    return k;
}

static Diff con_diff(const u32* a, int na, const u32* b, int nb) {
    Diff d = {true, 0};
    if (na != nb) return {false, (i64)1 << 32};
    for (int i = 0; i < na; ++i)
        if (a[i] != b[i]) {
            d.exact = false;
            const i64 u = ulp(a[i], b[i]);
            if (u > d.max_ulp) d.max_ulp = u;
        }
    return d;
}

static int run_constraints(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    ConApi ao, an;
    if (!ao.load(orig) || !an.load(ours) || ao.attempt == an.attempt) return 0;
    int failures = 0;
    for (int op = 0; op < C_COUNT; ++op) {
        if (filter && !filter_hit(kConLabels[op], filter)) continue;
        printf("%-42s ", kConLabels[op]);
        fflush(nullptr);
        g_rng = 0xc0115u ^ cw ^ ((u64)op << 36);
        Stat sd = {}, s2 = {}, s1 = {};
        int shown = 0;
        for (int it = 0; it < iterations; ++it) {
            ConCase cs;
            gen_con_case(cs, (ConOp)op);
            static u32 wa[256], wb[256], wx[256], wy[256];
            set_cw(cw);
            const int na = con_dll(ao, (ConOp)op, cs, wa);
            const int nb = con_dll(an, (ConOp)op, cs, wb);
            const int nx = con_port<double>((ConOp)op, cs, wx);
            const int ny = con_port<float>((ConOp)op, cs, wy);
            set_cw(cw);
            const Diff dd = con_diff(wa, na, wb, nb);
            add(sd, dd);
            add(s2, con_diff(wa, na, wx, nx));
            add(s1, con_diff(wa, na, wy, ny));
            if (!dd.exact && shown < examples) {
                ++shown;
                printf("  mismatch %d: %d planes, v %08x %08x %08x\n    orig", it, cs.n, bits_of(cs.v.x),
                       bits_of(cs.v.y), bits_of(cs.v.z));
                for (int i = 0; i < na && i < 24; ++i) printf(" %08x", wa[i]);
                printf("\n    dll ");
                for (int i = 0; i < nb && i < 24; ++i) printf(" %08x", wb[i]);
                printf("\n");
            }
        }
        const bool ok = sd.exact == sd.n;
        if (!ok) ++failures;
        printf("%8u %12s %9.4f%% %6u %6I64d %9.4f%% %6u %6I64d\n", sd.n, ok ? "exact" : "DIFF", 100.0 * s2.exact / s2.n,
               s2.over1, s2.max_ulp, 100.0 * s1.exact / s1.n, s1.over1, s1.max_ulp);
        fflush(nullptr);
    }
    return failures;
}
