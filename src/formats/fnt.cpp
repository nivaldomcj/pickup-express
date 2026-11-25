#include "formats/fnt.h"

#include <cmath>
#include <cstdlib>
#include <sstream>

namespace pux::fnt {
namespace {

bool iequals(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        char x = a[i], y = b[i];
        if (x >= 'A' && x <= 'Z') x = char(x - 'A' + 'a');
        if (y >= 'A' && y <= 'Z') y = char(y - 'A' + 'a');
        if (x != y) return false;
    }
    return true;
}

}  // namespace

size_t Font::count() const {
    size_t n = 0;
    for (const auto& g : glyphs) n += g.has_value();
    return n;
}

Font parse(std::span<const uint8_t> data) {
    Font f;
    // split into lines at CR, LF or NUL (a CRLF pair counts once)
    std::vector<std::string> lines;
    std::string cur;
    for (size_t i = 0; i < data.size(); ++i) {
        const char c = char(data[i]);
        if (c == '\r' || c == '\n' || c == '\0') {
            lines.push_back(cur);
            cur.clear();
            if (i + 1 < data.size() && (data[i + 1] == '\n' || data[i + 1] == '\r')) ++i;
        } else {
            cur += c;
        }
    }
    lines.push_back(cur);

    size_t i = 0;
    while (i < lines.size() && !iequals(lines[i], "[Font]")) ++i;
    for (++i; i < lines.size(); ++i) {
        const std::string& line = lines[i];
        if (line.size() < 4) continue;
        if (line.front() == '[' && line.back() == ']') break;
        // key: up to the first '=' or ' ' outside quotes
        bool quoted = false;
        size_t k = 0;
        while (k < line.size() && (quoted || (line[k] != '=' && line[k] != ' '))) {
            if (line[k] == '\'') quoted = !quoted;
            ++k;
        }
        if (k == line.size()) continue;
        const std::string key = line.substr(0, k);
        size_t p = k;
        if (line[p] == ' ') {
            while (p < line.size() && line[p] == ' ') ++p;
            if (p == line.size() || line[p] != '=') continue;
        }
        ++p;  // skip '='
        std::istringstream rest(line.substr(p));
        std::vector<std::string> values;
        for (std::string v; rest >> v;) values.push_back(v);

        if (iequals(key, "HSpace") && values.size() == 1) {
            f.hspace = std::atoi(values[0].c_str());
        } else if (key.size() == 3 && key[0] == '\'' && key[2] == '\'' && values.size() == 5) {
            auto& slot = f.glyphs[static_cast<unsigned char>(key[1])];
            if (!slot)  // first definition wins
                slot = Glyph{std::atoi(values[0].c_str()), std::atoi(values[1].c_str()),
                             std::atoi(values[2].c_str()), std::atoi(values[3].c_str()), values[4]};
        }
    }
    return f;
}

std::vector<Quad> layout(const Font& f, std::string_view text, float x, float y, float scale, uint32_t colour,
                         bool subpixel) {
    static const uint32_t kColours[7] = {0xFFFF0000, 0xFF00FF00, 0xFF0000FF, 0xFFFFFF00,
                                         0xFFFF00FF, 0xFF00FFFF, 0xFFFFFFFF};
    auto line_height = [&](size_t from) {
        int h = 0;
        for (size_t i = from; i < text.size() && text[i] != '\n'; ++i)
            if (const auto& g = f.glyphs[static_cast<unsigned char>(text[i])]) h = std::max(h, g->h);
        return float(h + 1) * scale;
    };
    auto snap = [&](float v) { return subpixel ? v : std::floor(v); };
    std::vector<Quad> out;
    float pen = 0;
    float line_y = snap(y);
    float lh = line_height(0);
    for (size_t i = 0; i < text.size(); ++i) {
        const auto c = static_cast<unsigned char>(text[i]);
        if (c >= 1 && c <= 7) { colour = kColours[c - 1]; continue; }
        if (c == '\n') {
            pen = 0;
            line_y = snap(line_y + lh);
            lh = line_height(i + 1);
            continue;
        }
        const float px = snap(x) + pen;
        if (const auto& g = f.glyphs[c]) {
            out.push_back({px, line_y, float(g->w) * scale, float(g->h) * scale, &*g, colour});
            pen += float(g->w + f.hspace) * scale;
        } else {
            out.push_back({px, line_y, 4 * scale, 4 * scale, nullptr, colour});
            pen += float(4 + f.hspace) * scale;
        }
    }
    return out;
}

}  // namespace pux::fnt
