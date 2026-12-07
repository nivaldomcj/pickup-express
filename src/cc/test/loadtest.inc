// Included by ccdiff.cpp after rooms.inc. CcRoom::LoadScene
// (docs/port/cc-replacement.md, "Step 4.4.5.3"): every .ccf file under the game
// folder is loaded by the original's LoadScene and by ours into a fresh world
// (the original's constructor in both runs) in a big arena, with several
// flag sets for the small files; the two arenas are compared word by word
// (vftables as tokens), with the deletes in order, the result and the
// callback's messages. The texture group has no device (as the town test's).
//
// The loader's helpers (texture images) use msvcrt's malloc, calloc and
// realloc, so during this test those go to the arena too.

namespace load_test {

extern "C" {
__declspec(dllimport) void* __stdcall VirtualAlloc(void*, u32, u32, u32);
__declspec(dllimport) void* __stdcall FindFirstFileA(const char*, void*);
__declspec(dllimport) int __stdcall FindNextFileA(void*, void*);
__declspec(dllimport) int __stdcall FindClose(void*);
}  // fopen, fread, fclose: streams.inc

// A whole file into buf (at most cap bytes); its length, or -1.
static int read_file(const char* path, unsigned char* buf, u32 cap) {
    FILE* f = fopen(path, "rb");
    if (!f) return -1;
    const u32 n = fread(buf, 1, cap, f);
    fclose(f);
    return (int)n;
}

struct FindData {  // WIN32_FIND_DATAA
    u32 attributes;
    u32 times[6];
    u32 size_high, size_low;
    u32 reserved[2];
    char name[260];
    char alt[14];
};

static char g_files[128][160];
static u32 g_sizes[128];
static int g_nfiles;

static bool ends_ccf(const char* s) {
    int n = 0;
    while (s[n]) ++n;
    return n > 4 && s[n - 4] == '.' && (s[n - 3] | 32) == 'c' && (s[n - 2] | 32) == 'c' && (s[n - 1] | 32) == 'f';
}
static void walk(const char* dir) {
    char pat[200];
    int n = 0;
    for (const char* p = dir; *p && n < 190; ++p) pat[n++] = *p;
    if (n) pat[n++] = '\\';
    pat[n++] = '*';
    pat[n] = 0;
    FindData fd;
    void* h = FindFirstFileA(pat, &fd);
    if (h == (void*)-1) return;
    do {
        if (fd.name[0] == '.') continue;
        char path[160];
        int k = 0;
        for (const char* p = dir; *p && k < 150; ++p) path[k++] = *p;
        if (k) path[k++] = '\\';
        for (const char* p = fd.name; *p && k < 159; ++p) path[k++] = *p;
        path[k] = 0;
        if (fd.attributes & 0x10) {
            walk(path);
        } else if (ends_ccf(path) && g_nfiles < 128) {
            memcpy(g_files[g_nfiles], path, sizeof path);
            g_sizes[g_nfiles++] = fd.size_low;
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}
static int path_cmp(const char* a, const char* b) {
    for (;; ++a, ++b) {
        const int x = *a | 32, y = *b | 32;
        if (x != y || !*a) return x - y;
    }
}

// ---- malloc, calloc, realloc into the arena (an 8-byte size header) ----------

static void*(__cdecl* g_heap_malloc)(unsigned);
static void*(__cdecl* g_heap_calloc)(unsigned, unsigned);
static void*(__cdecl* g_heap_realloc)(void*, unsigned);
static bool in_arena(void* p) { return (u32)((unsigned char*)p - g_arena) < g_arena_cap; }
static void* arena_malloc(unsigned n) {
    u32* h = (u32*)arena_alloc(n + 8);
    h[0] = n;
    return h + 2;
}
static void* __cdecl hook_malloc(unsigned n) { return g_arena_on ? arena_malloc(n) : g_heap_malloc(n); }
static void* __cdecl hook_calloc(unsigned a, unsigned b) {
    if (!g_arena_on) return g_heap_calloc(a, b);
    void* p = arena_malloc(a * b);
    memset(p, 0, a * b);
    return p;
}
static void* __cdecl hook_realloc(void* p, unsigned n) {
    if (p && !in_arena(p)) return g_heap_realloc(p, n);
    if (!g_arena_on) return g_heap_realloc(p, n);
    void* q = arena_malloc(n);
    if (p) {
        const u32 old = ((u32*)p)[-2];
        memcpy(q, p, old < n ? old : n);
        hook_free(p);
    }
    return q;
}
static bool hook_malloc_family(void* orig, void* ours) {
    static bool done;
    if (done) return true;
    const char* const names[3] = {"malloc", "calloc", "realloc"};
    void* const hooks[3] = {(void*)&hook_malloc, (void*)&hook_calloc, (void*)&hook_realloc};
    void* const mods[2] = {orig, ours};
    for (int k = 0; k < 3; ++k)
        for (int d = 0; d < 2; ++d) {
            void** slot = find_import(mods[d], "msvcrt.dll", names[k]);
            if (!slot) continue;
            if (k == 0 && !g_heap_malloc) g_heap_malloc = (void*(__cdecl*)(unsigned))*slot;
            if (k == 1 && !g_heap_calloc) g_heap_calloc = (void*(__cdecl*)(unsigned, unsigned))*slot;
            if (k == 2 && !g_heap_realloc) g_heap_realloc = (void*(__cdecl*)(void*, unsigned))*slot;
            u32 old;
            VirtualProtect(slot, 4, 0x04, &old);
            *slot = hooks[k];
            VirtualProtect(slot, 4, old, &old);
        }
    done = g_heap_malloc && g_heap_calloc && g_heap_realloc;
    return done;
}

// ---- the runs ------------------------------------------------------------------

static const int kVft = 19;
static const char* const kLoadVft[kVft] = {
    "??_7CcPolyPaintFlat@@6B@", "??_7CcPolyPaintTri@@6B@", "??_7CcPolyPaintTriF@@6B@",
    "??_7CcMesh@@6B@",      "??_7CcObject@@6B@",      "??_7CcNull@@6B@",         "??_7CcBlueprint@@6B@",
    "??_7CcRoom@@6B@",      "??_7CcWorld@@6B@",       "??_7CcBspTree@@6B@",      "??_7CcBspNode@@6B@",
    "??_7CcBspNodePoly@@6B@", "??_7CcSrtNode@@6B@",   "??_7CcNamedSrtNode@@6B@", "??_7CcBspPoly@@6B@",
    "??_7CcBspPolyList@@6B@", "??_7CcCustomObject@@6BCcSrtNode@@@", "??_7CcObjPolygon@@6B@",
    "??_7CcLight@@6B@"};
static u32 g_vft[2][kVft];
static const void* g_load[2];
static const void* g_save[2];

// A deep stack paint (the loaders' frames are big).
__attribute__((noinline)) static void paint_deep(int n = 10) {
    volatile unsigned char buf[3000];  // frames under a page: no stack probe
    for (unsigned i = 0; i < sizeof buf; ++i) buf[i] = 0xcd;
    if (n) paint_deep(n - 1);
}
// The arena's allocations (offset, size) of the current run, for the report.
static u32* g_alloc_off;
static u32 g_nalloc;
static const void* g_world_ctor;
static const void* g_group_ctor;

struct Run {
    u32 used, ndel, ret, cb_calls, cb_hash;
};
static Run load_run(int v, const char* path, int flags, bool callback) {
    u32* const glob = room_test::g_wglob[0];
    const u32 saved = *glob, saved_prev = saved ? ((u32*)saved)[0x54 / 4] : 0;
    *glob = 0;
    arena_reset();
    g_arena_on = true;
    set_cw(0x027f);
    srt_test::paint_stack();
    void* world = arena_alloc(0x80);
    call_thiscall(g_world_ctor, world, nullptr, 0, nullptr);
    void* group = arena_alloc(0x18);
    const u32 no_device = 0;
    call_thiscall(g_group_ctor, group, &no_device, 1, nullptr);
    room_test::g_cb_calls = room_test::g_cb_hash = 0;
    {
        void (room_test::FakeCallback::*f)(float, char*) = &room_test::FakeCallback::report;
        memcpy(&room_test::g_cb_vft[0], &f, 4);
        room_test::g_cb_obj[0] = (u32)room_test::g_cb_vft;
    }
    const u32 args[4] = {(u32)path, (u32)group, (u32)flags, callback ? (u32)room_test::g_cb_obj : 0};
    paint_deep();
    const u32 ret = call_thiscall(g_load[v], world, args, 4, nullptr);
    g_arena_on = false;
    *glob = saved;
    if (saved) ((u32*)saved)[0x54 / 4] = saved_prev;
    return {g_arena_used, (u32)g_ndel, ret, room_test::g_cb_calls, room_test::g_cb_hash};
}
static u32 token(u32 x) {
    for (int d = 0; d < 2; ++d)
        for (int c = 0; c < kVft; ++c)
            if (x == g_vft[d][c] && x) return 0x7ff79000u + (u32)c;
    return x;
}

static int run_load(void* orig, void* ours, int examples, const char* filter) {
    g_load[0] = GetProcAddress(orig, "?LoadScene@CcRoom@@QAEPAVCcLoadedScene@@PADPAVGtTextureGroup@@HPAVCcCallback@@@Z");
    g_load[1] = GetProcAddress(ours, "?LoadScene@CcRoom@@QAEPAVCcLoadedScene@@PADPAVGtTextureGroup@@HPAVCcCallback@@@Z");
    g_save[0] = GetProcAddress(orig, "?SaveScene@CcRoom@@QAEHPADH@Z");
    g_save[1] = GetProcAddress(ours, "?SaveScene@CcRoom@@QAEHPADH@Z");
    if (g_load[0] == g_load[1] && g_save[0] == g_save[1]) return 0;
    if (filter && !filter_hit("CcRoom::LoadScene", filter) && !filter_hit("CcRoom::SaveScene", filter)) return 0;
    g_world_ctor = GetProcAddress(orig, "??0CcWorld@@QAE@XZ");
    g_group_ctor = GetProcAddress(orig, "??0GtTextureGroup@@QAE@PAVGtDevice@@@Z");
    for (int d = 0; d < 2; ++d)
        for (int c = 0; c < kVft; ++c) g_vft[d][c] = (u32)GetProcAddress(d ? ours : orig, kLoadVft[c]);
    if (!hook_heap(orig, ours) || !hook_strings(orig, ours) || !hook_malloc_family(orig, ours) || !g_world_ctor ||
        !g_group_ctor) {
        printf("%-42s imports not found: skipped\n", "CcRoom::LoadScene");
        return 1;
    }
    if (!room_test::g_wglob[0]) room_test::g_wglob[0] = room_test::find_world_global(orig, g_world_ctor);
    if (!room_test::g_wglob[0]) {
        printf("%-42s world list not found: skipped\n", "CcRoom::LoadScene");
        return 1;
    }
    // the big arena
    static const u32 kBig = 448u << 20;
    static unsigned char *big, *copy;
    static u32* dels;
    if (!big) big = (unsigned char*)VirtualAlloc(nullptr, kBig, 0x3000, 0x04);
    if (!copy) copy = (unsigned char*)VirtualAlloc(nullptr, kBig, 0x3000, 0x04);
    if (!dels) dels = (u32*)VirtualAlloc(nullptr, kMaxDels * 4, 0x3000, 0x04);
    if (!big || !copy || !dels) {
        printf("%-42s no memory for the arena: skipped\n", "CcRoom::LoadScene");
        return 1;
    }
    unsigned char* const small = g_arena;
    const u32 small_cap = g_arena_cap, small_used = g_arena_used;
    g_arena = big;
    g_arena_cap = kBig;
    g_arena_used = kBig;
    arena_reset();  // all of it to the pattern
    if (!g_nfiles) {
        walk("");
        for (int i = 1; i < g_nfiles; ++i)  // sorted, for a stable order
            for (int j = i; j > 0 && path_cmp(g_files[j - 1], g_files[j]) > 0; --j) {
                char t[160];
                memcpy(t, g_files[j], 160), memcpy(g_files[j], g_files[j - 1], 160), memcpy(g_files[j - 1], t, 160);
                const u32 z = g_sizes[j];
                g_sizes[j] = g_sizes[j - 1], g_sizes[j - 1] = z;
            }
    }
    printf("%-42s %d scene files\n", "CcRoom::LoadScene", g_nfiles);
    // flag sets: 0; optimise materials, dynamic BSPs, the world's name; skips
    static const int kFlags[] = {0, 8 | 0x8000 | 0x4000, 0x40, 0x20 | 0x80, 0x100 | 0x200 | 0x2000, 0x1000 | 0x800};
    int failures = 0, cases = 0, save_cases = 0, save_failures = 0;
    for (int f = 0; f < g_nfiles; ++f) {
        const bool small_file = g_sizes[f] < (1u << 20);
        const int nflags = small_file ? 6 : 2;
        for (int k = 0; k < nflags; ++k) {
            const int flags = kFlags[k];
            const bool cb = (f + k) % 2 == 1;
            const Run a = load_run(0, g_files[f], flags, cb);
            memcpy(copy, g_arena, a.used);
            memcpy(dels, g_dels, a.ndel * 4);
            const Run b = load_run(1, g_files[f], flags, cb);
            ++cases;
            int bad = 0;
            if (a.used != b.used || a.ndel != b.ndel || a.ret != b.ret || a.cb_calls != b.cb_calls ||
                a.cb_hash != b.cb_hash)
                bad = 1;
            const u32* wa = (const u32*)copy;
            const u32* wb = (const u32*)g_arena;
            const u32 nw = (a.used < b.used ? a.used : b.used) / 4;
            int shown = 0;
            u32 last_ctx = 0xffffffffu;
            for (u32 i = 0; i < nw; ++i)
                if (token(wa[i]) != token(wb[i])) {
                    if (!bad) printf("%s flags %x:\n", g_files[f], flags);
                    bad = 2;
                    if (shown++ < examples * 4) printf("    +0x%x: %08x vs %08x\n", i * 4, wa[i], wb[i]);
                    if (examples && (last_ctx == 0xffffffffu || i - last_ctx > 0x80) && shown < 40) {  // context
                        last_ctx = i;
                        for (u32 j = (i > 8 ? i - 8 : 0); j < i + 24 && j < nw; ++j)
                            printf("      %c +0x%x: %08x %08x\n", j == i ? '>' : ' ', j * 4, wa[j], wb[j]);
                    }
                }
            for (u32 i = 0; i < a.ndel && i < b.ndel; ++i)
                if (dels[i] != g_dels[i]) {
                    if (bad != 2 && bad != 3) printf("%s flags %x: delete %u at +0x%x vs +0x%x\n", g_files[f], flags, i, dels[i], g_dels[i]);
                    bad = 3;
                    break;
                }
            if (bad == 1)
                printf("%s flags %x: used %u/%u, deletes %u/%u, result %08x/%08x, callbacks %u/%u\n", g_files[f], flags,
                       a.used, b.used, a.ndel, b.ndel, a.ret, b.ret, a.cb_calls, b.cb_calls);
            if (bad) ++failures;
            // SaveScene: the scene just loaded (by ours), written by both DLLs, the
            // world and its first room, compared byte for byte
            if (k == 0 && g_save[0] != g_save[1]) {
                void* const world = g_arena;  // load_run's first allocation
                const u32 first_room = ((u32*)world)[0x58 / 4];
                for (int which = 0; which < 2; ++which) {
                    void* const self = which ? (void*)first_room : world;
                    if (!self) continue;
                    static const char* const out[2] = {"save_orig.tmp", "save_ours.tmp"};
                    u32 rets[2];
                    for (int d = 0; d < 2; ++d) {
                        const u32 args[2] = {(u32)out[d], 0};
                        rets[d] = call_thiscall(g_save[d], self, args, 2, nullptr);  // (the writer's buffer on the heap)
                    }
                    const int na = read_file(out[0], copy, kBig / 2), nb = read_file(out[1], copy + kBig / 2, kBig / 2);
                    ++save_cases;
                    if (na < 0 || na != nb || memcmp(copy, copy + kBig / 2, (u32)na) || rets[0] != rets[1]) {
                        int at = 0;
                        while (at < na && at < nb && copy[at] == copy[kBig / 2 + at]) ++at;
                        printf("%s SaveScene (%s): %d vs %d bytes, first difference at %d, result %u/%u\n", g_files[f],
                               which ? "room" : "world", na, nb, at, rets[0], rets[1]);
                        ++save_failures;
                    }
                }
            }
            arena_reset();
        }
        fflush(nullptr);
    }
    printf("%-42s %8d %12s  (%d files, flag sets per file 2-6)\n", "CcRoom::LoadScene", cases, failures ? "DIFF" : "exact",
           g_nfiles);
    printf("%-42s %8d %12s  (the world and its first room of each file, loaded by ours)\n", "CcRoom::SaveScene", save_cases,
           save_failures ? "DIFF" : "exact");
    failures += save_failures;
    g_arena = small;
    g_arena_cap = small_cap;
    g_arena_used = small_used;
    return failures;
}

}  // namespace load_test
using load_test::run_load;
