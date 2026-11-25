// Parses every .gti and .ccf under a directory (the player's extracted disc)
// and checks CRC0 and texture lookups, like tools/gti.py verify and
// tools/ccf.py verify, and every .fnt's glyphs against its textures. Exit code 1 on any failure.
//
// usage: pux-formats-check <disc-dir>
#include <cstdio>
#include <filesystem>
#include <map>
#include <string>

#include "formats/ccf.h"
#include "formats/files.h"
#include "formats/fnt.h"
#include "formats/gti.h"
#include "formats/reader.h"

namespace fs = std::filesystem;

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s <disc-dir>\n", argv[0]);
        return 2;
    }
    const fs::path root = argv[1];
    size_t gti_ok = 0, gti_bad = 0, crc_ok = 0, crc_bad = 0, crc_none = 0;
    size_t ccf_ok = 0, ccf_bad = 0, tex_total = 0, tex_missing = 0;
    std::map<std::string, size_t> totals;

    std::vector<fs::path> ccfs, fnts;
    size_t fnt_ok = 0, fnt_bad = 0;
    for (const auto& e : fs::recursive_directory_iterator(root)) {
        if (!e.is_regular_file()) continue;
        std::string ext = pux::name_key_utf8(e.path().extension().string());
        try {
            if (ext == ".gti") {
                auto data = pux::read_file(e.path());
                auto f = pux::gti::parse(data, e.path().string().c_str());
                ++gti_ok;
                if (!f.crc) ++crc_none;
                else if (pux::gti::checksum(f) == *f.crc) ++crc_ok;
                else { ++crc_bad; std::printf("CRC0 mismatch: %s\n", e.path().string().c_str()); }
            } else if (ext == ".ccf") {
                ccfs.push_back(e.path());
            } else if (ext == ".fnt") {
                fnts.push_back(e.path());
            }
        } catch (const pux::FormatError& err) {
            ++gti_bad;
            std::printf("ERROR %s\n", err.what());
        }
    }
    for (const auto& p : ccfs) {
        try {
            auto data = pux::read_file(p);
            auto s = pux::ccf::parse(data, p.filename().string());
            ++ccf_ok;
            totals["rooms"] += s.rooms.size();
            totals["materials"] += s.materials.size();
            totals["meshes"] += s.meshes.size();
            totals["objects"] += s.objects.size();
            totals["nulls"] += s.nulls.size();
            totals["lights"] += s.lights.size();
            totals["vertices"] += s.stats.vertices;
            totals["triangles"] += s.stats.triangles;
            totals["bsp nodes"] += s.stats.bsp_nodes;
            // texture search like the game (docs/formats/ccf.md#textures)
            for (const auto& m : s.materials) {
                if (!m.texture) continue;
                ++tex_total;
                const std::string file = *m.texture + ".gti";
                bool found = pux::find_in_dir(p.parent_path(), file) ||
                             [&] { auto d = pux::find_in_dir(p.parent_path(), "Textures");
                                   return d && pux::find_in_dir(*d, file); }() ||
                             [&] { auto d = pux::find_path(root, "General/Textures");
                                   return d && pux::find_in_dir(*d, file); }() ||
                             [&] { auto d = pux::find_in_dir(root, "Posters");
                                   return d && pux::find_in_dir(*d, file); }();
                if (!found) {
                    ++tex_missing;
                    std::printf("texture not found: %s (%s)\n", m.texture->c_str(), p.string().c_str());
                }
            }
        } catch (const pux::FormatError& err) {
            ++ccf_bad;
            std::printf("ERROR %s\n", err.what());
        }
    }
    // fonts: every glyph's texture must exist next to the .fnt and hold the glyph rectangle
    for (const auto& p : fnts) {
        const auto font = pux::fnt::parse(pux::read_file(p));
        bool ok = font.count() > 0;
        std::map<std::string, std::pair<uint32_t, uint32_t>> sizes;
        for (const auto& g : font.glyphs) {
            if (!g) continue;
            if (!sizes.count(g->texture)) {
                auto tf = pux::find_in_dir(p.parent_path(), g->texture + ".gti");
                std::pair<uint32_t, uint32_t> wh{0, 0};
                if (tf) {
                    auto gf = pux::gti::parse(pux::read_file(*tf), tf->string().c_str());
                    if (auto* im = pux::gti::pick(gf)) wh = {im->width, im->height};
                }
                sizes[g->texture] = wh;
            }
            const auto [w, h] = sizes[g->texture];
            if (g->x < 0 || g->y < 0 || uint32_t(g->x + g->w) > w || uint32_t(g->y + g->h) > h) ok = false;
        }
        if (ok) ++fnt_ok;
        else { ++fnt_bad; std::printf("font problem: %s\n", p.string().c_str()); }
        totals["glyphs"] += font.count();
    }
    std::printf("fnt: %zu ok, %zu failed\n", fnt_ok, fnt_bad);
    std::printf("gti: %zu ok, %zu failed; CRC0 %zu match, %zu mismatch, %zu absent\n", gti_ok, gti_bad,
                crc_ok, crc_bad, crc_none);
    std::printf("ccf: %zu ok, %zu failed; textures %zu, missing %zu\n", ccf_ok, ccf_bad, tex_total,
                tex_missing);
    for (const auto& [k, v] : totals) std::printf("  %s: %zu\n", k.c_str(), v);
    return (gti_bad || ccf_bad || tex_missing || fnt_bad) ? 1 : 0;
}
