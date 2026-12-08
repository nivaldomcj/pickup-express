// Included by ccdiff.cpp after line.inc. PhCollidedPolyList, PhCollidedPoly
// and PhCollidedRoom (docs/port/cc-replacement.md, "Step 3.3"): the pools, the
// links and the small queries.
//
// Both DLLs run the same random scripts: lists, polys (in a list or alone)
// and room chains created, linked, moved, unlinked, copied and deleted, the
// queries in between. After every step the whole used part of each pool is
// hashed (pool pointers and vftables normalised, below), so a difference in
// any slot, link, counter-driven address or return value shows at the step
// that made it. The pools are filled with the same pattern before each
// script, which starts and ends with every pool empty.

// ---- pool addresses, shared with sphere.inc and obb.inc --------------------

// Pools: 0 = PhCollidedPoly (2,048 x 0x8c), 1 = PhCollidedPolyList (32 x
// 0x48), 2 = PhCollidedRoom (32 x 0x10). The original's at these RVAs.
static const u32 kPoolSlot[3] = {0x8c, 0x48, 0x10};
static const u32 kPoolCount[3] = {2048, 32, 32};
// PUE1's Cc.dll (src/cc/release.h): its .data a page later (tools: the instructions
// that use them, in paired functions).
#ifdef PUX_PUE1
static const u32 kPoolRva[3] = {0x121698, 0x167698, 0x167f98};
#else
static const u32 kPoolRva[3] = {0x120698, 0x166698, 0x166f98};
#endif
static const char* const kPoolNew[3] = {"??2PhCollidedPoly@@SAPAXI@Z", "??2PhCollidedPolyList@@SAPAXI@Z",
                                        "??2PhCollidedRoom@@SAPAXI@Z"};
static const char* const kPoolDelete[3] = {"??3PhCollidedPoly@@SAXPAX@Z", "??3PhCollidedPolyList@@SAXPAX@Z",
                                           "??3PhCollidedRoom@@SAXPAX@Z"};
static const char* const kPoolVft[3] = {"??_7PhCollidedPoly@@6B@", "??_7PhCollidedPolyList@@6B@",
                                        "??_7PhCollidedRoom@@6B@"};
// The pool functions TestEnv (line.inc) allocates with: the original's, or
// ours while our DLL runs a case, so that each DLL's lists and rooms (the
// test's and the ones the call adds) come from the same pools.
static const void* g_pool_fns[2][6];
static void use_pools(int d) {
    *(const void**)&g_new_poly_list = g_pool_fns[d][0];
    *(const void**)&g_new_room = g_pool_fns[d][1];
    *(const void**)&g_new_poly = g_pool_fns[d][2];
    *(const void**)&g_poly_list_ctor = g_pool_fns[d][3];
    *(const void**)&g_room_ctor = g_pool_fns[d][4];
    *(const void**)&g_poly_ctor = g_pool_fns[d][5];
}

static u32 g_pool_base[2][3], g_pool_vft[2][3];
static bool g_pools_known;

// The pools' addresses: the slot operator new gives when the pool is empty
// (operator delete of it empties it again). Checked against the RVAs for the
// original. Called before anything is allocated in them.
static bool find_pools(void* orig, void* ours) {
    if (g_pools_known) return true;
    void* const dll[2] = {orig, ours};
    for (int d = 0; d < 2; ++d)
        for (int k = 0; k < 3; ++k) {
            auto nw = (void*(__cdecl*)(unsigned))GetProcAddress(dll[d], kPoolNew[k]);
            auto dl = (void(__cdecl*)(void*))GetProcAddress(dll[d], kPoolDelete[k]);
            if (!nw || !dl) return false;
            void* p = nw(kPoolSlot[k]);
            dl(p);
            g_pool_base[d][k] = (u32)p;
            g_pool_vft[d][k] = (u32)GetProcAddress(dll[d], kPoolVft[k]);
        }
    for (int k = 0; k < 3; ++k)
        if (g_pool_base[0][k] != (u32)orig + kPoolRva[k]) {
            printf("the original's PhCollided pool %d is at %08x, not at its RVA: not empty?\n", k, g_pool_base[0][k]);
            return false;
        }
    static const char* const names[6] = {
        "??2PhCollidedPolyList@@SAPAXI@Z", "??2PhCollidedRoom@@SAPAXI@Z", "??2PhCollidedPoly@@SAPAXI@Z",
        "??0PhCollidedPolyList@@QAE@XZ", "??0PhCollidedRoom@@QAE@PAVCcRoom@@AAPAV0@@Z",
        "??0PhCollidedPoly@@QAE@PAVPhCollidedPolyList@@@Z"};
    for (int d = 0; d < 2; ++d)
        for (int i = 0; i < 6; ++i)
            if (!(g_pool_fns[d][i] = GetProcAddress(dll[d], names[i]))) return false;
    g_pools_known = true;
    return true;
}

// A pool pointer becomes 0xc0000000 | pool << 24 | offset, a PhCollided*
// vftable 0xd0000000 | class, whichever DLL's: the original's and our pools
// sit at different addresses, so outputs are compared through this.
static u32 norm_pool(u32 w) {
    if (!g_pools_known) return w;
    for (int d = 0; d < 2; ++d)
        for (int k = 0; k < 3; ++k) {
            if (w - g_pool_base[d][k] < kPoolSlot[k] * kPoolCount[k]) return 0xc0000000u | (u32)k << 24 | (w - g_pool_base[d][k]);
            if (w == g_pool_vft[d][k]) return 0xd0000000u | (u32)k;
        }
    return w;
}

// ---- the scripts ---------------------------------------------------------

enum CollOp {
    K_NEW_LIST, K_NEW_POLY_IN, K_NEW_POLY, K_NEW_ROOM_IN, K_NEW_ROOM, K_DEL_POLY, K_DEL_LIST, K_DEL_ROOMS,
    K_SET_LIST, K_UNLINK, K_NEXT, K_NEXT_POLY, K_FROM_LIST, K_UNPROCESSED, K_COPY_POLY, K_COPY_LIST,
    K_COPY_ROOM, K_ASSIGN_POLY, K_ASSIGN_LIST, K_ASSIGN_ROOM, K_AVG_NORMAL, K_COUNT
};
static const char* const kCollLabels[K_COUNT] = {
    "PhCollidedPolyList()", "PhCollidedPoly(list)",
    "PhCollidedPoly()", "PhCollidedRoom(room, head)",
    "PhCollidedRoom()", "PhCollidedPoly: destructor + delete",
    "PhCollidedPolyList: destructor + delete", "PhCollidedRoom: destructor + delete",
    "PhCollidedPoly::SetPolyList", "PhCollidedPoly::Unlink", "PhCollidedPoly::GetNext",
    "PhCollidedPolyList::GetNextPoly", "PhCollidedRoom::GetRoomFromList", "PhCollidedRoom::GetUnprocessedRoom",
    "PhCollidedPoly(const&)", "PhCollidedPolyList(const&)",
    "PhCollidedRoom(const&)", "PhCollidedPoly::operator=", "PhCollidedPolyList::operator=",
    "PhCollidedRoom::operator=", "PhCollidedPolyList::GetAvgNormal"};

struct CollApi {
    void*(__cdecl* nw[3])(unsigned);
    void(__cdecl* del[3])(void*);
    const void *ctor[3], *copy[3], *dtor[3], *assign[3];
    const void *poly_ctor_list, *room_ctor_head, *next_poly, *avg, *next, *set_list, *unlink, *from_list, *unprocessed;
    bool load(void* m) {
        static const char* const ctor_n[3] = {"??0PhCollidedPoly@@QAE@XZ", "??0PhCollidedPolyList@@QAE@XZ",
                                              "??0PhCollidedRoom@@QAE@XZ"};
        static const char* const copy_n[3] = {"??0PhCollidedPoly@@QAE@ABV0@@Z", "??0PhCollidedPolyList@@QAE@ABV0@@Z",
                                              "??0PhCollidedRoom@@QAE@ABV0@@Z"};
        static const char* const dtor_n[3] = {"??1PhCollidedPoly@@UAE@XZ", "??1PhCollidedPolyList@@UAE@XZ",
                                              "??1PhCollidedRoom@@UAE@XZ"};
        static const char* const assign_n[3] = {"??4PhCollidedPoly@@QAEAAV0@ABV0@@Z",
                                                "??4PhCollidedPolyList@@QAEAAV0@ABV0@@Z",
                                                "??4PhCollidedRoom@@QAEAAV0@ABV0@@Z"};
        bool ok = true;
        for (int k = 0; k < 3; ++k) {
            *(const void**)&nw[k] = GetProcAddress(m, kPoolNew[k]);
            *(const void**)&del[k] = GetProcAddress(m, kPoolDelete[k]);
            ctor[k] = GetProcAddress(m, ctor_n[k]);
            copy[k] = GetProcAddress(m, copy_n[k]);
            dtor[k] = GetProcAddress(m, dtor_n[k]);
            assign[k] = GetProcAddress(m, assign_n[k]);
            ok = ok && nw[k] && del[k] && ctor[k] && copy[k] && dtor[k] && assign[k];
        }
        poly_ctor_list = GetProcAddress(m, "??0PhCollidedPoly@@QAE@PAVPhCollidedPolyList@@@Z");
        room_ctor_head = GetProcAddress(m, "??0PhCollidedRoom@@QAE@PAVCcRoom@@AAPAV0@@Z");
        next_poly = GetProcAddress(m, "?GetNextPoly@PhCollidedPolyList@@QAEPAVPhCollidedPoly@@PAV2@@Z");
        avg = GetProcAddress(m, "?GetAvgNormal@PhCollidedPolyList@@QAE?AVCcCoord3d@@XZ");
        next = GetProcAddress(m, "?GetNext@PhCollidedPoly@@QAEPAV1@XZ");
        set_list = GetProcAddress(m, "?SetPolyList@PhCollidedPoly@@QAEXPAVPhCollidedPolyList@@@Z");
        unlink = GetProcAddress(m, "?Unlink@PhCollidedPoly@@IAEXXZ");
        from_list = GetProcAddress(m, "?GetRoomFromList@PhCollidedRoom@@QAEPAV1@PAVCcRoom@@@Z");
        unprocessed = GetProcAddress(m, "?GetUnprocessedRoom@PhCollidedRoom@@QAEPAV1@XZ");
        return ok && poly_ctor_list && room_ctor_head && next_poly && avg && next && set_list && unlink && from_list &&
               unprocessed;
    }
};

// What the script keeps of the objects it made (decided from the script
// alone, never read back from a DLL, so both DLLs get the same steps).
static const int kCMaxPolys = 160, kCMaxLists = 12, kCMaxRooms = 24, kCMaxChains = 8;
struct CollState {
    u32 poly[kCMaxPolys], list[kCMaxLists], room[kCMaxRooms];
    int poly_list[kCMaxPolys];  // list index, -1 alone, -2 deleted
    bool list_live[kCMaxLists], room_live[kCMaxRooms];
    int room_chain[kCMaxRooms];
    u32 head[kCMaxChains];  // chain heads (the PhCollidedRoom*& of the constructor)
    bool chain_live[kCMaxChains];
    int np, nl, nr, nc;
};

static const u32 kFakeRooms[4] = {0, 0x00001000, 0x00002000, 0x00003000};

// One step's record: the op, its return value (normalised), three result
// words (GetAvgNormal) and a hash of the pools' used slots and the scratch.
struct CollStep {
    int op;
    u32 ret, res[3], hash;
};

static u32 g_scratch[2][0x8c / 4];  // copy targets (per DLL, pre-filled)

static u32 coll_hash(int d, const CollState& s) {
    u32 h = 2166136261u;
    auto mix = [&](u32 w) { h = (h ^ norm_pool(w)) * 16777619u; };
    const int used[3] = {s.np, s.nl, s.nr};
    for (int k = 0; k < 3; ++k) {
        const u32* p = (const u32*)g_pool_base[d][k];
        for (u32 i = 0; i < used[k] * kPoolSlot[k] / 4; ++i) mix(p[i]);
    }
    for (u32 w : g_scratch[d]) mix(w);
    for (int c = 0; c < s.nc; ++c) mix(s.head[c]);
    return h;
}

// A poly's data after construction: +0x10..+0x87 random, normals (+0x44)
// mostly unit-ish directions, sometimes anything.
static void fill_poly(u32 p) {
    u32* w = (u32*)p;
    for (int i = 4; i < 0x88 / 4; ++i) w[i] = rnd();
    float* n = (float*)(p + 0x44);
    const u32 r = rnd() % 10;
    if (r < 6) {
        double v[3], len = 0;
        for (double& x : v) x = unit() * 2 - 1, len += x * x;
        len = __builtin_sqrt(len) + 1e-9;
        for (int k = 0; k < 3; ++k) n[k] = (float)(v[k] / len);
    } else if (r < 9) {
        for (int k = 0; k < 3; ++k) n[k] = gen_float();
    } else {
        for (int k = 0; k < 3; ++k) n[k] = special();
    }
}

static int pick(const bool* live, int n) {
    int c = 0;
    for (int i = 0; i < n; ++i) c += live[i];
    if (!c) return -1;
    int k = (int)(rnd() % (u32)c);
    for (int i = 0; i < n; ++i)
        if (live[i] && k-- == 0) return i;
    return -1;
}
static int pick_live_poly(const CollState& s) {
    bool live[kCMaxPolys];
    for (int i = 0; i < s.np; ++i) live[i] = s.poly_list[i] != -2;
    return pick(live, s.np);
}

// Runs one script (seed) on one DLL; returns the number of steps.
static int coll_script(int d, const CollApi& a, u64 seed, int steps, CollStep* out) {
    g_rng = seed;
    static CollState s;
    memset(&s, 0, sizeof s);
    {  // the same pattern in both DLLs' pools (empty now) and scratch
        u64 save = g_rng;
        g_rng = 0x5eed5eedull;
        for (int k = 0; k < 3; ++k) {
            u32* p = (u32*)g_pool_base[d][k];
            const u32 n = (k == 0 ? kCMaxPolys : k == 1 ? kCMaxLists : kCMaxRooms) * kPoolSlot[k] / 4;
            for (u32 i = 0; i < n; ++i) p[i] = rnd() | 0xe0000000u;
        }
        g_rng = save;
    }
    int n = 0;
    for (int st = 0; st < steps; ++st) {
        CollStep& e = out[n];
        e.op = -1;
        e.ret = 0, e.res[0] = e.res[1] = e.res[2] = 0;
        const u32 r = rnd() % 100;
        const bool cleanup = st == steps - 1;
        if (cleanup) {
            // Free everything left, in an order that varies: lists (with their
            // polys), the polys left alone, the room chains.
            for (int i = 0; i < s.nl; ++i)
                if (s.list_live[i]) {
                    vdelete((void*)s.list[i]);
                    s.list_live[i] = false;
                    for (int j = 0; j < s.np; ++j)
                        if (s.poly_list[j] == i) s.poly_list[j] = -2;
                }
            for (int j = s.np - 1; j >= 0; --j)
                if (s.poly_list[j] != -2) vdelete((void*)s.poly[j]), s.poly_list[j] = -2;
            for (int c = 0; c < s.nc; ++c)
                if (s.chain_live[c] && s.head[c]) vdelete((void*)s.head[c]), s.chain_live[c] = false;
            // The pools are empty again: the next object of each class is the
            // first slot.
            for (int k = 0; k < 3; ++k) {
                void* p = a.nw[k](kPoolSlot[k]);
                e.res[k] = norm_pool((u32)p);
                a.del[k](p);
            }
            e.op = K_COUNT;
        } else if (r < 8 && s.nl < kCMaxLists) {
            e.op = K_NEW_LIST;
            const u32 p = (u32)a.nw[1](0x48);
            call_thiscall(a.ctor[1], (void*)p, nullptr, 0, nullptr);
            s.list[s.nl] = p, s.list_live[s.nl++] = true;
        } else if (r < 30 && s.np < kCMaxPolys) {
            const int l = pick(s.list_live, s.nl);
            const u32 p = (u32)a.nw[0](0x8c);
            if (l >= 0 && rnd() % 6) {
                e.op = K_NEW_POLY_IN;
                const u32 arg = s.list[l];
                call_thiscall(a.poly_ctor_list, (void*)p, &arg, 1, nullptr);
            } else {
                e.op = K_NEW_POLY;
                call_thiscall(a.ctor[0], (void*)p, nullptr, 0, nullptr);
            }
            fill_poly(p);
            s.poly[s.np] = p, s.poly_list[s.np++] = e.op == K_NEW_POLY_IN ? l : -1;
        } else if (r < 38 && s.nr < kCMaxRooms) {
            const u32 p = (u32)a.nw[2](0x10);
            int c = pick(s.chain_live, s.nc);
            if ((c < 0 || rnd() % 3 == 0) && s.nc < kCMaxChains) {
                c = s.nc++;
                s.head[c] = 0, s.chain_live[c] = true;
                if (rnd() & 1) {  // a chain started by the default constructor
                    e.op = K_NEW_ROOM;
                    call_thiscall(a.ctor[2], (void*)p, nullptr, 0, nullptr);
                    s.head[c] = p;
                }
            }
            if (e.op != K_NEW_ROOM && c >= 0) {
                e.op = K_NEW_ROOM_IN;
                const u32 args[2] = {kFakeRooms[rnd() % 4], (u32)&s.head[c]};
                call_thiscall(a.room_ctor_head, (void*)p, args, 2, nullptr);
            } else if (c < 0) {
                a.del[2]((void*)p);  // no chain could be made: give the slot back
                continue;
            }
            s.room[s.nr] = p, s.room_live[s.nr] = true, s.room_chain[s.nr++] = c;
        } else if (r < 48) {
            const int j = pick_live_poly(s);
            if (j < 0) continue;
            e.op = K_DEL_POLY;
            if (rnd() & 1) vdelete((void*)s.poly[j]);
            else call_thiscall(a.dtor[0], (void*)s.poly[j], nullptr, 0, nullptr), a.del[0]((void*)s.poly[j]);
            s.poly_list[j] = -2;
        } else if (r < 51) {
            const int l = pick(s.list_live, s.nl);
            if (l < 0) continue;
            e.op = K_DEL_LIST;
            if (rnd() & 1) vdelete((void*)s.list[l]);
            else call_thiscall(a.dtor[1], (void*)s.list[l], nullptr, 0, nullptr), a.del[1]((void*)s.list[l]);
            s.list_live[l] = false;
            for (int j = 0; j < s.np; ++j)
                if (s.poly_list[j] == l) s.poly_list[j] = -2;
        } else if (r < 54) {
            const int c = pick(s.chain_live, s.nc);
            if (c < 0) continue;
            e.op = K_DEL_ROOMS;
            if (s.head[c]) {
                if (rnd() & 1) vdelete((void*)s.head[c]);
                else call_thiscall(a.dtor[2], (void*)s.head[c], nullptr, 0, nullptr), a.del[2]((void*)s.head[c]);
            }
            s.chain_live[c] = false;
            for (int i = 0; i < s.nr; ++i)
                if (s.room_chain[i] == c) s.room_live[i] = false;
        } else if (r < 64) {
            const int j = pick_live_poly(s), l = pick(s.list_live, s.nl);
            if (j < 0 || l < 0) continue;
            e.op = K_SET_LIST;
            const u32 arg = s.list[l];
            call_thiscall(a.set_list, (void*)s.poly[j], &arg, 1, nullptr);
            s.poly_list[j] = l;
        } else if (r < 69) {
            const int j = pick_live_poly(s);
            if (j < 0) continue;
            e.op = K_UNLINK;
            call_thiscall(a.unlink, (void*)s.poly[j], nullptr, 0, nullptr);
            s.poly_list[j] = -1;
        } else if (r < 73) {
            const int j = pick_live_poly(s);
            if (j < 0) continue;
            e.op = K_NEXT;
            e.ret = call_thiscall(a.next, (void*)s.poly[j], nullptr, 0, nullptr);
        } else if (r < 77) {
            const int l = pick(s.list_live, s.nl), j = pick_live_poly(s);
            if (l < 0) continue;
            e.op = K_NEXT_POLY;
            const u32 arg = (j >= 0 && rnd() % 3) ? s.poly[j] : 0;
            e.ret = call_thiscall(a.next_poly, (void*)s.list[l], &arg, 1, nullptr);
        } else if (r < 81) {
            const int i = pick(s.room_live, s.nr);
            if (i < 0) continue;
            e.op = K_FROM_LIST;
            const u32 arg = kFakeRooms[rnd() % 4];
            e.ret = call_thiscall(a.from_list, (void*)s.room[i], &arg, 1, nullptr);
        } else if (r < 85) {
            const int i = pick(s.room_live, s.nr);
            if (i < 0) continue;
            e.op = K_UNPROCESSED;
            for (int k = 0; k < s.nr; ++k)  // processed flags, mostly set
                if (s.room_live[k]) *(unsigned char*)(s.room[k] + 0xc) = rnd() % 4 != 0;
            e.ret = call_thiscall(a.unprocessed, (void*)s.room[i], nullptr, 0, nullptr);
        } else if (r < 92) {
            // Copies into the scratch object (pre-filled), or poly assignment
            // between two live polys (it leaves the links alone).
            const int k = (int)(rnd() % 3), how = (int)(rnd() % 2);
            u32 src = 0, dst = (u32)g_scratch[d];
            if (k == 0) {
                const int j = pick_live_poly(s);
                if (j < 0) continue;
                src = s.poly[j];
                const int j2 = pick_live_poly(s);
                if (how && j2 >= 0 && rnd() & 1) dst = s.poly[j2];
            } else if (k == 1) {
                const int l = pick(s.list_live, s.nl);
                if (l < 0) continue;
                src = s.list[l];
            } else {
                const int i = pick(s.room_live, s.nr);
                if (i < 0) continue;
                src = s.room[i];
            }
            {
                u64 save = g_rng;
                g_rng = 0xc0b1e5ull + st;
                for (u32& w : g_scratch[d]) w = rnd() | 0xe0000000u;
                g_rng = save;
            }
            e.op = (how ? K_ASSIGN_POLY : K_COPY_POLY) + k;
            e.ret = call_thiscall(how ? a.assign[k] : a.copy[k], (void*)dst, &src, 1, nullptr) == dst;
        } else {
            const int l = pick(s.list_live, s.nl);
            if (l < 0) continue;
            e.op = K_AVG_NORMAL;
            static u32 v[3];
            const u32 arg = (u32)v;
            e.ret = call_thiscall(a.avg, (void*)s.list[l], &arg, 1, nullptr) == arg;
            memcpy(e.res, v, 12);
        }
        e.ret = norm_pool(e.ret);
        e.hash = coll_hash(d, s);
        ++n;
    }
    return n;
}

// The scripts on both DLLs, then GetAvgNormal's ports (double, float)
// against the long double one on lists built in the test.
static int run_collided(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    static CollApi ao, an;
    if (!ao.load(orig) || !an.load(ours) || ao.ctor[1] == an.ctor[1]) return 0;
    bool any = !filter;
    for (const char* l : kCollLabels) any = any || filter_hit(l, filter);
    if (!any) return 0;
    if (!find_pools(orig, ours)) {
        printf("%-42s pools not found: skipped\n", "PhCollided*");
        return 1;
    }
    static bool checked;
    int failures = 0;
    if (!checked) {
        // The last slot of each pool is never used: as the static
        // constructors left it (vftable, the rest of the zeroed .bss).
        checked = true;
        bool same = true;
        for (int k = 0; k < 3; ++k) {
            const u32* p = (const u32*)(g_pool_base[0][k] + (kPoolCount[k] - 1) * kPoolSlot[k]);
            const u32* q = (const u32*)(g_pool_base[1][k] + (kPoolCount[k] - 1) * kPoolSlot[k]);
            for (u32 i = 0; i < kPoolSlot[k] / 4; ++i) same = same && norm_pool(p[i]) == norm_pool(q[i]);
        }
        printf("%-42s %8u %12s\n", "PhCollided* pools: static constructors", 3u, same ? "exact" : "DIFF");
        if (!same) ++failures;
    }
    const int scripts = iterations / 200 > 4 ? iterations / 200 : 4, steps = 300;
    static CollStep ea[400], eb[400];
    u32 count[K_COUNT + 1] = {}, bad[K_COUNT + 1] = {};
    Stat s2 = {}, s1 = {};
    int shown = 0;
    for (int sc = 0; sc < scripts; ++sc) {
        const u64 seed = 0xc011ded0ull ^ cw ^ ((u64)sc << 32);
        set_cw(cw);
        const int na = coll_script(0, ao, seed, steps, ea);
        if (fpu_tags() != 0xffff) fpu_reset(cw), ++bad[K_COUNT];
        const int nb = coll_script(1, an, seed, steps, eb);
        if (fpu_tags() != 0xffff) fpu_reset(cw), ++bad[K_COUNT];
        set_cw(cw);
        for (int i = 0; i < na; ++i) ++count[ea[i].op];
        for (int i = 0; i < na && i < nb; ++i) {
            const CollStep &x = ea[i], &y = eb[i];
            if (x.op == y.op && x.ret == y.ret && x.hash == y.hash && !memcmp(x.res, y.res, 12)) continue;
            ++bad[x.op];
            if (shown++ < examples)
                printf("  script %d step %d (%s): orig ret %08x res %08x %08x %08x hash %08x, ours op %d ret %08x res "
                       "%08x %08x %08x hash %08x\n",
                       sc, i, x.op < K_COUNT ? kCollLabels[x.op] : "cleanup", x.ret, x.res[0], x.res[1], x.res[2],
                       x.hash, y.op, y.ret, y.res[0], y.res[1], y.res[2], y.hash);
            break;  // the rest of the script follows from a different state
        }
        if (na != nb) ++bad[K_COUNT];
        // The script's own bookkeeping: the original's pools end empty.
        for (int k = 0; k < 3; ++k)
            if (!na || ea[na - 1].op != K_COUNT || ea[na - 1].res[k] != (0xc0000000u | (u32)k << 24)) ++bad[K_COUNT];
    }
    // Every slot back to the state the static constructors left (the last
    // slot's, never used): at exit the original destroys the slots, and the
    // scripts' leftovers there point at freed objects.
    for (int d = 0; d < 2; ++d)
        for (int k = 0; k < 3; ++k) {
            unsigned char* const base = (unsigned char*)g_pool_base[d][k];
            const unsigned char* const last = base + (kPoolCount[k] - 1) * kPoolSlot[k];
            for (u32 i = 0; i + 1 < kPoolCount[k]; ++i) memcpy(base + i * kPoolSlot[k], last, kPoolSlot[k]);
        }
    // GetAvgNormal against the ports: lists of random polys built in the test.
    {
        static CollidedPoly polys[64];
        static CollidedPolyList list;
        g_rng = 0xa76u ^ cw;
        for (int it = 0; it < iterations; ++it) {
            const int n = (int)(rnd() % 6 == 0 ? 0 : rnd() % 64);
            list.head = nullptr;
            for (int j = 0; j < n; ++j) {
                fill_poly((u32)&polys[j]);
                polys[j].next = list.head;
                list.head = &polys[j];
            }
            if (n == 1 && rnd() % 4 == 0) polys[0].normal = {0, 1, 0};  // exactly unit
            const CcCoord3d a = Coll<long double, TestEnv>::avg_normal(list);
            const CcCoord3d x = Coll<double, TestEnv>::avg_normal(list);
            const CcCoord3d y = Coll<float, TestEnv>::avg_normal(list);
            add(s2, con_diff((const u32*)&a, 3, (const u32*)&x, 3));
            add(s1, con_diff((const u32*)&a, 3, (const u32*)&y, 3));
        }
    }
    for (int op = 0; op <= K_COUNT; ++op) {
        const char* label = op < K_COUNT ? kCollLabels[op] : "PhCollided* pools: emptied, leaks";
        if (filter && !filter_hit(label, filter)) continue;
        const bool ok = !bad[op];
        if (!ok) ++failures;
        printf("%-42s %8u %12s", label, count[op], ok ? "exact" : "DIFF");
        if (op == K_AVG_NORMAL)
            printf(" %9.4f%% %6u %6I64d %9.4f%% %6u %6I64d", 100.0 * s2.exact / s2.n, s2.over1, s2.max_ulp,
                   100.0 * s1.exact / s1.n, s1.over1, s1.max_ulp);
        printf("\n");
    }
    fflush(nullptr);
    return failures;
}
