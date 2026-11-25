// .fnt bitmap fonts (Cc.dll GtFont). Format and drawing rules: docs/formats/fnt.md
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace pux::fnt {

struct Glyph {
    int x = 0, y = 0, w = 0, h = 0;  // rectangle in the texture, pixels
    std::string texture;              // .gti name in the font's folder
};

struct Font {
    int hspace = 0;                                 // extra advance after each glyph
    std::array<std::optional<Glyph>, 256> glyphs;   // indexed by Latin-1 byte
    size_t count() const;
};

// GtFont::Read rules (Cc.dll 0x100401b0); never throws on content.
Font parse(std::span<const uint8_t> data);

struct Quad {
    float x = 0, y = 0, w = 0, h = 0;  // screen pixels, y down
    const Glyph* glyph = nullptr;      // nullptr: missing glyph, drawn as a filled box
    uint32_t colour = 0xFFFFFFFF;      // ARGB
};

// Layout like GtFont::Print with left/top alignment: bytes 1..7 switch colour
// (red, green, blue, yellow, magenta, cyan, white), '\n' starts a line
// (line height = tallest glyph + 1), a missing glyph is a 4x4 box advancing
// 4 + HSpace. Positions are floored unless `subpixel`.
std::vector<Quad> layout(const Font& f, std::string_view latin1, float x, float y, float scale = 1.0f,
                         uint32_t colour = 0xFFFFFFFF, bool subpixel = false);

}  // namespace pux::fnt
