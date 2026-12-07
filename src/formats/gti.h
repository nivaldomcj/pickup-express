// .gti images (Cc.dll GtImage). Format: docs/formats/gti.md
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace pux::gti {

// GT_FMT values that occur on the discs (full table in docs/engine/engine-cc.md)
enum class Format : uint32_t { P8 = 3, AP88 = 4, RGB888 = 7, ARGB8888 = 8 };

struct Image {
    uint32_t format = 0;  // GT_FMT
    uint32_t width = 0, height = 0;
    uint32_t mip_levels = 0;
    std::vector<uint8_t> palette;              // 4 bytes per entry: B G R x
    std::vector<std::vector<uint8_t>> levels;  // level i: (w*h*bpp/8) >> 2i bytes
    bool has_alpha() const;
};

struct File {
    std::optional<uint32_t> crc;  // first CRC0 chunk
    std::vector<Image> images;    // one per pixel format
};

struct Rgba {
    uint32_t width = 0, height = 0;
    std::vector<uint8_t> pixels;  // R G B A, rows top to bottom
};

File parse(std::span<const uint8_t> data, const char* where = "gti");

// Best decodable image: ARGB8888, RGB888, AP88, P8 (nullptr if none)
const Image* pick(const File& f);

Rgba to_rgba(const Image& img, uint32_t level = 0);

// CRC0 as the engine computes it (GtImage::GetCRC): CRC-32 of the image
// converted to ARGB8888 (B G R A bytes, all levels); opaque images get alpha 0.
uint32_t checksum(const File& f);

}  // namespace pux::gti
