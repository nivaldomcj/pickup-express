// On-screen text with the game's own bitmap font (Fonts\font150.fnt), laid
// out like GtFont::Print and drawn as alpha-blended textured quads.
#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>

#include "formats/fnt.h"

namespace viewer {

class Hud {
public:
    // disc_root: the extracted disc; font: e.g. "font150". Throws if missing.
    Hud(const std::filesystem::path& disc_root, const std::string& font);
    ~Hud();
    Hud(const Hud&) = delete;
    Hud& operator=(const Hud&) = delete;

    // Latin-1 text at (x, y) in window pixels (y down); scale like GtFont::Scale.
    void draw(const std::string& latin1, float x, float y, float scale, int view_w, int view_h);

private:
    struct Tex {
        uint32_t gl = 0;
        int w = 0, h = 0;
    };
    pux::fnt::Font font_;
    std::map<std::string, Tex> textures_;
    uint32_t program_ = 0, vao_ = 0, vbo_ = 0, white_ = 0;
    int u_screen_ = -1, u_tex_ = -1;
};

// UTF-8 to Latin-1 (characters outside Latin-1 become '?').
std::string to_latin1(const std::string& utf8);

}  // namespace viewer
