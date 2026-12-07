// Included by ccdiff.cpp after mesh.inc. CcString and CcName
// (docs/port/cc-replacement.md, "Step 4.1"), in the mesh test's arena: msvcrt's
// operator new / delete and also _strdup / free are redirected there for
// both DLLs, so the strings each variant allocates, copies, leaks and frees
// are compared byte for byte, frees and deletes in order.

#include "../ccstring.h"

static void* __cdecl hook_strdup(const char* s) {
    if (!g_arena_on) return g_heap_strdup(s);
    unsigned n = 0;
    while (s[n]) ++n;
    char* p = (char*)arena_alloc(n + 1);
    memcpy(p, s, n + 1);
    return p;
}
static void __cdecl hook_free(void* p) {
    const u32 off = (u32)((unsigned char*)p - g_arena);
    if (off < g_arena_cap) {
        if (g_ndel < kMaxDels) g_dels[g_ndel++] = off | 0x80000000u;  // free, not delete
        return;
    }
    if (p) g_heap_free(p);
}

static bool hook_strings(void* orig, void* ours) {
    static bool done;
    if (done) return true;
    void* const mods[2] = {orig, ours};
    void** slot[2][2];
    for (int d = 0; d < 2; ++d) {
        slot[d][0] = find_import(mods[d], "msvcrt.dll", "_strdup");
        slot[d][1] = find_import(mods[d], "msvcrt.dll", "free");
        if (!slot[d][0] || !slot[d][1]) return false;
    }
    g_heap_strdup = (char*(__cdecl*)(const char*))*slot[0][0];
    g_heap_free = (void(__cdecl*)(void*))*slot[0][1];
    for (int d = 0; d < 2; ++d) {
        void* const hooks[2] = {(void*)&hook_strdup, (void*)&hook_free};
        for (int k = 0; k < 2; ++k) {
            u32 old;
            VirtualProtect(slot[d][k], 4, 0x04, &old);
            *slot[d][k] = hooks[k];
            VirtualProtect(slot[d][k], 4, old, &old);
        }
    }
    done = true;
    return true;
}

enum StrOp {
    T_CTOR, T_CTOR_STR, T_COPY, T_DTOR, T_CLEAR, T_ASSIGN_STR, T_ASSIGN, T_ADD_STR, T_ADD, T_EQ_STR, T_EQ, T_EQ_HASH,
    T_GETSTRING, T_TOCHARS, T_FORMAT, T_HASH, T_TOINT, T_NOTIFY,
    N_CTOR, N_DTOR, N_FREE, N_CLEAR, N_SETNAME, N_SETPREFIX, N_ASSIGN, N_CMP, N_EQ, N_CMPNAME, N_CMPPREFIX,
    N_GETNAME, N_GETPREFIX, N_ISVOID, T_COUNT
};
static const char* const kStrLabels[T_COUNT] = {
    "CcString::CcString", "CcString::CcString(const char*)", "CcString::CcString(const&)", "CcString::~CcString",
    "CcString::Clear", "CcString::operator=(const char*)", "CcString::operator=(const&)",
    "CcString::operator+(const char*)", "CcString::operator+(const&)", "CcString::operator==(const char*)",
    "CcString::operator==(const&)", "CcString::operator==(int)", "CcString::GetString",
    "CcString::operator const char*", "CcString::Format", "CcString::GetHashValue", "CcString::operator int",
    "CcString::NotifyChange", "CcName::CcName", "CcName::~CcName", "CcName::Free", "CcName::Clear",
    "CcName::SetName", "CcName::SetPrefix", "CcName::operator=", "CcName::Cmp", "CcName::operator==",
    "CcName::CmpName", "CcName::CmpPrefix", "CcName::GetName", "CcName::GetPrefix", "CcName::IsVoid"};
static const char* const kStrNames[T_COUNT] = {
    "??0CcString@@QAE@XZ", "??0CcString@@QAE@PBD@Z", "??0CcString@@QAE@ABV0@@Z", "??1CcString@@QAE@XZ",
    "?Clear@CcString@@QAEXXZ", "??4CcString@@QAEAAV0@PBD@Z", "??4CcString@@QAEAAV0@ABV0@@Z",
    "??HCcString@@QAE?AV0@PBD@Z", "??HCcString@@QAE?AV0@ABV0@@Z", "??8CcString@@QBE_NPBD@Z",
    "??8CcString@@QBE_NABV0@@Z", "??8CcString@@QAE_NH@Z", "?GetString@CcString@@QBEPBDXZ", "??BCcString@@QBEPBDXZ",
    "?Format@CcString@@QAAXPBDZZ", "?GetHashValue@CcString@@QAE?BHXZ", "??BCcString@@QAEHXZ",
    "?NotifyChange@CcString@@QAEXXZ", "??0CcName@@QAE@XZ", "??1CcName@@QAE@XZ", "?Free@CcName@@QAEXXZ",
    "?Clear@CcName@@QAEXXZ", "?SetName@CcName@@QAEXPAD@Z", "?SetPrefix@CcName@@QAEXPAD@Z", "??4CcName@@QAEXAAV0@@Z",
    "?Cmp@CcName@@QAE_NAAV1@@Z", "??8CcName@@QAE_NAAV0@@Z", "?CmpName@CcName@@QAE_NPAD@Z",
    "?CmpPrefix@CcName@@QAE_NPAD@Z", "?GetName@CcName@@QAEPADXZ", "?GetPrefix@CcName@@QAEPADXZ",
    "?IsVoid@CcName@@QAE_NXZ"};

static const char* const kStrPool[] = {"",      "a",   "A",   "Abc", "aBC", "abd", "hello world", "Hello World",
                                       "caf\xe9", "CAF\xc9", "x0123456789abcdefghij", "X0123456789ABCDEFGHIJ",
                                       "0123456789abcdef", "%", "Towns\\Country\\country-express.ccf"};
static const int kStrPoolN = sizeof kStrPool / sizeof kStrPool[0];
static const char* const kFormats[] = {"%s", "%d|%s|%x", "[%5d] %s %08x", "%s%s"};

struct StrCase {
    int sa, sb, ss;     // pool indices (-1: null)
    u32 ga[4], gb[4];   // garbage words
    int hashed;         // A's hash cache state: 0 none, 1 valid, 2 stale (wrong value)
    int extra;          // A's stored length beyond strlen
    int alias;          // CmpName / Cmp with the object's own pointer
    int fmt, iv, xv;    // Format
    int h;              // operator==(int)
};

static void gen_str_case(StrCase& c) {
    auto pick = [](int null_in) { return (int)(rnd() % (u32)null_in) == 0 ? -1 : (int)(rnd() % (u32)kStrPoolN); };
    c.sa = pick(6), c.sb = pick(6), c.ss = pick(8);
    for (u32& w : c.ga) w = rnd();
    for (u32& w : c.gb) w = rnd();
    c.hashed = (int)(rnd() % 3);
    c.extra = (rnd() % 8) ? 0 : (int)(rnd() % 5);
    c.alias = (rnd() % 4) == 0;
    c.fmt = (int)(rnd() % 4), c.iv = (int)rnd(), c.xv = (int)rnd();
    c.h = (int)rnd();
}

// A string in the arena (the test's own allocation).
static char* arena_str(int i) {
    if (i < 0) return nullptr;
    return (char*)hook_strdup(kStrPool[i]);
}
// The hash as the original computes it (for a "valid" cached value).
static int ref_hash(const char* s, int len) {
    static const int primes[16] = {3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59};
    int lo = len - 16, h = 0;
    if (lo < 1) lo = 0;
    for (int i = len, k = 0; i > lo; --i) h += (signed char)s[i] * primes[k++];
    return h;
}

static int str_run(const void* fn, int op, const StrCase& c, u32* out) {
    arena_reset();
    g_arena_on = true;
    u32 ret = 0;
    u32* a = (u32*)arena_alloc(16);
    u32* b = (u32*)arena_alloc(16);
    u32* r = (u32*)arena_alloc(16);  // operator+'s result
    memcpy(a, c.ga, 16), memcpy(b, c.gb, 16), memcpy(r, c.gb, 16);
    char* s = arena_str(c.ss);
    if (op < N_CTOR) {
        CcString& A = *(CcString*)a;
        CcString& B = *(CcString*)b;
        auto fill = [](CcString& t, int i) {
            t.str = arena_str(i);
            t.length = 0;
            if (t.str)
                while (t.str[t.length]) ++t.length;
        };
        if (op != T_CTOR && op != T_CTOR_STR && op != T_COPY) {
            fill(A, c.sa);
            if (A.str) A.length += c.extra;
            A.hashed = c.hashed != 0;
            if (c.hashed == 1 && A.str) A.hash = ref_hash(A.str, A.length);
        }
        fill(B, c.sb);
        if (op == T_EQ && c.alias) B.str = A.str;
        if (op == T_EQ_STR && c.alias) s = A.str;
        if ((op == T_ADD_STR && s && !A.str)) s = nullptr;  // strcpy from null would crash
        switch (op) {
        case T_CTOR_STR:
        case T_ASSIGN_STR:
        case T_EQ_STR: {
            const u32 x = (u32)s;
            ret = call_thiscall(fn, a, &x, 1, nullptr);
            break;
        }
        case T_COPY:
        case T_ASSIGN:
        case T_EQ: {
            const u32 x = (u32)b;
            ret = call_thiscall(fn, a, &x, 1, nullptr);
            break;
        }
        case T_ADD_STR: {
            const u32 x[2] = {(u32)r, (u32)s};
            ret = call_thiscall(fn, a, x, 2, nullptr);
            break;
        }
        case T_ADD: {
            const u32 x[2] = {(u32)r, (u32)b};
            ret = call_thiscall(fn, a, x, 2, nullptr);
            break;
        }
        case T_EQ_HASH: {
            const u32 x = (c.alias && A.str) ? (u32)ref_hash(A.str, A.length) : (u32)c.h;
            ret = call_thiscall(fn, a, &x, 1, nullptr);
            break;
        }
        case T_FORMAT: {
            const char* sv = s ? s : "(null)";
            auto f = (void(__cdecl*)(void*, const char*, ...))fn;
            switch (c.fmt) {
            case 0: f(a, kFormats[0], sv); break;
            case 1: f(a, kFormats[1], c.iv, sv, c.xv); break;
            case 2: f(a, kFormats[2], c.iv % 100000, sv, c.xv); break;
            default: f(a, kFormats[3], sv, A.str ? "!" : "?"); break;
            }
            break;
        }
        default:
            ret = call_thiscall(fn, a, nullptr, 0, nullptr);
            break;
        }
        if (op == T_EQ_STR || op == T_EQ || op == T_EQ_HASH) ret &= 0xff;
        if (op == T_DTOR || op == T_CLEAR || op == T_FORMAT || op == T_NOTIFY) ret = 0;
    } else {
        CcName& A = *(CcName*)a;
        CcName& B = *(CcName*)b;
        if (op != N_CTOR) A.name = arena_str(c.sa), A.prefix = arena_str(c.sb);
        B.name = arena_str(c.sb), B.prefix = arena_str(c.ss);
        if (c.alias && (op == N_CMPNAME)) s = A.name;
        if (c.alias && (op == N_CMPPREFIX)) s = A.prefix;
        if (c.alias && (op == N_CMP || op == N_EQ)) {  // same name pointer, prefix equal or a case variant
            B.name = A.name;
            const int i = c.sb < 0 ? -1 : (c.xv & 1) ? c.sb : (c.sb ^ 1) % kStrPoolN;
            B.prefix = arena_str(i);
        }
        switch (op) {
        case N_SETNAME:
        case N_SETPREFIX:
        case N_CMPNAME:
        case N_CMPPREFIX: {
            const u32 x = (u32)s;
            ret = call_thiscall(fn, a, &x, 1, nullptr);
            break;
        }
        case N_ASSIGN:
        case N_CMP:
        case N_EQ: {
            const u32 x = (u32)((c.alias && op == N_ASSIGN) ? a : b);
            if (c.alias && op == N_ASSIGN) break;  // self-assignment frees then copies freed memory: skipped
            ret = call_thiscall(fn, a, &x, 1, nullptr);
            break;
        }
        default:
            ret = call_thiscall(fn, a, nullptr, 0, nullptr);
            break;
        }
        if (op == N_CMP || op == N_EQ || op == N_CMPNAME || op == N_CMPPREFIX || op == N_ISVOID) ret &= 0xff;
        if (op == N_CTOR) ret = ret == (u32)a;
        if (op == N_DTOR || op == N_FREE || op == N_CLEAR || op == N_SETNAME || op == N_SETPREFIX || op == N_ASSIGN) ret = 0;
    }
    if (op == T_CTOR || op == T_CTOR_STR || op == T_COPY || op == T_ASSIGN_STR || op == T_ASSIGN || op == T_ADD_STR ||
        op == T_ADD)
        ret = ret == (u32)(op == T_ADD_STR || op == T_ADD ? r : a);
    g_arena_on = false;
    int k = 0;
    const u32* w = (const u32*)g_arena;
    for (u32 i = 0; i < g_arena_used / 4; ++i) out[k++] = w[i];
    out[k++] = (u32)g_ndel;
    for (int i = 0; i < g_ndel; ++i) out[k++] = g_dels[i];
    out[k++] = ret;
    return k;
}

static int run_strings(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    const void* fns[2][T_COUNT];
    bool any = false;
    for (int op = 0; op < T_COUNT; ++op) {
        fns[0][op] = GetProcAddress(orig, kStrNames[op]);
        fns[1][op] = GetProcAddress(ours, kStrNames[op]);
        if (!fns[0][op] || !fns[1][op]) {
            printf("%-42s missing export\n", kStrLabels[op]);
            return 1;
        }
        if (fns[0][op] != fns[1][op] && (!filter || filter_hit(kStrLabels[op], filter))) any = true;
    }
    if (!any) return 0;
    if (!hook_heap(orig, ours) || !hook_strings(orig, ours)) {
        printf("%-42s msvcrt imports not found: skipped\n", "CcString");
        return 1;
    }
    int failures = 0;
    for (int op = 0; op < T_COUNT; ++op) {
        if (filter && !filter_hit(kStrLabels[op], filter)) continue;
        if (fns[0][op] == fns[1][op]) continue;
        printf("%-42s ", kStrLabels[op]);
        fflush(nullptr);
        g_rng = 0x57a1u ^ cw ^ ((u64)op << 36);
        Stat sd = {};
        int shown = 0;
        u32 trues = 0;
        const int n = iterations / 10;
        for (int it = 0; it < n; ++it) {
            static StrCase c;
            gen_str_case(c);
            static u32 wa[4096], wb[4096];
            set_cw(cw);
            const int na = str_run(fns[0][op], op, c, wa);
            const int nb = str_run(fns[1][op], op, c, wb);
            arena_reset();
            if (wa[na - 1]) ++trues;
            const Diff dd = con_diff(wa, na, wb, nb);
            add(sd, dd);
            if (!dd.exact && shown < examples) {
                ++shown;
                printf("  mismatch %d (%d vs %d words): a %d b %d s %d hashed %d extra %d alias %d\n", it, na, nb, c.sa,
                       c.sb, c.ss, c.hashed, c.extra, c.alias);
                for (int i = 0, m = 0; i < na && i < nb && m < 6; ++i)
                    if (wa[i] != wb[i]) printf("    word %d: %08x vs %08x\n", i, wa[i], wb[i]), ++m;
            }
        }
        const bool ok = sd.exact == sd.n;
        if (!ok) ++failures;
        printf("%8u %12s %22s %22s  (%u non-zero results)\n", sd.n, ok ? "exact" : "DIFF", "(no floats)", "", trues);
        fflush(nullptr);
    }
    return failures;
}
