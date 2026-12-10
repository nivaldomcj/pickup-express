#include "formats/exe_icon.h"

#include <algorithm>
#include <cstring>

namespace pux {
namespace {

// Little-endian reads, bounds-checked: a read past the end gives 0 and marks
// the view bad (the data is the player's file, never trusted).
struct View {
    const std::vector<uint8_t>& d;
    bool bad = false;
    uint32_t u8(size_t o) { return o < d.size() ? d[o] : (bad = true, 0); }
    uint32_t u16(size_t o) { return u8(o) | u8(o + 1) << 8; }
    uint32_t u32(size_t o) { return u16(o) | u16(o + 2) << 16; }
};

constexpr uint32_t kRtIcon = 3, kRtGroupIcon = 14;

struct Pe {
    View v;
    size_t res = 0;  // file offset of the resource directory
    uint32_t res_rva = 0;
    std::vector<uint32_t> sec;  // va, vsize, raw offset, raw size per section

    explicit Pe(const std::vector<uint8_t>& d) : v{d} {
        if (v.u16(0) != 0x5a4d) return;  // MZ
        const uint32_t pe = v.u32(0x3c);
        if (v.u32(pe) != 0x4550) return;  // PE\0\0
        const uint32_t nsec = v.u16(pe + 6), optsz = v.u16(pe + 20), opt = pe + 24;
        const uint32_t magic = v.u16(opt);
        const uint32_t dirs = magic == 0x20b ? opt + 112 : opt + 96;  // PE32+ or PE32
        if (v.u32(dirs - 4) <= 2) return;                             // NumberOfRvaAndSizes: no resource entry
        res_rva = v.u32(dirs + 2 * 8);
        for (uint32_t i = 0; i < nsec && i < 96; ++i) {
            const size_t s = opt + optsz + 40 * size_t(i);
            sec.insert(sec.end(), {v.u32(s + 12), v.u32(s + 8), v.u32(s + 20), v.u32(s + 16)});
        }
        if (v.bad || !res_rva) return;
        res = offset(res_rva);
    }
    size_t offset(uint32_t rva) {
        for (size_t i = 0; i + 3 < sec.size(); i += 4) {
            const uint32_t va = sec[i], size = std::max(sec[i + 1], sec[i + 3]);
            if (rva >= va && rva - va < size) return size_t(sec[i + 2]) + (rva - va);
        }
        return 0;
    }
    // The first entry of a resource directory (at `dir`, relative to the
    // resource section) with the numeric id `id`, or any when id is 0: its
    // offset field (a subdirectory with the top bit, else a data entry).
    bool find(uint32_t dir, uint32_t id, uint32_t& out) {
        const size_t o = res + dir;
        const uint32_t n = v.u16(o + 12) + v.u16(o + 14);
        for (uint32_t k = 0; k < n && k < 4096; ++k) {
            const uint32_t name = v.u32(o + 16 + 8 * size_t(k)), ptr = v.u32(o + 20 + 8 * size_t(k));
            if (v.bad) return false;
            if (id == 0 || (!(name & 0x80000000u) && name == id)) {
                out = ptr;
                return true;
            }
        }
        return false;
    }
    // The bytes of resource type/id (its first language).
    bool data(uint32_t type, uint32_t id, size_t& at, size_t& size) {
        uint32_t a, b, c;
        if (!res || !find(0, type, a) || !(a & 0x80000000u)) return false;
        if (!find(a & 0x7fffffff, id, b) || !(b & 0x80000000u)) return false;
        if (!find(b & 0x7fffffff, 0, c) || (c & 0x80000000u)) return false;
        const uint32_t rva = v.u32(res + c), n = v.u32(res + c + 4);
        at = offset(rva), size = n;
        return !v.bad && at && at + size_t(n) <= v.d.size();
    }
};

// One DIB icon image (BITMAPINFOHEADER, the XOR bitmap, the AND mask).
bool dib(const uint8_t* p, size_t n, IconImage& out) {
    const std::vector<uint8_t> d(p, p + n);
    View v{d};
    const uint32_t hdr = v.u32(0);
    const int32_t w = int32_t(v.u32(4)), h2 = int32_t(v.u32(8));
    const uint32_t bpp = v.u16(14), comp = v.u32(16), used = v.u32(32);
    if (v.bad || hdr < 40 || w <= 0 || w > 1024 || h2 <= 0 || h2 / 2 > 1024 || comp != 0) return false;
    if (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 24 && bpp != 32) return false;
    const int h = h2 / 2;
    const size_t colours = bpp <= 8 ? (used && used < (1u << bpp) ? used : 1u << bpp) : 0;
    const size_t pal = hdr, bits = pal + 4 * colours;
    const size_t xstride = (size_t(w) * bpp + 31) / 32 * 4, astride = (size_t(w) + 31) / 32 * 4;
    const size_t mask = bits + xstride * size_t(h);
    if (mask + astride * size_t(h) > n) return false;
    out.w = w, out.h = h;
    out.rgba.assign(size_t(w) * size_t(h) * 4, 0);
    bool any_alpha = false;
    for (int y = 0; y < h; ++y) {
        const uint8_t* row = p + bits + xstride * size_t(h - 1 - y);  // bottom-up
        const uint8_t* arow = p + mask + astride * size_t(h - 1 - y);
        for (int x = 0; x < w; ++x) {
            uint8_t* o = &out.rgba[(size_t(y) * size_t(w) + size_t(x)) * 4];
            uint32_t b = 0, g = 0, r = 0, a = 255;
            if (bpp <= 8) {
                const size_t bit = size_t(x) * bpp;
                const uint32_t i = (row[bit / 8] >> (8 - bpp - bit % 8)) & ((1u << bpp) - 1);
                if (i < colours) b = p[pal + 4 * i], g = p[pal + 4 * i + 1], r = p[pal + 4 * i + 2];
            } else {
                const uint8_t* q = row + size_t(x) * (bpp / 8);
                b = q[0], g = q[1], r = q[2];
                if (bpp == 32) a = q[3], any_alpha |= a != 0;
            }
            if (bpp < 32 && (arow[x / 8] >> (7 - x % 8) & 1)) a = 0;  // the AND mask: transparent
            o[0] = uint8_t(r), o[1] = uint8_t(g), o[2] = uint8_t(b), o[3] = uint8_t(a);
        }
    }
    if (bpp == 32 && !any_alpha)  // an old 32-bit icon without alpha: the mask decides
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                out.rgba[(size_t(y) * size_t(w) + size_t(x)) * 4 + 3] =
                    (p[mask + astride * size_t(h - 1 - y) + size_t(x) / 8] >> (7 - x % 8) & 1) ? 0 : 255;
    return true;
}

uint32_t crc32(const uint8_t* p, size_t n, uint32_t c = 0) {
    c = ~c;
    for (size_t i = 0; i < n; ++i) {
        c ^= p[i];
        for (int k = 0; k < 8; ++k) c = c >> 1 ^ (0xedb88320u & (0u - (c & 1)));
    }
    return ~c;
}

void be32(std::vector<uint8_t>& o, uint32_t x) {
    for (int s = 24; s >= 0; s -= 8) o.push_back(uint8_t(x >> s));
}

void chunk(std::vector<uint8_t>& png, const char* type, const std::vector<uint8_t>& body) {
    be32(png, uint32_t(body.size()));
    const size_t start = png.size();
    png.insert(png.end(), type, type + 4);
    png.insert(png.end(), body.begin(), body.end());
    be32(png, crc32(&png[start], png.size() - start));
}

}  // namespace

std::vector<IconImage> exe_icons(const std::vector<uint8_t>& pe_bytes) {
    std::vector<IconImage> out;
    Pe pe(pe_bytes);
    size_t at = 0, size = 0;
    if (!pe.data(kRtGroupIcon, 0, at, size) || size < 6) return out;
    const std::vector<uint8_t> group(pe_bytes.begin() + long(at), pe_bytes.begin() + long(at + size));
    View g{group};
    const uint32_t count = g.u16(4);
    for (uint32_t k = 0; k < count && 6 + 14 * size_t(k + 1) <= size; ++k) {
        const uint32_t id = g.u16(6 + 14 * size_t(k) + 12);  // GRPICONDIRENTRY.nID
        size_t ia = 0, in = 0;
        IconImage im;
        if (pe.data(kRtIcon, id, ia, in) && in >= 4 && std::memcmp(&pe_bytes[ia], "\x89PNG", 4) != 0 && dib(&pe_bytes[ia], in, im))
            out.push_back(std::move(im));
    }
    std::stable_sort(out.begin(), out.end(), [](const IconImage& a, const IconImage& b) { return a.w * a.h > b.w * b.h; });
    return out;
}

std::vector<uint8_t> exe_icon_file(const std::vector<uint8_t>& pe_bytes) {
    Pe pe(pe_bytes);
    size_t at = 0, size = 0;
    if (!pe.data(kRtGroupIcon, 0, at, size) || size < 6) return {};
    const std::vector<uint8_t> group(pe_bytes.begin() + long(at), pe_bytes.begin() + long(at + size));
    View g{group};
    // GRPICONDIR (6 bytes) + 14-byte GRPICONDIRENTRYs (the last field the RT_ICON
    // id) -> ICONDIR + 16-byte ICONDIRENTRYs (the last field the file offset).
    std::vector<std::pair<size_t, size_t>> images;
    std::vector<uint8_t> entries;
    const uint32_t count = g.u16(4);
    for (uint32_t k = 0; k < count && 6 + 14 * size_t(k + 1) <= size; ++k) {
        const size_t e = 6 + 14 * size_t(k);
        size_t ia = 0, in = 0;
        if (!pe.data(kRtIcon, g.u16(e + 12), ia, in)) continue;
        entries.insert(entries.end(), group.begin() + long(e), group.begin() + long(e + 8));  // size, colours, planes, bits
        for (int s = 0; s < 32; s += 8) entries.push_back(uint8_t(in >> s));                   // bytes in the image
        entries.insert(entries.end(), 4, 0);                                                    // offset: below
        images.push_back({ia, in});
    }
    if (images.empty()) return {};
    std::vector<uint8_t> ico = {0, 0, 1, 0, uint8_t(images.size()), uint8_t(images.size() >> 8)};
    size_t offset = 6 + entries.size();
    for (size_t k = 0; k < images.size(); ++k) {
        for (int s = 0; s < 4; ++s) entries[16 * k + 12 + size_t(s)] = uint8_t(offset >> (8 * s));
        offset += images[k].second;
    }
    ico.insert(ico.end(), entries.begin(), entries.end());
    for (const auto& [ia, in] : images) ico.insert(ico.end(), pe_bytes.begin() + long(ia), pe_bytes.begin() + long(ia + in));
    return ico;
}

std::vector<IconImage> ico_icons(const std::vector<uint8_t>& ico) {
    std::vector<IconImage> out;
    View v{ico};
    if (v.u16(0) != 0 || v.u16(2) != 1) return out;  // ICONDIR: reserved, type 1 (icon)
    const uint32_t count = v.u16(4);
    for (uint32_t k = 0; k < count && !v.bad; ++k) {
        const size_t e = 6 + 16 * size_t(k);  // ICONDIRENTRY: the bytes at +8, the offset at +12
        const uint32_t n = v.u32(e + 8), at = v.u32(e + 12);
        IconImage im;
        if (v.bad || n < 4 || size_t(at) + n > ico.size()) continue;
        if (std::memcmp(&ico[at], "\x89PNG", 4) != 0 && dib(&ico[at], n, im)) out.push_back(std::move(im));
    }
    std::stable_sort(out.begin(), out.end(), [](const IconImage& a, const IconImage& b) { return a.w * a.h > b.w * b.h; });
    return out;
}

std::vector<uint8_t> png_of(const IconImage& im) {
    std::vector<uint8_t> raw;  // filter byte 0 (None) per row
    for (int y = 0; y < im.h; ++y) {
        raw.push_back(0);
        raw.insert(raw.end(), im.rgba.begin() + long(size_t(y) * size_t(im.w) * 4), im.rgba.begin() + long(size_t(y + 1) * size_t(im.w) * 4));
    }
    std::vector<uint8_t> z = {0x78, 0x01};  // zlib, deflate, no preset dictionary
    for (size_t o = 0; o < raw.size() || o == 0; o += 65535) {
        const size_t n = std::min<size_t>(65535, raw.size() - o);
        z.push_back(o + n >= raw.size() ? 1 : 0);  // BFINAL, BTYPE 00 (stored)
        z.insert(z.end(), {uint8_t(n), uint8_t(n >> 8), uint8_t(~n), uint8_t(~n >> 8)});
        z.insert(z.end(), raw.begin() + long(o), raw.begin() + long(o + n));
        if (raw.empty()) break;
    }
    uint32_t a = 1, b = 0;  // Adler-32
    for (uint8_t c : raw) a = (a + c) % 65521, b = (b + a) % 65521;
    be32(z, b << 16 | a);
    std::vector<uint8_t> png = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    std::vector<uint8_t> ihdr;
    be32(ihdr, uint32_t(im.w)), be32(ihdr, uint32_t(im.h));
    ihdr.insert(ihdr.end(), {8, 6, 0, 0, 0});  // 8 bits, RGBA, deflate, adaptive filters, no interlace
    chunk(png, "IHDR", ihdr);
    chunk(png, "IDAT", z);
    chunk(png, "IEND", {});
    return png;
}

}  // namespace pux
