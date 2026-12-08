#include "formats/files.h"

#include <fstream>
#include <sstream>

#include "formats/reader.h"

namespace pux {
namespace fs = std::filesystem;

std::vector<uint8_t> read_file(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    if (!f) throw FormatError("cannot open " + p.string());
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return data;
}

namespace {

// Base letter of a Latin-1 code point 0xC0..0xFF (0 = drop).
char latin1_base(unsigned c) {
    static const char* map =
        "AAAAAAACEEEEIIII"   // C0-CF
        "DNOOOOO*OUUUUYTs"   // D0-DF
        "aaaaaaaceeeeiiii"   // E0-EF
        "dnooooo/ouuuuyty";  // F0-FF
    return (c >= 0xC0 && c <= 0xFF) ? map[c - 0xC0] : 0;
}

char lower(char c) { return (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c; }

}  // namespace

std::string name_key_latin1(const std::string& s) {
    std::string out;
    for (unsigned char c : s) {
        if (c < 0x80) out += lower(char(c));
        else if (char b = latin1_base(c)) out += lower(b);
    }
    return out;
}

std::string name_key_utf8(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = s[i];
        if (c < 0x80) { out += lower(char(c)); ++i; continue; }
        unsigned cp = 0;
        size_t n = (c >= 0xF0) ? 4 : (c >= 0xE0) ? 3 : (c >= 0xC0) ? 2 : 1;
        cp = (n == 2) ? (c & 0x1F) : (n == 3) ? (c & 0x0F) : (n == 4) ? (c & 0x07) : 0;
        for (size_t k = 1; k < n && i + k < s.size(); ++k) cp = (cp << 6) | (s[i + k] & 0x3F);
        i += n;
        if (cp >= 0x300 && cp <= 0x36F) continue;  // combining mark (NFD accent): drop
        if (char b = latin1_base(cp)) out += lower(b);
    }
    return out;
}

std::optional<fs::path> find_in_dir(const fs::path& dir, const std::string& name_latin1) {
    std::error_code ec;
    if (!fs::is_directory(dir, ec)) return std::nullopt;
    const std::string want = name_key_latin1(name_latin1);
    for (const auto& e : fs::directory_iterator(dir, ec)) {
        const std::u8string n = e.path().filename().u8string();  // UTF-8 on every platform
        if (name_key_utf8(std::string(n.begin(), n.end())) == want) return e.path();
    }
    return std::nullopt;
}

fs::path path_latin1(const std::string& s) {
    std::u8string u;
    u.reserve(s.size());
    for (const unsigned char c : s) {
        if (c < 0x80) {
            u += static_cast<char8_t>(c);
        } else {
            u += static_cast<char8_t>(0xc0 | (c >> 6));
            u += static_cast<char8_t>(0x80 | (c & 0x3f));
        }
    }
    return fs::path(u);
}

std::optional<fs::path> find_path(const fs::path& root, const std::string& rel) {
    fs::path cur = root;
    std::stringstream ss(rel);
    std::string part;
    while (std::getline(ss, part, '/')) {
        if (part.empty()) continue;
        auto next = find_in_dir(cur, part);
        if (!next) return std::nullopt;
        cur = *next;
    }
    return cur;
}

}  // namespace pux
