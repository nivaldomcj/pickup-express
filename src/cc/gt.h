// Cc.dll's Gt* side (the renderer plugins' interface, docs/engine/renderer-plugin.md
// and docs/engine/engine-cc.md): pixel formats, GtConvert, and the small value
// classes. Layouts and exported members as the original (docs/port/cc-replacement.md,
// "Step 4.6"). Definitions in gtformat.cpp. GtVertex is in clip.h.
#pragma once

#include "ptr32.h"

CC_LAYOUT_BEGIN

enum GT_FMT {
    GT_FMT_NONE, GT_FMT_P4, GT_FMT_AP44, GT_FMT_P8, GT_FMT_AP88, GT_FMT_RGB565, GT_FMT_ARGB4444, GT_FMT_RGB888,
    GT_FMT_ARGB8888, GT_FMT_RGB332, GT_FMT_RGB555, GT_FMT_ARGB1555, GT_FMT_ARGB8332, GT_FMT_DXT1, GT_FMT_DXT2,
    GT_FMT_DXT3, GT_FMT_DXT4, GT_FMT_DXT5, GT_FMT_BGR565, GT_FMT_BGRA4444, GT_FMT_BGR888, GT_FMT_BGRA8888,
    GT_FMT_BGR233, GT_FMT_BGR555, GT_FMT_BGRA5551, GT_FMT_BGRA2338, GT_FMT_ABGR4444, GT_FMT_ABGR8888,
    GT_FMT_ABGR1555, GT_FMT_ABGR8233, GT_FMT_RGBA4444, GT_FMT_RGBA8888, GT_FMT_RGBA5551, GT_FMT_RGBA3328,
    GT_FMT_COUNT
};

// The blend mode (docs/engine/engine-cc.md, "GT_ALPHA"; the names are ours).
enum GT_ALPHA { GT_ALPHA_NONE, GT_ALPHA_SCREEN, GT_ALPHA_MULTIPLY, GT_ALPHA_BLEND };

namespace pux::cc::gt {
// One format (the original keeps two copies of the table, 0x100584d8 with
// the index first and 0x10058c74; same contents).
struct FormatInfo {
    signed char colour_bits;   // +0x00
    signed char bits;          // +0x01 per pixel (GtGetPixelSize)
    signed char bytes;         // +0x02 per pixel (0: not convertible)
    signed char alpha;         // +0x03
    int palette;               // +0x04 entries
    unsigned mask[4];          // +0x08 r, g, b, a
    signed char nbits[4];      // +0x18
    signed char shift[4];      // +0x1c
    Ptr32<const char> name;          // +0x20
};
extern const FormatInfo kFormats[GT_FMT_COUNT];
}  // namespace pux::cc::gt

int GtGetPixelSize(GT_FMT f);       // bits per pixel
char* GtGetFormatName(GT_FMT f);    // "GT_FMT_..."
// Copies min(w) x min(h) pixels from src to dst; the same format byte for
// byte, another by shifting each channel's top bits into place (no palette:
// formats without masks give 0, 24-bit pixels are big-endian in memory).
void GtConvert(void* src, GT_FMT sf, int sw, int sh, int spitch, void* dst, GT_FMT df, int dw, int dh, int dpitch);

class GtMaterial {  // 0x10; only the copy is exported (the same code as GtMappingCoord's)
public:
    GtMaterial& operator=(const GtMaterial& b);
    unsigned w[4];
};
class GtMappingCoord {  // 0x10
public:
    GtMappingCoord& operator=(const GtMappingCoord& b);
    unsigned w[4];
};
class GtFontChar {  // 0x14: a glyph of a GtFont
protected:
    GtFontChar();  // all zero
public:
    GtFontChar& operator=(const GtFontChar& b);
    unsigned w[5];
};

static_assert(sizeof(pux::cc::gt::FormatInfo) == 0x24);
static_assert(sizeof(GtMaterial) == 0x10 && sizeof(GtMappingCoord) == 0x10 && sizeof(GtFontChar) == 0x14);

CC_LAYOUT_END
