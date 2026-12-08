// Included by ccdiff.cpp after gtformat.inc. The GtImage core
// (docs/port/cc-replacement.md, "Step 4.6.2.1").
//
// Each case builds its images in the arena through the original's
// constructor and Create (the same for both runs): a random format (P4 is
// left out: no pixel size, and AP44, which ConvertTo cannot make), 8-32 pixels a side, random pixels (often from a
// small set of colours, so that the quantiser stays quick), a random
// palette, mip levels as separate blocks or one, a checksum or not.
// Compared: the arena (the GtImage vftables as tokens), the deletes, the
// result (GetPixel's colour through its hidden pointer). The quantiser's
// palette entries past the bins it finds stay from earlier calls in each
// DLL, so both run the same sequence of conversions.

#include "../gtimage.h"

namespace gtimage_test {

using clip_test::fresh;

#define GI_OPS(X)                                                                                         \
    X(I_CTOR, "GtImage::GtImage", "??0GtImage@@QAE@XZ")                                                   \
    X(I_COPY, "GtImage::GtImage(const&)", "??0GtImage@@QAE@ABV0@@Z")                                      \
    X(I_DTOR, "GtImage::~GtImage", "??1GtImage@@QAE@XZ")                                                  \
    X(I_ASSIGN, "GtImage::operator=", "??4GtImage@@QAEAAV0@ABV0@@Z")                                      \
    X(I_CREATE, "GtImage::Create", "?Create@GtImage@@QAE_NHHW4GT_FMT@@@Z")                                \
    X(I_MAP, "GtImage::Map", "?Map@GtImage@@QAE_NPAXHHW4GT_FMT@@@Z")                                      \
    X(I_FREE, "GtImage::Free", "?Free@GtImage@@QAEXXZ")                                                   \
    X(I_CHECKSUM, "GtImage::GetChecksum", "?GetChecksum@GtImage@@QAEIXZ")                                 \
    X(I_CRC, "GtImage::GetCRC", "?GetCRC@GtImage@@IAEIXZ")                                                \
    X(I_SETFMT, "GtImage::SetFormat", "?SetFormat@GtImage@@QAEXW4GT_FMT@@@Z")                             \
    X(I_ISALPHA, "GtImage::IsAlpha", "?IsAlpha@GtImage@@QAE_NXZ")                                         \
    X(I_ISPAL, "GtImage::IsPalette", "?IsPalette@GtImage@@QAE_NXZ")                                       \
    X(I_ISALPHAF, "GtImage::IsAlpha(GT_FMT)", "?IsAlpha@GtImage@@IAE_NW4GT_FMT@@@Z")                      \
    X(I_ISPALF, "GtImage::IsPalette(GT_FMT)", "?IsPalette@GtImage@@IAE_NW4GT_FMT@@@Z")                    \
    X(I_FORMAT, "GtImage::GetFormat", "?GetFormat@GtImage@@QAE?AW4GT_FMT@@XZ")                            \
    X(I_WIDTH, "GtImage::GetWidth", "?GetWidth@GtImage@@QAEHH@Z")                                         \
    X(I_HEIGHT, "GtImage::GetHeight", "?GetHeight@GtImage@@QAEHH@Z")                                      \
    X(I_PITCH, "GtImage::GetPitch", "?GetPitch@GtImage@@QAEHH@Z")                                         \
    X(I_LEVELS, "GtImage::GetMipmapLevels", "?GetMipmapLevels@GtImage@@QAEHXZ")                           \
    X(I_PTR, "GtImage::GetImagePtr", "?GetImagePtr@GtImage@@QAEPAXH@Z")                                   \
    X(I_PIXSIZE, "GtImage::GetPixelSize", "?GetPixelSize@GtImage@@QAEHXZ")                                \
    X(I_SIZE, "GtImage::GetImageSize", "?GetImageSize@GtImage@@QAEHH@Z")                                  \
    X(I_PALPTR, "GtImage::GetPalettePtr", "?GetPalettePtr@GtImage@@QAEPAVCcColorInt@@XZ")                 \
    X(I_PALENT, "GtImage::GetPaletteEntries", "?GetPaletteEntries@GtImage@@QAEHXZ")                       \
    X(I_PALSIZE, "GtImage::GetPaletteSize", "?GetPaletteSize@GtImage@@IAEHXZ")                            \
    X(I_MIPMAP, "GtImage::CreateMipmapLevels", "?CreateMipmapLevels@GtImage@@QAEHH@Z")                    \
    X(I_RESIZE, "GtImage::Resize", "?Resize@GtImage@@UAE_NHH_N@Z")                                        \
    X(I_OPTIMIZE, "GtImage::Optimize", "?Optimize@GtImage@@QAE_NXZ")                                      \
    X(I_MERGE, "GtImage::Merge", "?Merge@GtImage@@QAEXXZ")                                                \
    X(I_SPLIT, "GtImage::Split", "?Split@GtImage@@QAEXXZ")                                                \
    X(I_FLIP, "GtImage::Flip", "?Flip@GtImage@@QAEX_N0@Z")                                                \
    X(I_ROTATE, "GtImage::Rotate", "?Rotate@GtImage@@QAEX_N@Z")                                           \
    X(I_CONVERT, "GtImage::Convert", "?Convert@GtImage@@QAE_NW4GT_FMT@@_N@Z")                             \
    X(I_CONVERT3, "GtImage::Convert(colours)", "?Convert@GtImage@@QAE_NW4GT_FMT@@H_N@Z")                  \
    X(I_TOARGB, "GtImage::ConvertToARGB8888", "?ConvertToARGB8888@GtImage@@IAE_NXZ")                      \
    X(I_CONVTO, "GtImage::ConvertTo", "?ConvertTo@GtImage@@IAE_NW4GT_FMT@@H@Z")                           \
    X(I_DUP, "GtImage::Duplicate", "?Duplicate@GtImage@@QAEPAV1@XZ")                                      \
    X(I_DUPRECT, "GtImage::Duplicate(rect)", "?Duplicate@GtImage@@QAEPAV1@HHHH@Z")                        \
    X(I_COPYFROM, "GtImage::CopyFrom", "?CopyFrom@GtImage@@QAEXW4GT_FMT@@PAXHHH@Z")                       \
    X(I_GETPIX, "GtImage::GetPixel", "?GetPixel@GtImage@@IAE?AVCcColorInt@@W4GT_FMT@@PAXHHH@Z")           \
    X(I_SETPIX, "GtImage::SetPixel", "?SetPixel@GtImage@@IAEXW4GT_FMT@@PAXHHHVCcColorInt@@@Z")
enum GiOpId {
#define GI_ID(id, label, name) id,
    GI_OPS(GI_ID)
#undef GI_ID
        GI_COUNT
};
static const struct {
    const char* label;
    const char* name;
} kGiOps[GI_COUNT] = {
#define GI_DEF(id, label, name) {label, name},
    GI_OPS(GI_DEF)
#undef GI_DEF
};
static const void* g_fn[2][GI_COUNT];
static u32 g_vft[2];
static u32 g_cov[2];  // images with mip levels; palettized results
static int g_desc[6];
static u32 g_last[2][2];  // debug: arena words and deletes of the last run per DLL  // the last case: format, width, height, levels, merged, argument

static u32 orig(int op, void* self, const u32* a, int n) {
    srt_test::paint_stack();
    return call_thiscall(g_fn[0][op], self, a, n, nullptr);
}

// Every format but P4 (no pixel size) and AP44 (ConvertTo cannot make it:
// converted back, it has no palette and the next conversion crashes).
static const int kFmts[] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33};
static int fmt() {
    if (rnd() % 4 == 0) return rnd() & 1 ? 8 : 3;
    return kFmts[rnd() % (sizeof kFmts / sizeof kFmts[0])];
}
static int side() { return 8 << (rnd() % 3); }
static int bits(int f) {
    static const signed char kBits[34] = {0, 0, 8, 8, 16, 16, 16, 24, 32, 8, 16, 16, 16, 0, 0, 0, 0,
                                          0, 16, 16, 24, 32, 8, 16, 16, 16, 16, 32, 16, 16, 16, 32, 16, 16};
    return kBits[f];
}

// An image by the original's constructor and Create, its pixels and palette
// random, maybe with mip levels (separate or merged) and a checksum.
static u32 g_colours[8];
static u32* new_image(int f = -1, bool may_mip = true) {
    if (f < 0) f = fmt();
    u32* img = fresh(0x50);
    orig(I_CTOR, img, nullptr, 0);
    const int w = side(), h = rnd() % 3 ? w : side();
    const u32 a[3] = {(u32)w, (u32)h, (u32)f};
    orig(I_CREATE, img, a, 3);
    GtImage* g = (GtImage*)img;
    const bool few = rnd() % 3 != 0;
    for (u32& c : g_colours) c = rnd();
    int n = 1;
    if (may_mip && rnd() % 3 == 0) n = 1 + (int)(rnd() % 3);
    for (int k = 1; k < n; ++k) {
        const int bytes = ((w * h * bits(f)) >> 3) >> (2 * k);
        if (bytes <= 0) {
            n = k;
            break;
        }
        g->level[k] = (unsigned char*)fresh((u32)bytes);
    }
    g->levels = n;
    for (int k = 0; k < n; ++k) {
        const int bytes = ((w * h * bits(f)) >> 3) >> (2 * k);
        for (int i = 0; i < bytes; ++i) g->level[k][i] = (unsigned char)(few ? g_colours[(rnd() % 6)] >> (8 * (i & 3)) : rnd());
    }
    if (g->palette)
        for (int i = 0; i < g->palette_size; ++i) ((u32*)g->palette)[i] = few && i > 20 ? ((u32*)g->palette)[i % 20] : rnd();
    g->merged = 0;
    if (n > 1 && rnd() % 3 == 0) orig(I_MERGE, img, nullptr, 0);  // one block
    if (rnd() % 4 == 0) g->checksum = rnd() | 1;
    if (n > 1) ++g_cov[0];
    return img;
}

static u32 token(u32 x) {
    for (int d = 0; d < 2; ++d)
        if (x == g_vft[d]) return 0x7ff79000u;
    return x;
}
// Rotate writes past its buffer (the original's slip, kept): past the used
// arena, which arena_reset leaves alone, so the next run would find it.
static void clear_tail() {
    u32 n = g_arena_cap - g_arena_used;
    if (n > 0x40000) n = 0x40000;
    memset(g_arena + g_arena_used, 0xcd, n);
}

// The quantiser's palette entries past the bins it finds keep earlier calls'
// values. Other tests load scenes with both DLLs, but our textures are still
// CcOrig.dll's (its own quantiser), so only the original's state moves. A
// 16x16 image of 256 colours in separate bins sets all 256 entries in each
// DLL (no merges), the same.
static void same_quantiser_state(int v) {
    alignas(4) unsigned char img[0x50];
    call_thiscall(g_fn[v][I_CTOR], img, nullptr, 0, nullptr);
    const u32 a[3] = {16, 16, 8};
    call_thiscall(g_fn[v][I_CREATE], img, a, 3, nullptr);
    u32* px = (u32*)((GtImage*)img)->level[0];
    for (u32 i = 0; i < 256; ++i) px[i] = (i & 15) << 20 | (i >> 4) << 12 | 0x40;
    const u32 c[2] = {3, 1};
    call_thiscall(g_fn[v][I_CONVERT], img, c, 2, nullptr);
    call_thiscall(g_fn[v][I_DTOR], img, nullptr, 0, nullptr);
}

static int gi_run(int v, int op, u32* out, unsigned short cw) {
    arena_reset();
    g_arena_on = true;
    set_cw(0x027f);
    void* self = nullptr;
    u32 a[8] = {};
    int na = 0;
    bool ret_val = true;
    u32 ret_mask = 0xffffffffu;
    switch (op) {
    case I_CTOR: self = fresh(0x50); break;
    case I_COPY: self = fresh(0x50), a[0] = (u32)new_image(), na = 1; break;
    case I_ASSIGN: self = new_image(), a[0] = (u32)new_image(), na = 1; break;
    case I_DTOR: case I_FREE: case I_CHECKSUM: case I_CRC: case I_ISALPHA: case I_ISPAL: case I_FORMAT: case I_LEVELS:
    case I_PIXSIZE: case I_PALPTR: case I_PALENT: case I_PALSIZE: case I_MERGE: case I_SPLIT: case I_OPTIMIZE:
    case I_TOARGB: case I_DUP:
        self = new_image();
        if (op == I_SPLIT || op == I_MERGE) ((GtImage*)self)->merged = (unsigned char)(rnd() & 1);
        if (op == I_DTOR || op == I_FREE) ((GtImage*)self)->mapped = (unsigned char)(rnd() % 4 == 0);
        ret_mask = op == I_ISALPHA || op == I_ISPAL || op == I_OPTIMIZE || op == I_TOARGB ? 0xff : 0xffffffffu;
        if (op == I_DTOR || op == I_FREE || op == I_MERGE || op == I_SPLIT) ret_val = false;
        break;
    case I_CREATE: self = new_image(), a[0] = (u32)side(), a[1] = (u32)side(), a[2] = (u32)fmt(), na = 3, ret_mask = 0xff; break;
    case I_MAP: self = new_image(), a[0] = (u32)fresh(64), a[1] = (u32)side(), a[2] = (u32)side(), a[3] = (u32)fmt(), na = 4, ret_mask = 0xff; break;
    case I_SETFMT: self = new_image(), a[0] = (u32)fmt(), na = 1, ret_val = false; break;
    case I_ISALPHAF: case I_ISPALF: self = new_image(), a[0] = rnd() % 34, na = 1, ret_mask = 0xff; break;
    case I_WIDTH: case I_HEIGHT: case I_PITCH: case I_PTR: case I_SIZE:
        self = new_image(), a[0] = (u32)((int)(rnd() % 6) - (op == I_SIZE ? 3 : 1)), na = 1;
        if (op == I_SIZE && rnd() % 4 == 0) a[0] = (u32)-0x100;
        break;
    case I_MIPMAP: self = new_image(-1, false), a[0] = (u32)((int)(rnd() % 12) - 1), na = 1; break;
    case I_RESIZE: {
        u32* img = new_image();
        const int f = ((GtImage*)img)->format;
        (void)f;
        self = img, a[0] = (u32)side(), a[1] = (u32)side(), a[2] = rnd() & 1, na = 3, ret_mask = 0xff;
        GtImage* g = (GtImage*)img;
        g_desc[0] = g->format, g_desc[1] = g->width, g_desc[2] = g->height, g_desc[3] = g->levels, g_desc[4] = (int)a[0] * 1000 + (int)a[1], g_desc[5] = (int)a[2];
        if (rnd() % 8 == 0) a[0] = ((GtImage*)img)->width, a[1] = ((GtImage*)img)->height;
        break;
    }
    case I_FLIP: self = new_image(), a[0] = rnd() & 1, a[1] = rnd() & 1, na = 2, ret_val = false; break;
    case I_ROTATE: {
        GtImage* g = (GtImage*)new_image();
        self = g, a[0] = rnd() & 1, na = 1, ret_val = false;
        g_desc[0] = g->format, g_desc[1] = g->width, g_desc[2] = g->height, g_desc[3] = g->levels, g_desc[4] = g->merged, g_desc[5] = (int)a[0];
        break;
    }
    case I_CONVERT: case I_CONVERT3: case I_CONVTO: {
        u32* img = new_image();
        GtImage* g = (GtImage*)img;
        if (op == I_CONVTO && rnd() % 4) {  // ConvertTo wants ARGB8888, split
            g->format = (GT_FMT)8;
        }
        int to = fmt();
        if (rnd() % 6 == 0) to = g->format;
        if (to == 3 || to == 4) ++g_cov[1];
        self = img, a[0] = (u32)to;
        if (op == I_CONVERT3) a[1] = (u32)(rnd() % 3 ? 0 : rnd() % 300), a[2] = rnd() & 1, na = 3;
        else if (op == I_CONVTO) a[1] = (u32)(rnd() % 3 ? 0 : 1 + rnd() % 255), na = 2;
        else a[1] = rnd() % 3 != 0, na = 2;
        ret_mask = 0xff;
        break;
    }
    case I_DUPRECT: {
        u32* img = new_image();
        GtImage* g = (GtImage*)img;
        const int x0 = (int)(rnd() % (u32)g->width), y0 = (int)(rnd() % (u32)g->height);
        const int x1 = x0 + 1 + (int)(rnd() % (u32)(g->width - x0)), y1 = y0 + 1 + (int)(rnd() % (u32)(g->height - y0));
        self = img, a[0] = (u32)x0, a[1] = (u32)y0, a[2] = (u32)x1, a[3] = (u32)y1, na = 4;
        break;
    }
    case I_COPYFROM: {
        u32* img = new_image(-1, false);
        const int f = fmt(), w = side(), h = side();
        const int pitch = (w * bits(f)) >> 3;
        unsigned char* px = (unsigned char*)fresh((u32)(pitch * h + 4));
        for (int i = 0; i < pitch * h; ++i) px[i] = (unsigned char)rnd();
        if (bits(f) == 0) break;
        self = img, a[0] = (u32)f, a[1] = (u32)px, a[2] = (u32)w, a[3] = (u32)h, a[4] = (u32)pitch, na = 5, ret_val = false;
        break;
    }
    case I_GETPIX: case I_SETPIX: {
        u32* img = new_image(-1, false);
        GtImage* g = (GtImage*)img;
        const int f = (int)g->format, pitch = (g->width * bits(f)) >> 3;
        const int x = (int)(rnd() % (u32)g->width), y = (int)(rnd() % (u32)g->height);
        self = img;
        if (op == I_GETPIX) {
            u32* r = fresh(4);
            a[0] = (u32)r, a[1] = (u32)f, a[2] = (u32)g->level[0], a[3] = (u32)x, a[4] = (u32)y, a[5] = (u32)pitch, na = 6;
        } else {
            a[0] = (u32)f, a[1] = (u32)g->level[0], a[2] = (u32)x, a[3] = (u32)y, a[4] = (u32)pitch, a[5] = rnd(), na = 6, ret_val = false;
        }
        break;
    }
    default: break;
    }
    u32 ret = 0;
    if (self) {
        set_cw(cw);
        srt_test::paint_stack();
        ret = call_thiscall(g_fn[v][op], self, a, na, nullptr);
    }
    const bool leak = fpu_tags() != 0xffff;
    if (leak) fpu_reset(cw);
    g_arena_on = false;
    int k = 0;
    const u32* w = (const u32*)g_arena;
    for (u32 i = 0; i < g_arena_used / 4; ++i) out[k++] = token(w[i]);
    out[k++] = (u32)g_ndel;
    g_last[v][0] = g_arena_used / 4, g_last[v][1] = (u32)g_ndel;
    for (int i = 0; i < g_ndel; ++i) out[k++] = g_dels[i];
    out[k++] = ret_val ? token(ret & ret_mask) : 0;
    out[k++] = leak;
    clear_tail();
    return k;
}

static int run_gtimage(void* orig_dll, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < GI_COUNT; ++op) {
        g_fn[0][op] = GetProcAddress(orig_dll, kGiOps[op].name);
        g_fn[1][op] = GetProcAddress(ours, kGiOps[op].name);
        if (!g_fn[0][op] || !g_fn[1][op]) {
            printf("%-42s missing export\n", kGiOps[op].label);
            return 1;
        }
        if (g_fn[0][op] != g_fn[1][op] && (!filter || filter_hit(kGiOps[op].label, filter))) any = true;
    }
    if (!any) return 0;
    for (int d = 0; d < 2; ++d) g_vft[d] = (u32)GetProcAddress(d ? ours : orig_dll, "??_7GtImage@@6B@");
    if (!hook_heap(orig_dll, ours)) {
        printf("%-42s imports not found: skipped\n", "GtImage");
        return 1;
    }
    set_cw(cw);
    for (int d = 0; d < 2; ++d) same_quantiser_state(d);
    int failures = 0;
    for (int op = 0; op < GI_COUNT; ++op) {
        if (filter && !filter_hit(kGiOps[op].label, filter)) continue;
        if (g_fn[0][op] == g_fn[1][op]) continue;
        printf("%-42s ", kGiOps[op].label);
        fflush(nullptr);
        Stat sd = {};
        int shown = 0;
        for (u32& c : g_cov) c = 0;
        const bool big = op == I_RESIZE || op == I_CONVERT || op == I_CONVERT3 || op == I_CONVTO || op == I_TOARGB ||
                         op == I_MIPMAP || op == I_OPTIMIZE || op == I_FLIP || op == I_ROTATE || op == I_GETPIX ||
                         op == I_SETPIX || op == I_CRC || op == I_DUPRECT;
        const int n = big ? iterations / 4 : iterations / 20;
        for (int it = 0; it < n; ++it) {
            static u32 wa[1 << 18], wb[1 << 18];
            const u64 seed = 0x91a6u ^ cw ^ ((u64)op << 36) ^ ((u64)it << 12);
            g_rng = seed;
            int na = 0;
            if (!guard_orig([&] { na = gi_run(0, op, wa, cw); })) continue;
            u32 keep[2];
            memcpy(keep, g_cov, sizeof keep);
            g_rng = seed;
            int nb = 0;
            guard_ours([&] { nb = gi_run(1, op, wb, cw); });
            memcpy(g_cov, keep, sizeof keep);
            arena_reset();
            const Diff dd = con_diff(wa, na, wb, nb);
            add(sd, dd);
            if (!dd.exact && shown < examples) {
                ++shown;
                printf("\n  mismatch %d (%d vs %d words; arena %u/%u, deletes %u/%u; %d %dx%d levels %d merged %d arg %d):\n", it, na, nb,
                       g_last[0][0], g_last[1][0], g_last[0][1], g_last[1][1], g_desc[0], g_desc[1], g_desc[2], g_desc[3], g_desc[4], g_desc[5]);
                for (int i = 0, mm = 0; i < na && i < nb && mm < 8; ++i)
                    if (wa[i] != wb[i]) printf("    word %d (from the end %d): %08x vs %08x\n", i, na - i, wa[i], wb[i]), ++mm;
            }
        }
        const bool ok = sd.exact == sd.n;
        if (!ok) ++failures;
        printf("%8u %12s %22s %22s  (%u with mip levels, %u to palettes)\n", sd.n, ok ? "exact" : "DIFF", "(arena)", "",
               g_cov[0], g_cov[1]);
        fflush(nullptr);
    }
    return failures;
}

}  // namespace gtimage_test
using gtimage_test::run_gtimage;
