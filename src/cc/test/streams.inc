// Included by ccdiff.cpp after strings.inc. CcChunkReadStream,
// CcChunkWriteStream and their header records (docs/port/cc-replacement.md, "Step
// 4b"). Each case is a random chunk file (nested chunks of chars, shorts, ints,
// floats and blocks; big-endian when the reader's swap flag is set, blocks big
// enough to cross the 64 KB read steps). Both DLLs read it following the same
// plan (sometimes closing a chunk early, skipping a block, asking positions and
// lengths), and both write the same plan to their own file. Compared: every
// returned value (ReadFloat's whole ST(0)), the stream objects, the arena (read
// buffer and header records) with the deletes, and the written files.

#include "../ccstream.h"

extern "C" {
__declspec(dllimport) size_t __cdecl fwrite(const void*, size_t, size_t, FILE*);
__declspec(dllimport) size_t __cdecl fread(void*, size_t, size_t, FILE*);
__declspec(dllimport) FILE* __cdecl fopen(const char*, const char*);
__declspec(dllimport) int __cdecl fclose(FILE*);
__declspec(dllimport) int __cdecl remove(const char*);
}

enum { EV_BEGIN, EV_END, EV_CHAR, EV_SHORT, EV_INT, EV_FLOAT, EV_BLOCK };
struct StreamEv {
    unsigned char k;
    u32 v;    // id or value
    u32 n;    // block length
    u32 off;  // block data offset in g_sblock
};
static StreamEv g_sev[4096];
static int g_nsev;
static unsigned char g_sblock[1 << 19];
static u32 g_sblock_used;
static unsigned char g_sfile[1 << 19];
static u32 g_sfile_len;

static void gen_chunk(int depth) {
    if (g_nsev > 3900) return;
    g_sev[g_nsev++] = {EV_BEGIN, rnd() & 0xffff, 0, 0};
    const int items = (int)(rnd() % (depth == 0 ? 4 : 10));
    for (int i = 0; i < items && g_nsev < 3990; ++i) {
        StreamEv e = {(unsigned char)(EV_CHAR + rnd() % 5), rnd(), 0, 0};
        if (e.k == EV_FLOAT && rnd() % 6 == 0) e.v = special() == 0 ? 0x7f800001u : bits_of(special());
        if (e.k == EV_BLOCK) {
            e.n = (rnd() % 12 == 0) ? 10000 + rnd() % 70000 : rnd() % 64;
            if (g_sblock_used + e.n > 240000) e.n = rnd() % 16;
            e.off = g_sblock_used;
            for (u32 j = 0; j < e.n; ++j) g_sblock[g_sblock_used++] = (unsigned char)rnd();
        }
        g_sev[g_nsev++] = e;
    }
    if (depth < 4 && rnd() % 2) {
        const int kids = 1 + (int)(rnd() % 4);
        for (int i = 0; i < kids; ++i) gen_chunk(depth + 1);
    }
    g_sev[g_nsev++] = {EV_END, 0, 0, 0};
}

static void put(u32 v, int n, bool big) {
    for (int i = 0; i < n; ++i) g_sfile[g_sfile_len++] = (unsigned char)(v >> (8 * (big ? n - 1 - i : i)));
}
// The plan's bytes from event i (a BEGIN); returns the index after its END.
static int serialize(int i, bool big) {
    const u32 start = g_sfile_len;
    put(g_sev[i].v, 2, big);
    put(0, 4, big);
    for (++i; g_sev[i].k != EV_END;) {
        const StreamEv& e = g_sev[i];
        switch (e.k) {
        case EV_BEGIN: i = serialize(i, big); continue;
        case EV_CHAR: put(e.v, 1, big); break;
        case EV_SHORT: put(e.v, 2, big); break;
        case EV_INT:
        case EV_FLOAT: put(e.v, 4, big); break;
        case EV_BLOCK: memcpy(g_sfile + g_sfile_len, g_sblock + e.off, e.n), g_sfile_len += e.n; break;
        }
        ++i;
    }
    const u32 len = g_sfile_len - start, keep = g_sfile_len;
    g_sfile_len = start + 2;
    put(len, 4, big);
    g_sfile_len = keep;
    return i + 1;
}

struct StreamApi {
    const void *rctor, *rctor2, *rdtor, *rassign, *open, *len, *close, *left, *skip, *seek, *offset, *rchar, *rshort,
        *rint, *rfloat, *rblock, *hassign, *wctor, *wdtor, *wassign, *wopen, *wclose, *wchar, *wshort, *wint,
        *wfloat, *wblock, *whassign;
    bool load(void* m) {
        const void** f[] = {&rctor, &rctor2, &rdtor, &rassign, &open, &len, &close, &left, &skip, &seek,
                            &offset, &rchar, &rshort, &rint, &rfloat, &rblock, &hassign, &wctor, &wdtor, &wassign,
                            &wopen, &wclose, &wchar, &wshort, &wint, &wfloat, &wblock, &whassign};
        static const char* const n[] = {
            "??0CcChunkReadStream@@QAE@PAD@Z", "??0CcChunkReadStream@@QAE@PADH@Z", "??1CcChunkReadStream@@QAE@XZ",
            "??4CcChunkReadStream@@QAEAAV0@ABV0@@Z", "?OpenChunk@CcChunkReadStream@@QAEGXZ",
            "?ChunkLen@CcChunkReadStream@@QAEHXZ", "?CloseChunk@CcChunkReadStream@@QAEXXZ",
            "?ChunksLeft@CcChunkReadStream@@QAEHXZ", "?Skip@CcChunkReadStream@@QAEXH@Z",
            "?SeekPos@CcChunkReadStream@@QAEXH@Z", "?GetOffset@CcChunkReadStream@@QAEHXZ",
            "?ReadChar@CcChunkReadStream@@QAEEXZ", "?ReadShort@CcChunkReadStream@@QAEGXZ",
            "?ReadInt@CcChunkReadStream@@QAEIXZ", "?ReadFloat@CcChunkReadStream@@QAEMXZ",
            "?ReadBlock@CcChunkReadStream@@QAEXPADH@Z", "??4CcReadHeaderData@@QAEAAV0@ABV0@@Z",
            "??0CcChunkWriteStream@@QAE@PAD@Z", "??1CcChunkWriteStream@@QAE@XZ", "??4CcChunkWriteStream@@QAEAAV0@ABV0@@Z",
            "?OpenHeader@CcChunkWriteStream@@QAEXG@Z", "?CloseHeader@CcChunkWriteStream@@QAEXXZ",
            "?WriteChar@CcChunkWriteStream@@QAEXE@Z", "?WriteShort@CcChunkWriteStream@@QAEXG@Z",
            "?WriteInt@CcChunkWriteStream@@QAEXI@Z", "?WriteFloat@CcChunkWriteStream@@QAEXM@Z",
            "?WriteBlock@CcChunkWriteStream@@QAEXPADH@Z", "??4CcWriteHeaderData@@QAEAAV0@ABV0@@Z"};
        for (int i = 0; i < 28; ++i)
            if (!(*f[i] = GetProcAddress(m, n[i]))) return false;
        return true;
    }
};
static const int kStreamFns = 28;

static u32 g_sout[1 << 16];
static int g_nsout;
static u32 g_scalls[kStreamFns];
static void rec(u32 v) {
    if (g_nsout < (1 << 16) - 4) g_sout[g_nsout++] = v;
}
static u32 fnv(const unsigned char* p, u32 n) {
    u32 h = 2166136261u;
    for (u32 i = 0; i < n; ++i) h = (h ^ p[i]) * 16777619u;
    return h;
}
static u32 sc(const void* fn, void* self, int which, const u32* args = nullptr, int n = 0) {
    ++g_scalls[which];
    return call_thiscall(fn, self, args, n, nullptr);
}

// Reads the chunk at event i the way the plan says; r: the reader's own choices.
static u64 g_srng;
static u32 srnd() {
    g_srng ^= g_srng << 13, g_srng ^= g_srng >> 7, g_srng ^= g_srng << 17;
    return (u32)(g_srng >> 16);
}
static int read_chunk(const StreamApi& a, void* s, int i) {
    rec(sc(a.open, s, 4) & 0xffff);
    rec(sc(a.len, s, 5));
    const bool early = srnd() % 8 == 0;
    const int stop = (int)(srnd() % 6);
    int count = 0;
    for (++i; g_sev[i].k != EV_END; ++count) {
        if (early && count >= stop) {  // the rest left unread: skip the events
            if (g_sev[i].k == EV_BEGIN) {
                int d = 0;
                do d += g_sev[i].k == EV_BEGIN ? 1 : g_sev[i].k == EV_END ? -1 : 0, ++i;
                while (d);
            } else {
                ++i;
            }
            continue;
        }
        if (srnd() % 10 == 0) rec(sc(a.offset, s, 10));
        if (srnd() % 20 == 0) {  // SeekPos to where it is, Skip(0)
            const u32 p = sc(a.offset, s, 10);
            sc(a.seek, s, 9, &p, 1);
            const u32 z = 0;
            sc(a.skip, s, 8, &z, 1);
        }
        const StreamEv& e = g_sev[i];
        switch (e.k) {
        case EV_BEGIN:
            rec(sc(a.left, s, 7));
            i = read_chunk(a, s, i);
            continue;
        case EV_CHAR: rec(sc(a.rchar, s, 11) & 0xff); break;
        case EV_SHORT: rec(sc(a.rshort, s, 12) & 0xffff); break;
        case EV_INT: rec(sc(a.rint, s, 13)); break;
        case EV_FLOAT: {
            u32 st[3] = {0, 0, 0};
            ++g_scalls[14];
            call_thiscall(a.rfloat, s, nullptr, 0, st);
            rec(st[0]), rec(st[1]), rec(st[2] & 0xffff);
            break;
        }
        case EV_BLOCK:
            if (srnd() % 4 == 0) {
                sc(a.skip, s, 8, &e.n, 1);
            } else {
                static unsigned char dst[100000];
                const u32 x[2] = {(u32)dst, e.n};
                sc(a.rblock, s, 15, x, 2);
                rec(fnv(dst, e.n));
            }
            break;
        }
        ++i;
    }
    rec(sc(a.left, s, 7));
    sc(a.close, s, 6);
    return i + 1;
}
static void write_chunk(const StreamApi& a, void* s, int i) {
    const u32 id = g_sev[i].v;
    sc(a.wopen, s, 20, &id, 1);
    for (++i; g_sev[i].k != EV_END;) {
        const StreamEv& e = g_sev[i];
        switch (e.k) {
        case EV_BEGIN: {
            write_chunk(a, s, i);
            int d = 0;
            do d += g_sev[i].k == EV_BEGIN ? 1 : g_sev[i].k == EV_END ? -1 : 0, ++i;
            while (d);
            continue;
        }
        case EV_CHAR: sc(a.wchar, s, 22, &e.v, 1); break;
        case EV_SHORT: sc(a.wshort, s, 23, &e.v, 1); break;
        case EV_INT: sc(a.wint, s, 24, &e.v, 1); break;
        case EV_FLOAT: sc(a.wfloat, s, 25, &e.v, 1); break;
        case EV_BLOCK: {
            const u32 x[2] = {(u32)(g_sblock + e.off), e.n};
            sc(a.wblock, s, 26, x, 2);
            break;
        }
        }
        ++i;
    }
    sc(a.wclose, s, 21);
}

struct StreamCase {
    int kind;  // 0: file, 1: missing file, 2: empty file
    int ctor;  // 0: (path), 1: (path, int)
    u32 garbage[7];
    u64 seed;
};

static int stream_run(const StreamApi& a, int d, const StreamCase& c, u32* out) {
    static const char* const kRead[3] = {"ccdiff_r.bin", "ccdiff_missing\\x.bin", "ccdiff_e.bin"};
    static char wpath[2][32] = {"ccdiff_w0.bin", "ccdiff_w1.bin"};
    arena_reset();
    g_arena_on = true;
    g_nsout = 0;
    g_srng = c.seed;
    // reading
    u32* r = (u32*)arena_alloc(0x1c);
    memcpy(r, c.garbage, 0x1c);
    const u32 path = (u32)kRead[c.kind];
    if (c.ctor) {
        const u32 x[2] = {path, 0};
        sc(a.rctor2, r, 1, x, 2);
    } else {
        sc(a.rctor, r, 0, &path, 1);
    }
    if (c.kind == 0) {
        read_chunk(a, r, 0);
    } else {  // no file: the header functions only
        rec(sc(a.open, r, 4) & 0xffff), rec(sc(a.len, r, 5)), rec(sc(a.left, r, 7));
        sc(a.close, r, 6);
        const u32 n = 5;
        sc(a.skip, r, 8, &n, 1);
        rec(sc(a.offset, r, 10));
    }
    u32 snap[7];
    memcpy(snap, r, 0x1c);
    snap[4] = snap[4] != 0;  // FILE*
    sc(a.rdtor, r, 2);
    // writing (missing folder for kind 1: nothing written, nothing freed)
    u32* w = (u32*)arena_alloc(0x18);
    memcpy(w, c.garbage, 0x18);
    const u32 wp = c.kind == 1 ? (u32)kRead[1] : (u32)wpath[d];
    sc(a.wctor, w, 17, &wp, 1);
    write_chunk(a, w, 0);
    const u32* W = w;
    u32 wsnap[6] = {W[0], W[1] != 0, W[2], W[3], W[4], W[5] != 0};
    const u32 wsum = W[1] ? fnv((const unsigned char*)W[1], W[3]) : 0;
    sc(a.wdtor, w, 18);
    w[1] = w[1] != 0;  // the realloc buffer (msvcrt heap, not the arena)
    g_arena_on = false;
    int k = 0;
    const u32* aw = (const u32*)g_arena;
    for (u32 i = 0; i < g_arena_used / 4; ++i) out[k++] = aw[i];
    out[k++] = (u32)g_ndel;
    for (int i = 0; i < g_ndel; ++i) out[k++] = g_dels[i];
    for (u32 v : snap) out[k++] = v;
    for (u32 v : wsnap) out[k++] = v;
    out[k++] = wsum;
    for (int i = 0; i < g_nsout; ++i) out[k++] = g_sout[i];
    // the written file
    if (c.kind != 1) {
        FILE* f = fopen(wpath[d], "rb");
        static unsigned char back[1 << 19];
        const u32 n = f ? (u32)fread(back, 1, sizeof back, f) : 0xffffffffu;
        if (f) fclose(f);
        out[k++] = n;
        out[k++] = n == 0xffffffffu ? 0 : fnv(back, n);
        remove(wpath[d]);
    }
    return k;
}

static int run_streams(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    if (filter && !filter_hit("CcChunkReadStream CcChunkWriteStream", filter)) return 0;
    static StreamApi a[2];
    if (!a[0].load(orig) || !a[1].load(ours)) {
        printf("%-42s missing exports\n", "CcChunk*Stream");
        return 1;
    }
    if (a[0].open == a[1].open) return 0;
    if (!hook_heap(orig, ours) || !hook_strings(orig, ours)) return 1;
    printf("%-42s ", "CcChunk*Stream (read and write scripts)");
    fflush(nullptr);
    g_rng = 0x5713u ^ cw;
    Stat sd = {};
    int shown = 0;
    for (u32& n : g_scalls) n = 0;
    const int n = iterations / 50;
    u32 bytes = 0;
    for (int it = 0; it < n; ++it) {
        static StreamCase c;
        c.kind = (rnd() % 16 == 0) ? 1 : (rnd() % 16 == 0) ? 2 : 0;
        c.ctor = rnd() & 1;
        for (u32& g : c.garbage) g = rnd();
        const u32 sw = rnd() % 3;
        c.garbage[5] = sw == 0 ? 0 : sw == 1 ? 1 : rnd() | 0x100;
        const bool big = c.ctor && c.garbage[5];
        c.seed = ((u64)rnd() << 32) | rnd() | 1;
        g_nsev = 0, g_sblock_used = 0, g_sfile_len = 0;
        gen_chunk(0);
        serialize(0, big);
        bytes += g_sfile_len;
        {
            FILE* f = fopen("ccdiff_r.bin", "wb");
            if (f) fwrite(g_sfile, 1, g_sfile_len, f), fclose(f);
            f = fopen("ccdiff_e.bin", "wb");
            if (f) fclose(f);
        }
        static u32 wa[1 << 19], wb[1 << 19];
        set_cw(cw);
        const int na = stream_run(a[0], 0, c, wa);
        if (fpu_tags() != 0xffff) ++sd.leaks, fpu_reset(cw);
        const int nb = stream_run(a[1], 1, c, wb);
        if (fpu_tags() != 0xffff) ++sd.leaks, fpu_reset(cw);
        arena_reset();
        const Diff dd = con_diff(wa, na, wb, nb);
        add(sd, dd);
        if (!dd.exact && shown < examples) {
            ++shown;
            printf("  mismatch %d (%d vs %d words, kind %d ctor %d swap %08x, file %u bytes):\n", it, na, nb, c.kind,
                   c.ctor, c.garbage[5], g_sfile_len);
            for (int i = 0, m = 0; i < na && i < nb && m < 6; ++i)
                if (wa[i] != wb[i]) printf("    word %d: %08x vs %08x\n", i, wa[i], wb[i]), ++m;
        }
    }
    remove("ccdiff_r.bin");
    remove("ccdiff_e.bin");
    // operator= of the four classes: random words
    for (int cls = 0; cls < 4; ++cls) {
        const void* f[2] = {cls == 0 ? a[0].rassign : cls == 1 ? a[0].wassign : cls == 2 ? a[0].hassign : a[0].whassign,
                            cls == 0 ? a[1].rassign : cls == 1 ? a[1].wassign : cls == 2 ? a[1].hassign : a[1].whassign};
        const int words = cls == 0 ? 7 : cls == 1 ? 6 : cls == 2 ? 3 : 2;
        for (int it = 0; it < 200; ++it) {
            u32 src[7], dst[2][8];
            for (u32& v : src) v = rnd();
            for (int d = 0; d < 2; ++d) {
                for (int i = 0; i < 8; ++i) dst[d][i] = 0xa5a5a500u + (u32)i;
                const u32 x = (u32)src;
                dst[d][7] = call_thiscall(f[d], dst[d], &x, 1, nullptr) == (u32)dst[d];
            }
            add(sd, con_diff(dst[0], 8, dst[1], 8));
            (void)words;
        }
    }
    const bool ok = sd.exact == sd.n && !sd.leaks;
    printf("%8u %12s %22s %22s  (%u KB of files)\n", sd.n, ok ? "exact" : sd.leaks ? "LEAK" : "DIFF", "(no floats)", "",
           bytes / 1024);
    printf("  calls:");
    static const char* const names[kStreamFns] = {
        "ctor", "ctor(int)", "~", "", "OpenChunk", "ChunkLen", "CloseChunk", "ChunksLeft", "Skip", "SeekPos",
        "GetOffset", "ReadChar", "ReadShort", "ReadInt", "ReadFloat", "ReadBlock", "", "wctor", "w~", "",
        "OpenHeader", "CloseHeader", "WriteChar", "WriteShort", "WriteInt", "WriteFloat", "WriteBlock", ""};
    for (int i = 0; i < kStreamFns; ++i)
        if (names[i][0]) printf(" %s %u", names[i], g_scalls[i] / 2);
    printf("\n");
    fflush(nullptr);
    return ok ? 0 : 1;
}
