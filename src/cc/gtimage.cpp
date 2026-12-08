// Cc.dll's GtImage core (gtimage.h), following the original's code
// (addresses below; docs/port/cc-replacement.md, "Step 4.6.2.1"; docs/engine/engine-cc.md,
// "Images").
#include "gtimage.h"

#include "ccmath_impl.h"
#include "probe.h"
#include "release.h"
#include "x87mem.h"

extern "C" {
void* __cdecl calloc(unsigned n, unsigned size);
void* __cdecl malloc(unsigned size);
void __cdecl free(void* p);
void __cdecl qsort(void* base, unsigned n, unsigned size, int(__cdecl* cmp)(const void*, const void*));
extern void* const cc_imp_ftol_img __asm__("__imp___ftol");
}

namespace {
using X = pux::cc::Real;
using pux::cc::pue1;
namespace nf = pux::cc::nf;
using u8 = unsigned char;
using pux::cc::gt::FormatInfo;
using pux::cc::gt::kFormats;
using Fp = pux::cc::Fpu<X>;

inline const FormatInfo& info(GT_FMT f) { return kFormats[f]; }
inline int bits_of(GT_FMT f) { return info(f).bits; }
inline void copy(void* d, const void* s, unsigned n) {
    for (unsigned i = 0; i < n; ++i) static_cast<u8*>(d)[i] = static_cast<const u8*>(s)[i];
}
inline u8* alloc(unsigned n) { return static_cast<u8*>(::operator new(n)); }
// The original's inlined delete: the vftable, Free, operator delete.
inline void destroy(GtImage* d) {
    d->GtImage::~GtImage();
    ::operator delete(d);
}
inline void release(void* p) { ::operator delete(p); }
inline int ftol(X v) {  // msvcrt's _ftol: truncation, ST(0) popped
#ifdef CC_PORTABLE
    return pux::cc::x87::ftol_portable(v);
#else
    int r;
    __asm__ volatile("call *%1" : "=a"(r) : "m"(cc_imp_ftol_img), "t"(v) : "edx", "ecx", "st", "memory");
    return r;
#endif
}
int palette_entries_of(GT_FMT f) {
    switch (f) {
    case GT_FMT_P4: case GT_FMT_AP44: return 0x10;
    case GT_FMT_P8: case GT_FMT_AP88: return 0x100;
    default: return 0;
    }
}

// The CRC-32 table (0x10167cd0), built on first use.
unsigned g_crc[256];
bool g_crc_ready;

// ---- the palette quantiser (0x100398d0-0x1003a090) -----------------------------------
//
// Pairwise nearest neighbour over a 15-bit histogram: 24-byte bins {sum r,
// g, b, count, cheapest merge, its partner}, merged until n are left; the
// palette is the bins' rounded means. Statics as the original's: palette
// entries past the bins found keep earlier calls' values.
struct Bin {
    unsigned r, g, b, n, cost;
    int with;
};
Bin* g_bins;     // 0x101674c4
int g_nbins;     // 0x10167cc4
int g_sq_raw[511];
const int* g_sq = g_sq_raw + 255;  // 0x101674c0: squares of -255..255
u8 g_pal_r[256], g_pal_g[256], g_pal_b[256];  // 0x101671c0, 0x101672c0, 0x101673c0

// 0x10039f10: the cost of merging bins i and j: each one's distance to the
// merged mean, sqrt'd and weighted by its count, truncated.
int merge_cost(int i, int j) {
    const Bin& a = g_bins[i];
    const Bin& b = g_bins[j];
    const unsigned n = a.n + b.n, h = n >> 1;
    const unsigned mr = (h + b.r + a.r) / n, mg = (h + b.g + a.g) / n, mb = (b.b + h + a.b) / n;
    const unsigned ha = a.n >> 1;
    const int ea = g_sq[int(mb - (ha + a.b) / a.n)] + g_sq[int(mg - (a.g + ha) / a.n)] + g_sq[int(mr - (ha + a.r) / a.n)];
    const int ka = ftol(Fp::sqrt(X((unsigned long long)(unsigned)ea)) * X((unsigned long long)a.n));
    const unsigned hb = b.n >> 1;
    const int eb = g_sq[int((b.b + hb) / b.n - mb)] + g_sq[int((b.g + hb) / b.n - mg)] + g_sq[int((b.r + hb) / b.n - mr)];
    const int kb = ftol(Fp::sqrt(X((unsigned long long)(unsigned)eb)) * X((unsigned long long)b.n));
    return kb + ka;
}
// The cheapest partner of bin i among those after it.
inline void best_after(int i, unsigned& cost, int& with) {
    cost = 0xffffffffu;
    for (int j = i + 1; j < g_nbins; ++j) {
        const unsigned c = unsigned(merge_cost(i, j));
        if (c < cost) cost = c, with = j;
    }
}
// 0x10039ac0
void merge_bins(int target) {
    int i = 0;
    int with = 0;
    for (; i < g_nbins - 1; ++i) {
        unsigned cost = 0xffffffffu;
        for (int j = i + 1; j < g_nbins; ++j) {
            const unsigned c = unsigned(merge_cost(i, j));
            if (c < cost) cost = c, with = j;
        }
        g_bins[i].cost = cost;
        g_bins[i].with = with;
    }
    g_bins[i].cost = 0xffffffffu;
    g_bins[i].with = g_nbins;
    // The recomputes' partner: its own variable in the original (a stack slot
    // never initialised), left as it was when a bin has none after it (the
    // last bin: its cost stays 0xffffffff, so it is never read back).
    int rw = 0;
    int lo = 0;
    while (target < g_nbins) {
        unsigned best = 0xffffffffu;
        for (int k = 0; k < g_nbins; ++k)
            if (g_bins[k].cost < best) best = g_bins[k].cost, lo = k;
        const int hi = g_bins[lo].with;
        g_bins[hi].r += g_bins[lo].r;
        g_bins[hi].g += g_bins[lo].g;
        g_bins[hi].b += g_bins[lo].b;
        g_bins[hi].n += g_bins[lo].n;
        --g_nbins;
        g_bins[lo] = g_bins[g_nbins];
        g_bins[g_nbins - 1].cost = 0xffffffffu;
        g_bins[g_nbins - 1].with = g_nbins;
        for (int k = 0; k < lo; ++k)
            if (g_bins[k].with == g_nbins) g_bins[k].with = lo;
        for (int k = lo + 1; k < g_nbins; ++k)
            if (g_bins[k].with == g_nbins) {
                unsigned c;
                best_after(k, c, rw);
                g_bins[k].cost = c;
                g_bins[k].with = rw;
            }
        {
            unsigned c;
            best_after(lo, c, rw);
            g_bins[lo].cost = c;
            g_bins[lo].with = rw;
        }
        for (int k = 0; k < lo; ++k)
            if (g_bins[k].with == lo) {
                unsigned c;
                best_after(k, c, rw);
                g_bins[k].cost = c;
                g_bins[k].with = rw;
            }
        for (int k = 0; k < lo; ++k) {
            const unsigned c = unsigned(merge_cost(k, lo));
            if (c < g_bins[k].cost) g_bins[k].cost = c, g_bins[k].with = lo;
        }
        if (hi != g_nbins) {
            {
                unsigned c;
                best_after(hi, c, rw);
                g_bins[hi].cost = c;
                g_bins[hi].with = rw;
            }
            for (int k = 0; k < hi; ++k)
                if (g_bins[k].with == hi) {
                    unsigned c;
                    best_after(k, c, rw);
                    g_bins[k].cost = c;
                    g_bins[k].with = rw;
                }
            for (int k = 0; k < hi; ++k) {
                const unsigned c = unsigned(merge_cost(k, hi));
                if (c < g_bins[k].cost) g_bins[k].cost = c, g_bins[k].with = hi;
            }
        }
    }
}
// 0x1003a090 without dithering (the only way ConvertTo calls it): each
// pixel's nearest palette entry.
int map_pixels(const u8* rgb, u8* out, unsigned w, unsigned h) {
    void* const cache = malloc(0x10000);
    if (!cache) return 0;
    for (int k = 0; k < 0x4000; ++k) static_cast<unsigned*>(cache)[k] = 0xffffffffu;
    unsigned pick = 0;
    for (int i = 0; i < int(w * h); ++i) {
        unsigned best = 200000;
        for (unsigned c = 0; c < unsigned(g_nbins); ++c) {
            const unsigned d = unsigned(g_sq[int(g_pal_r[c]) - rgb[0]] + g_sq[int(g_pal_b[c]) - rgb[2]] + g_sq[int(g_pal_g[c]) - rgb[1]]);
            if (d < best) best = d, pick = c;
        }
        rgb += 3;
        out[i] = u8(pick);
    }
    free(cache);
    return 1;
}
// 0x100398d0
int quantise(const u8* rgb, u8* out, unsigned w, unsigned h, int colours, u8* pal) {
    g_bins = static_cast<Bin*>(calloc(0x18, 0x8000));
    if (!g_bins) return 0;
    for (int v = -255; v < 256; ++v) g_sq_raw[v + 255] = v * v;
    for (int n = int(w * h); n > 0; --n, rgb += 3) {
        Bin& b = g_bins[(rgb[2] >> 3) + ((rgb[1] & 0xf8) + (rgb[0] & 0xf8) * 0x20) * 4];
        b.r += rgb[0], b.g += rgb[1], b.b += rgb[2], ++b.n;
    }
    rgb -= int(w * h) * 3;
    g_nbins = 0;
    for (int k = 0; k < 0x8000; ++k)
        if (g_bins[k].n) g_bins[g_nbins++] = g_bins[k];
    merge_bins(colours);
    for (int i = 0; i < g_nbins; ++i) {
        const unsigned n = g_bins[i].n, half = n >> 1;
        g_pal_r[i] = u8((g_bins[i].r + half) / n);
        g_pal_g[i] = u8((g_bins[i].g + half) / n);
        g_pal_b[i] = u8((g_bins[i].b + half) / n);
    }
    free(g_bins);
    if (!map_pixels(rgb, out, w, h)) return 0;
    for (int i = 0; i < 256; ++i) pal[i] = g_pal_r[i], pal[0x100 + i] = g_pal_g[i], pal[0x200 + i] = g_pal_b[i];
    return 1;
}

// 0x10042890: by brightness, sum x (1/3) x 256, truncated difference.
int __cdecl by_brightness(const void* pa, const void* pb) {
    const u8* a = static_cast<const u8*>(pa);
    const u8* b = static_cast<const u8*>(pb);
    const float third = __builtin_bit_cast(float, 0x3eaaaaabu), k256 = 256.0f;
    const X va = X(int((unsigned(a[2]) + a[1]) + a[0])) * third * k256;
    const X vb = X(int((unsigned(b[2]) + b[1]) + b[0])) * third * k256;
    return ftol(va - vb);
}

// 0x10041cd0: the average of src's pixels over the box (x0, y0)-(x1, y1),
// widened by half a pixel, each weighted by its overlap (1 inside); the
// sum divided by the pixel count, not by the weights.
void sample_box(const u8* src, int sw, u8* dst, float x0, float y0, float x1, float y1) {
    const float inv255 = __builtin_bit_cast(float, 0x3b808081u);
    X acc[4] = {0, 0, 0, 0};  // r, g, b, a
    const int xa = ftol(X(x0) - 0.5f);
    const int xb = ftol(X(x1) + 0.5f);
    const int yb = ftol(X(y1) + 0.5f);
    const int ya = ftol(X(y0) - 0.5f);
    int count = 0;
    for (int y = ya; y < yb; ++y) {
        const u8* p = src + 4 * (y * sw + xa);
        X wy = X(y);
        if (nf::lt(wy, X(y0))) wy = X(y0) - wy;  // PUE1 0x100425c0: NaN flips
        else if (wy > X(y1)) wy = wy - X(y1);
        else wy = 1.0f;
        if (xa < xb) count += xb - xa;
        for (int x = xa; x < xb; ++x, p += 4) {
            X wx = X(x);
            if (nf::lt(wx, X(x0))) wx = X(x0) - wx;
            else if (wx > X(x1)) wx = wx - X(x1);
            else wx = 1.0f;
            acc[0] += X(int(p[2])) * inv255 * wx * wy;
            acc[1] += X(int(p[1])) * inv255 * wx * wy;
            acc[2] += X(int(p[0])) * inv255 * wx * wy;
            acc[3] += X(int(p[3])) * inv255 * wx * wy;
        }
    }
    volatile float cf = float(count);
    const X c = cf;
    dst[2] = u8(ftol(acc[0] * 255.0f / c));
    dst[1] = u8(ftol(acc[1] * 255.0f / c));
    dst[0] = u8(ftol(acc[2] * 255.0f / c));
    dst[3] = u8(ftol(acc[3] * 255.0f / c));
}
}  // namespace

// ---- construction and memory --------------------------------------------------------

GtImage::GtImage() {  // 0x10040670
    format = GT_FMT_NONE;
    palette_size = 0, palette = nullptr, width = 0, height = 0, levels = 0, checksum = 0;
    mapped = 0, merged = 1;
    in = nullptr, out = nullptr;
    for (auto& p : level) p = nullptr;
}
static void copy_image(GtImage* d, const GtImage& b) {
    copy(&d->format, &b.format, 0x18);
    d->merged = b.merged, d->mapped = b.mapped;
    copy(&d->checksum, &b.checksum, 4 + 9 * 4 + 8);
}
GtImage::GtImage(const GtImage& b) { copy_image(this, b); }  // 0x10005420
GtImage& GtImage::operator=(const GtImage& b) {            // 0x10006d90
    copy_image(this, b);
    return *this;
}
GtImage::~GtImage() { Free(); }  // 0x100406b0

// 0x100406c0
bool GtImage::Create(int w, int h, GT_FMT f) {
    Free();
    width = w, format = f, height = h;
    palette_size = palette_entries_of(f);
    levels = 1;
    level[0] = alloc(unsigned(GetImageSize(0)));
    if (palette_size) palette = reinterpret_cast<CcColorInt*>(alloc(unsigned(palette_size) << 2));
    return true;
}
bool GtImage::Map(void* pixels, int w, int h, GT_FMT f) {  // 0x10040750
    Free();
    format = f, width = w, height = h;
    mapped = 1, merged = 1;
    palette_size = 0, levels = 1;
    level[0] = static_cast<u8*>(pixels);
    return true;
}
// 0x100418d0 (mapped stays set).
void GtImage::Free() {
    if (!mapped) {
        release(palette);
        release(level[0]);
        level[0] = nullptr;
        for (auto& p : level) {
            if (!merged) release(p);
            p = nullptr;
        }
    } else {
        palette = nullptr;
        level[0] = nullptr;
    }
    format = GT_FMT_NONE, palette_size = 0, palette = nullptr, width = 0, height = 0, levels = 0, checksum = 0;
    merged = 0;
}

// ---- simple accessors ---------------------------------------------------------------

unsigned GtImage::GetChecksum() {  // 0x10041940
    if (!checksum) checksum = GetCRC();
    return checksum;
}
void GtImage::SetFormat(GT_FMT f) {  // 0x10041960
    if (info(f).bytes == info(format).bytes) format = f;
}
bool GtImage::IsAlpha() { return info(format).alpha; }          // 0x10041990
bool GtImage::IsPalette() { return info(format).palette > 0; }  // 0x100419a0
bool GtImage::IsAlpha(GT_FMT f) { return info(f).alpha; }       // 0x100437f0
bool GtImage::IsPalette(GT_FMT f) { return info(f).palette > 0; }  // 0x10043810
GT_FMT GtImage::GetFormat() { return format; }                  // 0x100359f0
int GtImage::GetWidth(int k) { return k >= 0 && k < levels ? width >> k : 0; }    // 0x100419c0
int GtImage::GetHeight(int k) { return k >= 0 && k < levels ? height >> k : 0; }  // 0x100419e0
int GtImage::GetPitch(int k) { return ((k >= 0 && k < levels ? width >> k : 0) * bits_of(format)) >> 3; }  // 0x10041a00
int GtImage::GetMipmapLevels() { return levels; }               // 0x10041a30
void* GtImage::GetImagePtr(int k) { return k >= 0 && k < levels ? level[k] : nullptr; }  // 0x10041a40
int GtImage::GetPixelSize() { return bits_of(format); }         // 0x10041a60
CcColorInt* GtImage::GetPalettePtr() { return palette; }        // 0x10041ae0
int GtImage::GetPaletteEntries() { return palette_size; }       // 0x10001520
int GtImage::GetPaletteSize() { return palette_entries_of(format); }  // 0x100437c0
// 0x10041a70
int GtImage::GetImageSize(int k) {
    const int full = (height * width * bits_of(format)) >> 3;
    if (k < 0) {
        int n = -k;
        if (-levels != k && levels <= -k) n = levels;
        int sum = 0;
        for (int i = 0; i < n; ++i) sum += full >> ((2 * i) & 31);
        return sum;
    }
    if (k < levels) return full >> ((char(k) * 2) & 31);
    return 0;
}

// ---- pixels -------------------------------------------------------------------------

// 0x10040550: the CRC-32 of each level's bytes when ARGB8888; else that of a
// converted copy (its kept checksum if it had one).
unsigned GtImage::GetCRC() {
    if (format == GT_FMT_ARGB8888) {
        if (!g_crc_ready) {
            for (unsigned i = 0; i < 256; ++i) {
                unsigned c = i;
                for (int k = 0; k < 8; ++k) c = c & 1 ? c >> 1 ^ 0xedb88320u : c >> 1;
                g_crc[i] = c;
            }
            g_crc_ready = true;
        }
        unsigned crc = 0xffffffffu;
        for (int k = 0; k < levels; ++k) {
            const u8* p = k >= 0 && k < levels ? level[k] : nullptr;
            for (int n = GetImageSize(k); n; --n) crc = crc >> 8 ^ g_crc[(crc & 0xff) ^ *p++];
        }
        return ~crc;
    }
    GtImage* const d = Duplicate();
    if (d->Convert(GT_FMT_ARGB8888, true)) {
        if (!d->checksum) d->checksum = d->GetCRC();
        const unsigned c = d->checksum;
        destroy(d);
        return c;
    }
    if (d) destroy(d);
    return 0;
}
void GtImage::CopyFrom(GT_FMT f, void* pixels, int w, int h, int pitch) {  // 0x100448c0
    GtConvert(pixels, f, w, h, pitch, level[0], format, width, height, (bits_of(format) * width) >> 3);
}
// 0x10044910: b, g, r, a; 24-bit pixels big-endian and not widened.
CcColorInt GtImage::GetPixel(GT_FMT f, void* pixels, int x, int y, int pitch) {
    const FormatInfo& fi = info(f);
    const u8* p = static_cast<const u8*>(pixels);
    CcColorInt c;
    c.value = 0;
    auto chan = [&](unsigned v, int k, bool wide) -> u8 {
        const unsigned m = v & fi.mask[k];
        const unsigned s = unsigned(fi.shift[k]) & 31;
        if (!wide) return u8(int(m) >> s);
        return u8(unsigned(int(m) >> s) << ((8 - fi.nbits[k]) & 31));
    };
    switch (fi.bytes) {
    case 1: case 2: {
        const unsigned v = fi.bytes == 1 ? p[y * pitch + x]
                                         : *reinterpret_cast<const unsigned short*>(p + (((y * pitch) >> 1) + x) * 2);
        c.value = unsigned(chan(v, 2, true)) | unsigned(chan(v, 1, true)) << 8 | unsigned(chan(v, 0, true)) << 16 |
                  unsigned(chan(v, 3, true)) << 24;
        break;
    }
    case 4: {
        const unsigned v = *reinterpret_cast<const unsigned*>(p + (((y * pitch) >> 2) + x) * 4);
        auto ch4 = [&](int k) -> u8 {
            return u8(((v & fi.mask[k]) >> (unsigned(fi.shift[k]) & 31)) << ((8 - fi.nbits[k]) & 31));
        };
        c.value = unsigned(ch4(2)) | unsigned(ch4(1)) << 8 | unsigned(ch4(0)) << 16 | unsigned(ch4(3)) << 24;
        break;
    }
    case 3: {
        const u8* q = p + y * pitch + x * 3;
        const unsigned v = unsigned(q[0]) << 16 | unsigned(q[1]) << 8 | q[2];
        c.value = unsigned(chan(v, 2, false)) | unsigned(chan(v, 1, false)) << 8 | unsigned(chan(v, 0, false)) << 16 |
                  unsigned(chan(v, 3, false)) << 24;
        break;
    }
    default: break;
    }
    return c;
}
// 0x10044b50
void GtImage::SetPixel(GT_FMT f, void* pixels, int x, int y, int pitch, CcColorInt c) {
    const FormatInfo& fi = info(f);
    u8* p = static_cast<u8*>(pixels);
    const unsigned b = c.value & 0xff, g = c.value >> 8 & 0xff, r = c.value >> 16 & 0xff, a = c.value >> 24;
    auto term = [&](unsigned v, int k) { return (v >> ((8 - fi.nbits[k]) & 31)) << (unsigned(fi.shift[k]) & 31); };
    const unsigned v = term(b, 2) + term(a, 3) + term(g, 1) + term(r, 0);
    switch (fi.bytes) {
    case 1: p[y * pitch + x] = u8(v); break;
    case 2: *reinterpret_cast<unsigned short*>(p + (((y * pitch) >> 1) + x) * 2) = (unsigned short)v; break;
    case 4: *reinterpret_cast<unsigned*>(p + (((y * pitch) >> 2) + x) * 4) = v; break;
    case 3: {
        u8* q = p + x * 3 + y * pitch;
        q[0] = u8(v >> 16), q[1] = u8(v >> 8), q[2] = u8(v);
        break;
    }
    default: break;
    }
}

// ---- levels -------------------------------------------------------------------------

void GtImage::Merge() {  // 0x100428f0
    if (mapped || merged) return;
    u8* const block = alloc(unsigned(GetImageSize(-0x100)));
    int at = 0;
    for (int k = 0; k < levels; ++k) {
        copy(block + at, level[k], unsigned(GetImageSize(k)));
        release(level[k]);
        level[k] = block + at;
        at += GetImageSize(k);
    }
    merged = 1;
}
void GtImage::Split() {  // 0x100429b0
    if (mapped || !merged) return;
    u8* const block = level[0];
    int at = 0;
    for (int k = 0; k < levels; ++k) {
        level[k] = alloc(unsigned(GetImageSize(k)));
        copy(level[k], block + at, unsigned(GetImageSize(k)));
        at += GetImageSize(k);
    }
    release(block);
    merged = 0;
}
// 0x10041af0
int GtImage::CreateMipmapLevels(int n) {
    if (mapped) return 1;
    if (n >= 10) n = 9;
    else if (n < 1) return 0;
    int k = n;
    for (;;) {
        --k;
        const int w = width >> (k & 31), h = height >> (k & 31);
        if (w > 4 && w << (k & 31) == width && h > 4 && h << (k & 31) == height) break;
        if (n < 2) return 0;
        --n;
    }
    if (n == levels) return n;
    const unsigned crc = checksum;
    const unsigned char was_merged = merged;
    levels = 1;
    if (!was_merged) {
        for (int i = 1; i < 9; ++i) {
            release(level[i]);
            level[i] = nullptr;
        }
    } else {
        u8* const p = alloc(unsigned(GetImageSize(0)));
        copy(p, level[0], unsigned(GetImageSize(0)));
        release(level[0]);
        level[0] = p;
        for (int i = 1; i < 9; ++i) level[i] = nullptr;
        merged = 0;
    }
    const GT_FMT old = format;
    Convert(GT_FMT_ARGB8888, true);
    for (int i = 1; i < n; ++i) {
        GtImage* const d = Duplicate();
        d->Resize(width >> (i & 31), height >> (i & 31), true);
        level[i] = d->level[0];
        d->level[0] = nullptr;
        destroy(d);
    }
    levels = n;
    Convert(old, true);
    if (was_merged) Merge();
    if (crc) checksum = GetCRC();
    return levels;
}

// ---- conversions ----------------------------------------------------------------------

// 0x10043100
bool GtImage::Convert(GT_FMT f, bool force) {
    if (mapped) return false;
    if (info(format).alpha != info(f).alpha && !force) return false;
    if (f == format) return true;
    const unsigned char was_merged = merged;
    Split();
    if (info(format).palette < 1 && info(f).palette < 1) {
        for (int k = 0; k < levels; ++k) {
            const int w = k >= 0 && k < levels ? width >> (k & 31) : 0;
            const int h = k >= 0 && k < levels ? height >> (k & 31) : 0;
            u8* const p = alloc(unsigned((bits_of(f) * h * w) >> 3));
            GtConvert(level[k], format, w, h, (bits_of(format) * w) >> 3, p, f, w, h, (bits_of(f) * w) >> 3);
            release(level[k]);
            level[k] = p;
        }
        format = f;
    } else {
        if (!ConvertToARGB8888()) return false;
        if (!ConvertTo(f, 0)) return false;
    }
    if (was_merged) Merge();
    return true;
}
// 0x10043330 (the colour count only checked; ConvertTo gets 0).
bool GtImage::Convert(GT_FMT f, int colours, bool force) {
    if (mapped) return false;
    const GT_FMT cur = format;
    if (info(cur).alpha != info(f).alpha && !force) return false;
    if ((cur == GT_FMT_P8 || cur == GT_FMT_AP88) && colours > 0x100) return false;
    if ((cur == GT_FMT_P4 || cur == GT_FMT_AP44) && colours > 0x10) return false;
    if (f == cur) {
        const bool p8 = cur == GT_FMT_P8 || cur == GT_FMT_AP88, p4 = cur == GT_FMT_P4 || cur == GT_FMT_AP44;
        if ((!p8 || (palette_size != colours && (colours != 0 || palette_size != 0x100))) &&
            (!p4 || (palette_size != colours && (colours != 0 || palette_size != 0x10))))
            return false;
        return true;
    }
    const unsigned char was_merged = merged;
    Split();
    if (!ConvertToARGB8888()) return false;
    if (!ConvertTo(f, 0)) return false;
    if (was_merged) Merge();
    return true;
}
// 0x10043830
bool GtImage::ConvertToARGB8888() {
    if (mapped) return false;
    const GT_FMT f = format;
    if (f == GT_FMT_ARGB8888) return true;
    if (merged) return false;
    const unsigned* pal = ptr_as<const unsigned>(palette);
    if (f == GT_FMT_P4 || f == GT_FMT_AP44 || f == GT_FMT_P8 || f == GT_FMT_AP88) {
        for (int k = 0; k < levels; ++k) {
            int n = (width * height) >> ((2 * k) & 31);
            const u8* s = level[k];
            u8* const out = alloc(unsigned(n) * 4);
            u8* d = out;
            if (f == GT_FMT_P4) {
                for (n /= 2; n > 0; --n, d += 8) {
                    const u8 v = *s++;
                    copy(d, &pal[v & 0xf], 4);
                    d[3] = 0;
                    copy(d + 4, &pal[v >> 4], 4);
                    d[7] = 0;
                }
            } else if (f == GT_FMT_AP44) {
                for (; n > 0; --n, d += 4) {
                    copy(d, &pal[*s >> 4], 4);
                    d[3] = u8(*s << 4);
                    ++s;
                }
            } else if (f == GT_FMT_P8) {
                for (; n > 0; --n, d += 4) {
                    copy(d, &pal[*s++], 4);
                    d[3] = 0;
                }
            } else {
                for (; n > 0; --n, d += 4, s += 2) {
                    copy(d, &pal[s[0]], 4);
                    d[3] = s[1];
                }
            }
            release(level[k]);
            level[k] = out;
        }
    } else {
        const FormatInfo& fi = info(f);
        if (!fi.bytes) return false;
        for (int k = 0; k < levels; ++k) {
            int n = (width * height) >> ((2 * k) & 31);
            u8* const out = alloc(unsigned(n) * 4);
            u8* d = out;
            const u8* s = level[k];
            auto put = [&](unsigned v, bool wide, bool uns) {
                for (int c = 0; c < 4; ++c) {
                    const unsigned m = v & fi.mask[c];
                    const unsigned sh = unsigned(fi.shift[c]) & 31;
                    unsigned x = uns ? m >> sh : unsigned(int(m) >> sh);
                    if (wide) x <<= (8 - fi.nbits[c]) & 31;
                    static const int kAt[4] = {2, 1, 0, 3};
                    d[kAt[c]] = u8(x);
                }
            };
            for (; n > 0; --n, d += 4) {
                switch (fi.bytes) {
                case 1: put(*s, true, false), s += 1; break;
                case 2: put(*reinterpret_cast<const unsigned short*>(s), true, false), s += 2; break;
                case 4: put(*reinterpret_cast<const unsigned*>(s), true, true), s += 4; break;
                case 3: put(unsigned(s[0]) << 16 | unsigned(s[1]) << 8 | s[2], false, false), s += 3; break;
                default: break;
                }
            }
            release(level[k]);
            level[k] = out;
        }
    }
    format = GT_FMT_ARGB8888;
    release(palette);
    palette = nullptr;
    palette_size = 0;
    return true;
}
// 0x10043ef0: from ARGB8888 (split) only. The palettized formats through
// the quantiser over all levels, each tiled to full size.
bool GtImage::ConvertTo(GT_FMT f, int colours) {
    if (mapped) return false;
    if (f == GT_FMT_ARGB8888) return true;
    if (format != GT_FMT_ARGB8888) return false;
    if (merged) return false;
    if (f == GT_FMT_P8 || f == GT_FMT_AP88) {
        u8* const rgb = alloc(unsigned(height * width * levels * 3));
        u8* const idx = alloc(unsigned(height * width * levels));
        if (!colours) colours = 0x100;
        for (int k = 0; k < levels; ++k) {
            const u8* s = level[k];
            u8* d = rgb + width * height * k * 3;
            const int rep = 1 << (k & 31);
            for (int r = 0; r < rep; ++r)
                for (int y = 0; y < height >> (k & 31); ++y)
                    for (int r2 = 0; r2 < rep; ++r2) {
                        const int wl = width >> (k & 31);
                        for (int x = 0; x < wl; ++x, d += 3) {
                            const u8* px = s + (wl * y + x) * 4;
                            d[0] = px[2], d[1] = px[1], d[2] = px[0];
                        }
                    }
        }
        u8 pal[0x300];
        quantise(rgb, idx, unsigned(width), unsigned(height * levels), colours, pal);
        release(rgb);
        palette_size = colours;
        palette = reinterpret_cast<CcColorInt*>(alloc(unsigned(colours) * 4));
        u8* const pp = ptr_as<u8>(palette);
        for (int i = 0; i < palette_size; ++i) pp[i * 4 + 2] = pal[i], pp[i * 4 + 1] = pal[0x100 + i], pp[i * 4] = pal[0x200 + i];
        const bool ap = f == GT_FMT_AP88;
        format = f;
        for (int k = 0; k < levels; ++k) {
            const u8* alpha = level[k];
            if (!ap) release(level[k]);
            u8* const out = alloc(unsigned(GetImageSize(k)));
            u8* d = out;
            const u8* s = idx + width * height * k;
            const int wl = width >> (k & 31), hl = height >> (k & 31);
            for (int y = 0; y < hl; ++y) {
                for (int x = 0; x < wl; ++x) {
                    *d++ = *s++;
                    if (ap) *d++ = alpha[3], alpha += 4;
                }
                s += width - wl;
            }
            if (ap) release(level[k]);
            level[k] = out;
        }
        release(idx);
        return true;
    }
    const FormatInfo& fi = info(f);
    if (!fi.bytes) return false;
    for (int k = 0; k < levels; ++k) {
        const u8* s = level[k];
        int n = (height * width) >> ((2 * k) & 31);
        auto pack = [&](const u8* p) {
            return ((unsigned(p[2]) >> ((8 - fi.nbits[0]) & 31)) << (unsigned(fi.shift[0]) & 31)) +
                   ((unsigned(p[1]) >> ((8 - fi.nbits[1]) & 31)) << (unsigned(fi.shift[1]) & 31)) +
                   ((unsigned(p[3]) >> ((8 - fi.nbits[3]) & 31)) << (unsigned(fi.shift[3]) & 31)) +
                   ((unsigned(p[0]) >> ((8 - fi.nbits[2]) & 31)) << (unsigned(fi.shift[2]) & 31));
        };
        u8* out = nullptr;
        switch (fi.bytes) {
        case 1: {
            out = alloc(unsigned(n));
            for (u8* d = out; n > 0; --n, s += 4) *d++ = u8(pack(s));
            break;
        }
        case 2: {
            out = alloc(unsigned(n) * 2);
            for (u8* d = out; n > 0; --n, s += 4, d += 2) *reinterpret_cast<unsigned short*>(d) = (unsigned short)pack(s);
            break;
        }
        case 4: {
            out = alloc(unsigned(n) * 4);
            for (u8* d = out; n > 0; --n, s += 4, d += 4) *reinterpret_cast<unsigned*>(d) = pack(s);
            break;
        }
        case 3: {
            out = alloc(unsigned(n) * 3);
            for (u8* d = out; n > 0; --n, s += 4, d += 3) {
                const unsigned v = pack(s);
                d[2] = u8(v), d[0] = u8(v >> 16), d[1] = u8(v >> 8);
            }
            break;
        }
        default: break;
        }
        if (out) {
            release(level[k]);
            level[k] = out;
        }
    }
    format = f;
    return true;
}

// ---- copies -------------------------------------------------------------------------

// 0x10043430
GtImage* GtImage::Duplicate() {
    GtImage* const d = new GtImage;
    d->format = format, d->width = width, d->height = height, d->palette_size = palette_size, d->checksum = checksum;
    if (palette) {
        d->palette = reinterpret_cast<CcColorInt*>(alloc(unsigned(palette_size) * 4));
        for (int i = 0; i < palette_size; ++i) d->palette[i] = palette[i];
    }
    d->levels = levels;
    d->merged = merged;
    if (!merged) {
        for (int k = 0; k < levels; ++k) {
            d->level[k] = alloc(unsigned(GetImageSize(k)));
            copy(d->level[k], level[k], unsigned(GetImageSize(k)));
        }
    } else {
        const unsigned n = unsigned(GetImageSize(-0x100));
        d->level[0] = alloc(n);
        copy(d->level[0], level[0], n);
        int at = 0;
        for (int k = 0; k < levels; ++k) {
            d->level[k] = d->level[0] + at;
            at += GetImageSize(k);
        }
    }
    return d;
}
// 0x100435e0: the rectangle of level 0, its mip levels made again,
// optimised; the checksum computed (and thrown away) if this one has one.
GtImage* GtImage::Duplicate(int x0, int y0, int x1, int y1) {
    GtImage* const d = new GtImage;
    d->Create(x1 - x0, y1 - y0, format);
    if (palette) {
        d->palette_size = palette_size;
        release(d->palette);
        d->palette = reinterpret_cast<CcColorInt*>(alloc(unsigned(palette_size) * 4));
        for (int i = 0; i < palette_size; ++i) d->palette[i] = palette[i];
    }
    const int bpp = GetImageSize(0) / (height * width);
    if (y0 < y1) {
        const unsigned row = unsigned(bpp * (x1 - x0));
        unsigned at = 0;
        int y = y0;
        do {
            copy(d->level[0] + at, level[0] + (width * y + x0) * bpp, row);
            ++y;
            at += row;
        } while (y < y1);
    }
    d->CreateMipmapLevels(levels);
    d->Optimize();
    if (checksum) d->GetCRC();
    return d;
}

// ---- reshaping ------------------------------------------------------------------------

// 0x10041ee0
bool GtImage::Resize(int nw, int nh, bool filter) {
    CC_PROBE(GtImageResize);
    if (mapped) return false;
    if (nw == width && nh == height) return true;
    if (!nw || !nh) return false;
    bool had_crc = checksum != 0;
    const unsigned char was_merged = merged;
    Split();
    if (filter) {
        const GT_FMT old = format;
        GtImage* const src = Duplicate();
        src->Convert(GT_FMT_ARGB8888, true);
        Free();
        height = nh, format = GT_FMT_ARGB8888, width = nw, palette_size = 0, levels = 1;
        level[0] = alloc(unsigned(GetImageSize(0)));
        if (palette_size) palette = reinterpret_cast<CcColorInt*>(alloc(unsigned(palette_size) << 2));
        CreateMipmapLevels(src->levels);
        for (int k = 0; k < levels; ++k) {
            volatile float SW = float(src->width >> (k & 31)), SH = float(src->height >> (k & 31));
            volatile float DW = float(width >> (k & 31)), DH = float(height >> (k & 31));
            const u8* sp = src->level[k];
            u8* const dp = level[k];
            volatile float y = 0;
            // PUE1 (0x100427d0): the box edges divided by the size instead of
            // multiplied by its inverse; a NaN size enters the loops.
            const bool p1 = pue1();
            if (!nf::lt(X(0.0f), X(DH))) continue;
            do {
                if (nf::lt(X(0.0f), X(DW))) {
                    const X inv = X(1.0f) / DH;
                    volatile float Y1 = float(p1 ? ((X(y) + 1.0f) * SH) / DH : ((X(y) + 1.0f) * inv) * SH);
                    volatile float Y0 = float(p1 ? (X(y) * SH) / DH : (inv * y) * SH);
                    volatile float invx = float(X(1.0f) / DW);
                    const int row = ftol(X(y)) * ftol(X(DW));
                    const int sh = ftol(X(SH));
                    const int sw = ftol(X(SW));
                    (void)sh;
                    X x = 0.0f;
                    do {
                        volatile float T = float(X(1.0f) + x);
                        volatile float X1 = float(p1 ? (X(T) * SW) / DW : (X(invx) * T) * SW);
                        volatile float X0 = float(p1 ? (x * SW) / DW : (X(invx) * x) * SW);
                        sample_box(sp, sw, dp + 4 * (ftol(x) + row), X0, Y0, X1, Y1);
                        x = T;
                    } while (nf::lt(x, X(DW)));
                }
                y = float(X(y) + 1.0f);
            } while (nf::lt(X(y), X(DH)));
        }
        destroy(src);
        if (had_crc) checksum = GetCRC();
        Convert(old, true);
        width = nw, height = nh;
        had_crc = false;
    } else {
        const int bpp = GetImageSize(0) / (height * width);
        for (int k = 0; k < levels; ++k) {
            const unsigned size = unsigned(((nw * nh) >> ((2 * k) & 31)) * bpp);
            u8* const out = alloc(size);
            for (unsigned i = 0; i < size; ++i) out[i] = 0;
            const u8* src = level[k];
            int rows = nh >> (k & 31), sy = 0;
            u8* d = out;
            const int nwl = nw >> (k & 31);
            if (rows) {
                do {
                    if (sy >= height >> (k & 31)) sy = 0, src = level[k];
                    if (width < nw) {
                        for (int x = 0; x < nwl;) {
                            const int swl = width >> (k & 31);
                            if (nwl < swl + x) {
                                const unsigned bytes = unsigned((nwl - x) * bpp);
                                copy(d, src, bytes);
                                d += bytes;
                                x += int(bytes);
                            } else {
                                copy(d, src, unsigned(swl * bpp));
                                d += swl * bpp;
                                x += swl;
                            }
                        }
                    } else {
                        copy(d, src, unsigned(nwl * bpp));
                        d += nwl * bpp;
                    }
                    src += (width >> (k & 31)) * bpp;
                    ++sy;
                } while (--rows);
            }
            release(level[k]);
            level[k] = out;
        }
        width = nw, height = nh;
    }
    if (was_merged) Merge();
    if (had_crc) checksum = GetCRC();
    return true;
}
// 0x10042410: P8 and AP88 only; always true.
bool GtImage::Optimize() {
    if (format != GT_FMT_P8 && format != GT_FMT_AP88) return true;
    const bool ap = format == GT_FMT_AP88;
    const int step = ap ? 2 : 1;
    u8 map[256];
    for (u8& m : map) m = 0;
    for (int k = 0; k < levels; ++k) {
        const int n = (height * width) >> ((2 * k) & 31);
        for (int i = 0; i < n; ++i) map[level[k][i * step]] = 1;
    }
    unsigned* const pal = ptr_as<unsigned>(palette);
    int used = 0;
    for (int i = 0; i < 256; ++i) {
        if (!map[i]) continue;
        if (!ap || used != i) pal[used] = pal[i];
        int j = 0;
        for (; j < used; ++j)
            if (pal[used] == pal[j]) {
                map[i] = u8(j);
                break;
            }
        if (j == used) map[i] = u8(used++);
    }
    palette_size = used;
    auto remap = [&] {
        for (int k = 0; k < levels; ++k)
            for (int i = 0; i < (width * height) >> ((2 * k) & 31); ++i) level[k][i * step] = map[level[k][i * step]];
    };
    remap();
    unsigned* const np = reinterpret_cast<unsigned*>(alloc(unsigned(palette_size) * 4));
    for (int i = 0; i < palette_size; ++i) np[i] = pal[i];
    release(palette);
    palette = reinterpret_cast<CcColorInt*>(np);
    u8* const pb = reinterpret_cast<u8*>(np);
    for (int i = 0; i < palette_size; ++i) pb[i * 4 + 3] = u8(i);
    qsort(np, unsigned(palette_size), 4, by_brightness);
    for (int i = 0; i < palette_size; ++i) map[pb[i * 4 + 3]] = u8(i);
    for (int i = 0; i < palette_size; ++i) pb[i * 4 + 3] = 0;
    remap();
    return true;
}
// 0x10042a70: horizontal (4-bit pixels as the original: its pointers never
// move; under 8 bits otherwise nothing is copied), then vertical.
void GtImage::Flip(bool h, bool v) {
    if (!h && !v) return;
    const unsigned crc = checksum;
    const unsigned char was_merged = merged;
    Split();
    const int bits = bits_of(format);
    auto lw = [&](int k) { return k < 0 || levels <= k ? 0 : width >> (k & 31); };
    auto lh = [&](int k) { return k < 0 || levels <= k ? 0 : height >> (k & 31); };
    auto put_back = [&](int k, u8* p) {
        if (!mapped) {
            release(level[k]);
            level[k] = p;
        } else {
            copy(level[k], p, unsigned(GetImageSize(k)));
            release(p);
        }
    };
    if (h)
        for (int k = 0; k < levels; ++k) {
            u8* const p = alloc(unsigned(GetImageSize(k)));
            const int nb = bits >> 3;
            for (int y = 0; y < lh(k); ++y) {
                const int row = ((lw(k) * bits) >> 3) * y;
                const u8* s = level[k] + row;
                u8* d = p + (((lw(k) * bits) >> 3) - nb) + row;
                for (int x = 0; x < lw(k);) {
                    if (bits == 4) {
                        if (!(x & 1)) *d = u8(((*s >> 4 ^ *d) & 0xf) ^ *d);
                        else *d = u8((*d & 0xf) ^ u8(*s << 4));
                        ++x;
                    } else {
                        if (bits > 7) {
                            for (int i = 0; i < nb; ++i) d[i] = s[i];
                            s += nb;
                            d -= nb;
                        }
                        ++x;
                    }
                }
            }
            put_back(k, p);
        }
    if (v)
        for (int k = 0; k < levels; ++k) {
            u8* const p = alloc(unsigned(GetImageSize(k)));
            const unsigned row = unsigned((lw(k) * bits) >> 3);
            const u8* s = level[k];
            u8* d = p + (GetImageSize(k) - int(row));
            for (int y = 0; y < lh(k); ++y) {
                copy(d, s, row);
                d -= row;
                s += row;
            }
            put_back(k, p);
        }
    if (was_merged) Merge();
    if (crc) checksum = GetCRC();
}
// 0x10042dd0: a quarter turn of every level; width and height swapped.
void GtImage::Rotate(bool cw) {
    const unsigned crc = checksum;
    const unsigned char was_merged = merged;
    Split();
    const int bpp = bits_of(format) >> 3;
    for (int k = 0; k < levels; ++k) {
        const u8* const s = level[k];
        u8* const p = alloc(unsigned(GetImageSize(k)));
        const int w = k < 0 || levels <= k ? 0 : width >> (k & 31);
        const int h = k < 0 || levels <= k ? 0 : height >> (k & 31);
        if (cw) {
            if (h > 0) {
                int dcol = h * bpp, srow = 0;
                for (int y = h; y; --y) {
                    int doff = 0;
                    for (int x = 0; x < w; ++x, doff += h)
                        for (int i = 0; i < bpp; ++i) p[i + dcol + doff] = s[(srow + x) * bpp + i];
                    dcol -= bpp;
                    srow += w;
                }
            }
        } else {
            for (int y = 0, srow = 0; y < h; ++y, srow += w) {
                u8* d = p + (h * w + y) * bpp;
                for (int x = 0; x < w; ++x, d -= h * bpp)
                    for (int i = 0; i < bpp; ++i) d[i] = s[(srow + x) * bpp + i];
            }
        }
        if (!mapped) {
            release(level[k]);
            level[k] = p;
        } else {
            copy(level[k], p, unsigned(GetImageSize(k)));
            release(p);
        }
    }
    const int t = height;
    height = width;
    width = t;
    if (was_merged) Merge();
    if (crc) checksum = GetCRC();
}
