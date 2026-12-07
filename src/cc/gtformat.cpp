// Cc.dll's pixel formats, GtConvert, GtVertex and the small Gt value classes
// (gt.h, clip.h), following the original's code (addresses below;
// docs/port/cc-replacement.md, "Step 4.6.1"; docs/engine/engine-cc.md, "Pixel formats").
#include "gt.h"
#include "x87mem.h"

#include "camera.h"
#include "ccmath_impl.h"
#include "clip.h"
#include "probe.h"

namespace pux::cc::gt {
#define M(r, g, b, a) {r, g, b, a}
const FormatInfo kFormats[GT_FMT_COUNT] = {
    {0, 0, 0, 0, 0, M(0, 0, 0, 0), M(0, 0, 0, 0), M(0, 0, 0, 0), "GT_FMT_NONE"},
    {4, 0, 0, 0, 16, M(0, 0, 0, 0), M(0, 0, 0, 0), M(0, 0, 0, 0), "GT_FMT_P4"},
    {4, 8, 1, 1, 16, M(0, 0, 0, 0), M(0, 0, 0, 0), M(0, 0, 0, 0), "GT_FMT_AP44"},
    {8, 8, 1, 0, 256, M(0, 0, 0, 0), M(0, 0, 0, 0), M(0, 0, 0, 0), "GT_FMT_P8"},
    {8, 16, 2, 1, 256, M(0, 0, 0, 0), M(0, 0, 0, 0), M(0, 0, 0, 0), "GT_FMT_AP88"},
    {16, 16, 2, 0, 0, M(0xf800, 0x7e0, 0x1f, 0), M(5, 6, 5, 0), M(11, 5, 0, 0), "GT_FMT_RGB565"},
    {12, 16, 2, 1, 0, M(0xf00, 0xf0, 0xf, 0xf000), M(4, 4, 4, 4), M(8, 4, 0, 12), "GT_FMT_ARGB4444"},
    {24, 24, 3, 0, 0, M(0xff0000, 0xff00, 0xff, 0), M(8, 8, 8, 0), M(16, 8, 0, 0), "GT_FMT_RGB888"},
    {24, 32, 4, 1, 0, M(0xff0000, 0xff00, 0xff, 0xff000000u), M(8, 8, 8, 8), M(16, 8, 0, 24), "GT_FMT_ARGB8888"},
    {8, 8, 1, 0, 0, M(0xe0, 0x1c, 3, 0), M(3, 3, 2, 0), M(5, 2, 0, 0), "GT_FMT_RGB332"},
    {15, 16, 2, 0, 0, M(0x7c00, 0x3e0, 0x1f, 0), M(5, 5, 5, 0), M(10, 5, 0, 0), "GT_FMT_RGB555"},
    {15, 16, 2, 1, 0, M(0x7c00, 0x3e0, 0x1f, 0x8000), M(5, 5, 5, 1), M(10, 5, 0, 15), "GT_FMT_ARGB1555"},
    {8, 16, 2, 1, 0, M(0xe0, 0x1c, 3, 0xff00), M(3, 3, 2, 8), M(5, 2, 0, 8), "GT_FMT_ARGB8332"},
    {0, 0, 0, 0, 0, M(0, 0, 0, 0), M(0, 0, 0, 0), M(0, 0, 0, 0), "GT_FMT_DXT1"},
    {0, 0, 0, 0, 0, M(0, 0, 0, 0), M(0, 0, 0, 0), M(0, 0, 0, 0), "GT_FMT_DXT2"},
    {0, 0, 0, 0, 0, M(0, 0, 0, 0), M(0, 0, 0, 0), M(0, 0, 0, 0), "GT_FMT_DXT3"},
    {0, 0, 0, 0, 0, M(0, 0, 0, 0), M(0, 0, 0, 0), M(0, 0, 0, 0), "GT_FMT_DXT4"},
    {0, 0, 0, 0, 0, M(0, 0, 0, 0), M(0, 0, 0, 0), M(0, 0, 0, 0), "GT_FMT_DXT5"},
    {16, 16, 2, 0, 0, M(0x1f, 0x7e0, 0xf800, 0), M(5, 6, 5, 0), M(0, 5, 11, 0), "GT_FMT_BGR565"},
    {12, 16, 2, 1, 0, M(0xf0, 0xf00, 0xf000, 0xf), M(4, 4, 4, 4), M(4, 8, 12, 0), "GT_FMT_BGRA4444"},
    {24, 24, 3, 0, 0, M(0xff, 0xff00, 0xff0000, 0), M(8, 8, 8, 0), M(0, 8, 16, 0), "GT_FMT_BGR888"},
    {24, 32, 4, 1, 0, M(0xff00, 0xff0000, 0xff000000u, 0xff), M(8, 8, 8, 8), M(24, 16, 8, 0), "GT_FMT_BGRA8888"},
    {8, 8, 1, 0, 0, M(7, 0x38, 0xc0, 0), M(3, 3, 2, 0), M(0, 3, 6, 0), "GT_FMT_BGR233"},
    {15, 16, 2, 0, 0, M(0x1f, 0x3e0, 0x7c00, 0), M(5, 5, 5, 0), M(0, 5, 10, 0), "GT_FMT_BGR555"},
    {15, 16, 2, 1, 0, M(0x3e, 0x7c0, 0xf800, 1), M(5, 5, 5, 1), M(1, 6, 11, 0), "GT_FMT_BGRA5551"},
    {8, 16, 2, 1, 0, M(0x700, 0x3800, 0xc000, 0xff), M(3, 3, 2, 8), M(8, 11, 14, 0), "GT_FMT_BGRA2338"},
    {12, 16, 2, 1, 0, M(0xf, 0xf0, 0xf00, 0xf000), M(4, 4, 4, 4), M(0, 4, 8, 12), "GT_FMT_ABGR4444"},
    {24, 32, 4, 1, 0, M(0xff, 0xff00, 0xff0000, 0xff000000u), M(8, 8, 8, 8), M(0, 8, 16, 24), "GT_FMT_ABGR8888"},
    {15, 16, 2, 1, 0, M(0x1f, 0x3e0, 0x7c00, 0x8000), M(5, 5, 5, 1), M(0, 5, 10, 15), "GT_FMT_ABGR1555"},
    {8, 16, 2, 1, 0, M(7, 0x38, 0xc0, 0xff00), M(3, 3, 2, 8), M(0, 3, 6, 8), "GT_FMT_ABGR8233"},
    {12, 16, 2, 1, 0, M(0xf000, 0xf00, 0xf0, 0xf), M(4, 4, 4, 4), M(12, 8, 4, 0), "GT_FMT_RGBA4444"},
    {24, 32, 4, 1, 0, M(0xff000000u, 0xff0000, 0xff00, 0xff), M(8, 8, 8, 8), M(24, 16, 8, 0), "GT_FMT_RGBA8888"},
    {15, 16, 2, 1, 0, M(0xf800, 0x7c0, 0x3e, 1), M(5, 5, 5, 1), M(11, 6, 1, 0), "GT_FMT_RGBA5551"},
    {8, 16, 2, 1, 0, M(0xe000, 0x1c00, 0x300, 0xff), M(3, 3, 2, 8), M(14, 11, 8, 0), "GT_FMT_RGBA3328"},
};
#undef M
}  // namespace pux::cc::gt

namespace {
using pux::cc::gt::FormatInfo;
using pux::cc::gt::kFormats;
using u8 = unsigned char;

inline void put_u(void* d, const void* s) {
    *static_cast<volatile unsigned*>(d) = *static_cast<const volatile unsigned*>(s);
}
inline unsigned load(const u8* p, int bytes) {
    switch (bytes) {
    case 1: return p[0];
    case 2: return p[0] | unsigned(p[1]) << 8;
    case 3: return unsigned(p[0]) << 16 | unsigned(p[1]) << 8 | p[2];  // big-endian
    default: return p[0] | unsigned(p[1]) << 8 | unsigned(p[2]) << 16 | unsigned(p[3]) << 24;
    }
}
inline void store(u8* p, int bytes, unsigned v) {
    switch (bytes) {
    case 1: p[0] = u8(v); break;
    case 2: p[0] = u8(v), p[1] = u8(v >> 8); break;
    case 3: p[2] = u8(v), p[1] = u8(v >> 8), p[0] = u8(v >> 16); break;
    default: p[0] = u8(v), p[1] = u8(v >> 8), p[2] = u8(v >> 16), p[3] = u8(v >> 24); break;
    }
}
// The original's 16 kernels (0x1003af60 + 0x230 k, one per pair of pixel
// sizes) patch these shifts and masks into their own code; a pixel is the
// OR of each channel's bits shifted (count mod 32, as the CPU takes it)
// and masked. The loops are do-while: w and h are at least 1.
void kernel(const u8* s, const FormatInfo& sf, int sskip, u8* d, const FormatInfo& df, int dskip, int w, int h) {
    bool left[4];
    unsigned count[4], mask[4];
    for (int c = 0; c < 4; ++c) {
        const int k = int(sf.shift[c]) - df.nbits[c] + sf.nbits[c] - df.shift[c];
        left[c] = k < 0;
        count[c] = unsigned(left[c] ? -k : k) & 31;
        mask[c] = (left[c] ? sf.mask[c] << count[c] : sf.mask[c] >> count[c]) & df.mask[c];
    }
    const int sb = sf.bytes, db = df.bytes;
    unsigned rows = unsigned(h);
    do {
        unsigned n = unsigned(w);
        do {
            const unsigned v = load(s, sb);
            unsigned out = 0;
            for (int c = 0; c < 4; ++c) out |= (left[c] ? v << count[c] : v >> count[c]) & mask[c];
            store(d, db, out);
            s += sb, d += db;
        } while (--n);
        s += sskip, d += dskip;
    } while (--rows);
}
}  // namespace

int GtGetPixelSize(GT_FMT f) { return kFormats[f].bits; }                    // 0x100450a0
char* GtGetFormatName(GT_FMT f) { return const_cast<char*>(raw(kFormats[f].name)); }  // 0x100450b0

// 0x1003a7b0 (its first call makes the 16 kernels' code writable).
void GtConvert(void* src, GT_FMT sf, int sw, int sh, int sp, void* dst, GT_FMT df, int dw, int dh, int dp) {
    CC_PROBE(GtConvert);
    const u8* s = static_cast<const u8*>(src);
    u8* d = static_cast<u8*>(dst);
    if (sf == df) {
        const int h = sh <= dh ? sh : dh;
        const int w = sw <= dw ? sw : dw;
        const unsigned n = unsigned((GtGetPixelSize(sf) * w) >> 3);
        if (!h) return;
        unsigned rows = unsigned(h);
        do {
            for (unsigned i = 0; i < n; ++i) d[i] = s[i];
            s += sp, d += dp;
        } while (--rows);
        return;
    }
    const int w = dw < sw ? dw : sw;
    const int h = sh <= dh ? sh : dh;
    const FormatInfo& a = kFormats[sf];
    const FormatInfo& b = kFormats[df];
    if (a.bytes < 1 || a.bytes > 4 || b.bytes < 1 || b.bytes > 4) return;
    kernel(s, a, sp - w * a.bytes, d, b, dp - w * b.bytes, w, h);
}

// ---- GtVertex (0x48) -------------------------------------------------------------------

GtVertex::GtVertex() {  // 0x1003a660
    gouraud = 0, alpha = 0, has_uv = 0, rhw_valid = 0, projected = 0;
}
GtVertex& GtVertex::operator=(const GtVertex& b) {  // 0x100053d0
    for (int k = 0; k < 0x12; ++k) put_u(reinterpret_cast<unsigned*>(this) + k, reinterpret_cast<const unsigned*>(&b) + k);
    return *this;
}
// 0x1003a680: each sum in one x87 expression, the reads in the original's
// order (this may be b).
void GtVertex::ClipFrom(GtVertex& a, GtVertex& b, float t) {
    using pux::cc::F;
    using pux::cc::x87::lerp;  // every operand from memory, as the original (x87mem.h)
    put_u(&r, &a.r), put_u(&g, &a.g), put_u(&this->b, &a.b), put_u(&this->a, &a.a);
    const unsigned char both = b.projected && a.projected;
    projected = both;
    has_uv = a.has_uv;
    if (a.has_uv) {
        u = F(lerp(b.u, a.u, t, a.u));
        v = F(lerp(b.v, a.v, t, a.v));
    }
    gouraud = a.gouraud;
    if (a.gouraud) {
        r = F(lerp(b.r, a.r, t, r));
        g = F(lerp(b.g, a.g, t, g));
        this->b = F(lerp(b.b, a.b, t, this->b));
    }
    alpha = a.alpha;
    if (a.alpha) this->a = F(lerp(b.a, a.a, t, this->a));
    if (both) {
        uw = F(lerp(b.uw, a.uw, t, a.uw));
        vw = F(lerp(b.vw, a.vw, t, a.vw));
        rw = F(lerp(b.rw, a.rw, t, a.rw));
        gw = F(lerp(b.gw, a.gw, t, a.gw));
        bw = F(lerp(b.bw, a.bw, t, a.bw));
        aw = F(lerp(b.aw, a.aw, t, a.aw));
    }
}

// ---- small value classes -----------------------------------------------------------

GtMaterial& GtMaterial::operator=(const GtMaterial& b) {  // 0x100053f0
    for (int k = 0; k < 4; ++k) put_u(&w[k], &b.w[k]);
    return *this;
}
GtMappingCoord& GtMappingCoord::operator=(const GtMappingCoord& b) {  // 0x100053f0
    for (int k = 0; k < 4; ++k) put_u(&w[k], &b.w[k]);
    return *this;
}
GtFontChar::GtFontChar() {  // 0x1003f790
    w[3] = w[2] = w[1] = w[0] = 0;
    w[4] = 0;
}
GtFontChar& GtFontChar::operator=(const GtFontChar& b) {  // 0x100066f0
    for (int k = 0; k < 5; ++k) put_u(&w[k], &b.w[k]);
    return *this;
}

void CcCamera::SetDevice(GtDevice* d) { device = d; }  // 0x10018560
