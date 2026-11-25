#include "formats/gti.h"

#include <array>
#include <string>

#include "formats/reader.h"

namespace pux::gti {
namespace {

uint32_t bits_per_pixel(uint32_t fmt) {
    switch (fmt) {
        case 1: return 4;
        case 2: case 3: case 9: return 8;
        case 4: case 5: case 6: case 10: case 11: case 12: return 16;
        case 7: return 24;
        case 8: return 32;
        default: return 0;
    }
}

Image parse_imag(Reader& r) {
    Image im;
    im.format = r.u32();
    im.width = r.u32();
    im.height = r.u32();
    uint32_t npal = r.u32();
    im.mip_levels = r.u32();
    uint32_t bpp = bits_per_pixel(im.format);
    if (bpp == 0)
        r.fail("unsupported GT_FMT " + std::to_string(im.format));
    if (im.width == 0 || im.height == 0 || im.width > 8192 || im.height > 8192 || im.mip_levels > 16)
        r.fail("implausible image header");
    auto pal = r.take(size_t(npal) * 4);
    im.palette.assign(pal.begin(), pal.end());
    for (uint32_t i = 0; i < im.mip_levels; ++i) {
        size_t size = (size_t(im.width) * im.height * bpp / 8) >> (2 * i);
        auto px = r.take(size);
        im.levels.emplace_back(px.begin(), px.end());
    }
    if (!r.empty())
        r.fail(std::to_string(r.left()) + " bytes left in Imag");
    return im;
}

std::array<uint32_t, 256> make_crc_table() {
    std::array<uint32_t, 256> t{};
    for (uint32_t i = 0; i < 256; ++i) {
        uint32_t c = i;
        for (int k = 0; k < 8; ++k)
            c = (c & 1) ? (c >> 1) ^ 0xEDB88320u : c >> 1;
        t[i] = c;
    }
    return t;
}

}  // namespace

bool Image::has_alpha() const {
    return format == uint32_t(Format::AP88) || format == uint32_t(Format::ARGB8888);
}

File parse(std::span<const uint8_t> data, const char* where) {
    Reader r(data, where);
    auto magic = r.take(4);
    if (std::string(magic.begin(), magic.end()) != "GtIm")
        r.fail("not a GtIm file");
    if (uint32_t v = r.u32(); v != 4)
        r.fail("version " + std::to_string(v) + ", expected 4");
    File f;
    while (!r.empty()) {
        auto tag = r.take(4);
        uint32_t len = r.u32();
        Reader body(r.take(len), r.where());
        std::string t(tag.begin(), tag.end());
        if (t == "CRC0") {
            uint32_t crc = body.u32();
            if (!f.crc) f.crc = crc;
        } else if (t == "Imag") {
            f.images.push_back(parse_imag(body));
        }
        // other chunks are skipped, as GtImage does
    }
    return f;
}

const Image* pick(const File& f) {
    for (auto want : {Format::ARGB8888, Format::RGB888, Format::AP88, Format::P8})
        for (const auto& im : f.images)
            if (im.format == uint32_t(want)) return &im;
    return nullptr;
}

Rgba to_rgba(const Image& img, uint32_t level) {
    Rgba out;
    out.width = img.width >> level;
    out.height = img.height >> level;
    const size_t n = size_t(out.width) * out.height;
    out.pixels.resize(n * 4);
    const auto& px = img.levels.at(level);
    const auto& pal = img.palette;
    uint8_t* o = out.pixels.data();
    auto from_pal = [&](uint8_t ix, uint8_t a, uint8_t* d) {
        size_t p = size_t(ix) * 4;
        if (p + 3 > pal.size()) { d[0] = d[1] = d[2] = 0; d[3] = a; return; }
        d[0] = pal[p + 2]; d[1] = pal[p + 1]; d[2] = pal[p]; d[3] = a;  // palette is B G R x
    };
    switch (Format(img.format)) {
        case Format::P8:
            for (size_t i = 0; i < n; ++i) from_pal(px[i], 255, o + 4 * i);
            break;
        case Format::AP88:  // byte 0 index, byte 1 alpha
            for (size_t i = 0; i < n; ++i) from_pal(px[2 * i], px[2 * i + 1], o + 4 * i);
            break;
        case Format::RGB888:  // R G B
            for (size_t i = 0; i < n; ++i) {
                o[4 * i] = px[3 * i]; o[4 * i + 1] = px[3 * i + 1]; o[4 * i + 2] = px[3 * i + 2];
                o[4 * i + 3] = 255;
            }
            break;
        case Format::ARGB8888:  // little-endian 0xAARRGGBB: B G R A
            for (size_t i = 0; i < n; ++i) {
                o[4 * i] = px[4 * i + 2]; o[4 * i + 1] = px[4 * i + 1]; o[4 * i + 2] = px[4 * i];
                o[4 * i + 3] = px[4 * i + 3];
            }
            break;
        default:
            throw FormatError("gti: decoding GT_FMT " + std::to_string(img.format) + " not implemented");
    }
    return out;
}

uint32_t checksum(const File& f) {
    static const auto table = make_crc_table();
    const Image* src = pick(f);
    if (!src) return 0;
    uint32_t c = 0xFFFFFFFFu;
    for (uint32_t lv = 0; lv < src->mip_levels; ++lv) {
        Rgba rgba = to_rgba(*src, lv);
        for (size_t i = 0; i < rgba.pixels.size(); i += 4) {
            const uint8_t bgra[4] = {rgba.pixels[i + 2], rgba.pixels[i + 1], rgba.pixels[i],
                                     src->has_alpha() ? rgba.pixels[i + 3] : uint8_t(0)};
            for (uint8_t b : bgra) c = (c >> 8) ^ table[(c ^ b) & 0xFF];
        }
    }
    return ~c;
}

}  // namespace pux::gti
