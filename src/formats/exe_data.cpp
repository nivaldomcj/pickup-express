#include "formats/exe_data.h"

#include <cctype>
#include <cstring>
#include <system_error>

#include "formats/files.h"
#include "formats/sha256.h"

namespace pux::exe_data {
namespace {

uint32_t rd32(const std::vector<uint8_t>& d, size_t o) {
    return o + 4 <= d.size() ? uint32_t(d[o]) | uint32_t(d[o + 1]) << 8 | uint32_t(d[o + 2]) << 16 | uint32_t(d[o + 3]) << 24 : 0;
}
void wr32(std::vector<uint8_t>& d, uint32_t v) {
    for (int s = 0; s < 32; s += 8) d.push_back(uint8_t(v >> s));
}
std::string lower(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

}  // namespace

const std::vector<Release>& releases() {
    // The windows: src/game/exe.h, src/pue1/game/exe.h, src/pue2/game/exe.h. PUE1
    // and PUE2 have the same sections, so their PE time stamps tell them apart
    // (PUE1's loader took either before 10.6.1; pux-game picks the release by the
    // exe's SHA-256 first, so it never met PUE2's). PT-BR's is not checked: its
    // game code is the one for an exe the port does not know, as before.
    static const std::vector<Release> k = {
        {1, "ptbr", "PickUp Express, Brazilian release (Gugu Games, 2002)",
         "d62ca4f0d9f9c671fa4cd14e65cc665ba6a86658d6614f119d3400652ae6ae61", 0x43b000, 0x44e000, 0x43d000, 0x441000, 0},
        {2, "pue1", "PickUp Express, Swedish (2000)", "7a92d971ef7cdddaf1c7653afee75b397a46b54ce7e42cdd27585f066957403e", 0x43a000,
         0x443000, 0x43c000, 0x440000, 0x38ec94f9},
        {3, "pue2", "PickUp Express 2, English/Swedish (2001)", "5d79f3a4cdf7360d5b2df9555fcf43439ae2ded20a9af6ddf5822db1274dfa3f",
         0x439000, 0x443000, 0x43c000, 0x440000, 0x3bd68527},
    };
    return k;
}

const Release* release_by_id(uint32_t id) {
    for (const Release& r : releases())
        if (r.id == id) return &r;
    return nullptr;
}
const Release* release_by_key(const std::string& key) {
    for (const Release& r : releases())
        if (key == r.key) return &r;
    return nullptr;
}
const Release* release_by_sha256(const std::string& hex) {
    for (const Release& r : releases())
        if (lower(hex) == r.exe_sha256) return &r;
    return nullptr;
}

std::string sha256_hex(const uint8_t* p, size_t n) {
    Sha256 sha;
    sha.add(p, n);
    return sha.hex();
}

bool window_of_exe(const std::vector<uint8_t>& d, const Release& r, std::vector<uint8_t>& window) {
    if (d.size() < 0x400 || d[0] != 'M' || d[1] != 'Z') return false;
    const uint32_t pe = rd32(d, 0x3c);
    if (size_t(pe) + 0x200 > d.size() || rd32(d, pe) != 0x4550 || rd32(d, pe + 0x34) != 0x400000) return false;
    if (r.stamp && rd32(d, pe + 8) != r.stamp) return false;
    const unsigned nsec = d[pe + 6] | d[pe + 7] << 8, opt = d[pe + 20] | d[pe + 21] << 8;
    std::vector<uint8_t> w(r.end - r.first, 0);
    bool rdata = false, data = false;
    for (unsigned i = 0; i < nsec; ++i) {
        const size_t s = size_t(pe) + 24 + opt + 40 * size_t(i);
        if (s + 40 > d.size()) return false;
        const uint32_t vsize = rd32(d, s + 8), va = 0x400000 + rd32(d, s + 12), rsize = rd32(d, s + 16), raw = rd32(d, s + 20);
        const uint32_t n = rsize < vsize ? rsize : vsize;                             // the bytes in the file
        const uint32_t from = va > r.first ? va : r.first, to = va + n < r.end ? va + n : r.end;  // their part of the window
        rdata |= va == r.rdata, data |= va == r.data;
        if (from >= to) continue;
        if (size_t(raw) + n > d.size()) return false;
        std::memcpy(&w[from - r.first], &d[raw + (from - va)], to - from);
    }
    if (!rdata || !data) return false;
    window = std::move(w);
    return true;
}

std::vector<uint8_t> dat_file(const Release& r, const std::string& exe_sha256, const std::vector<uint8_t>& window) {
    std::vector<uint8_t> f(kMagic, kMagic + 8);
    wr32(f, kVersion), wr32(f, r.id), wr32(f, r.first), wr32(f, r.end);
    const std::string exe = lower(exe_sha256), win = sha256_hex(window.data(), window.size());
    f.insert(f.end(), exe.begin(), exe.end());
    f.insert(f.end(), win.begin(), win.end());
    f.insert(f.end(), window.begin(), window.end());
    return f;
}

bool window_of_dat(const std::vector<uint8_t>& f, const Release*& r, std::vector<uint8_t>& window, std::string& why) {
    r = nullptr;
    if (f.size() < kHeader || std::memcmp(f.data(), kMagic, 8) != 0) return why = "not a pux-exe.dat", false;
    if (rd32(f, 8) != kVersion) return why = "a pux-exe.dat of another format version (" + std::to_string(rd32(f, 8)) + ")", false;
    const Release* k = release_by_id(rd32(f, 12));
    if (!k) return why = "a pux-exe.dat of a release this build does not know", false;
    if (rd32(f, 16) != k->first || rd32(f, 20) != k->end) return why = "its window is not " + std::string(k->name) + "'s", false;
    if (std::string(reinterpret_cast<const char*>(&f[24]), 64) != k->exe_sha256) return why = "not from " + std::string(k->name) + "'s exe", false;
    if (f.size() != kHeader + (k->end - k->first)) return why = "cut short or too long", false;
    const std::string want(reinterpret_cast<const char*>(&f[88]), 64);
    if (sha256_hex(&f[kHeader], f.size() - kHeader) != want) return why = "damaged (its SHA-256 differs)", false;
    window.assign(f.begin() + long(kHeader), f.end());
    r = k;
    return true;
}

std::filesystem::path exe_in(const std::filesystem::path& dir) {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::path pue2;
    for (const fs::directory_entry& e : fs::directory_iterator(dir, ec)) {
        const std::string name = lower(e.path().filename().string());
        if (name == "pickup.exe" && e.is_regular_file(ec)) return e.path();
        if (name == "pickup2.exe" && e.is_regular_file(ec)) pue2 = e.path();
    }
    if (!pue2.empty()) return pue2;  // PUE2's (10.5.4), when the folder has no Pickup.exe
    return dir / "Pickup.exe";       // missing: the name the message gives
}

Source read(const std::filesystem::path& at) {
    namespace fs = std::filesystem;
    std::error_code ec;
    Source s;
    if (fs::is_directory(at, ec)) {
        const fs::path dat = at / kFileName;
        s.path = fs::is_regular_file(dat, ec) ? dat : exe_in(at);
    } else {
        s.path = at;
    }
    try {
        s.bytes = read_file(s.path);
        s.found = true;
    } catch (...) {
        return s;
    }
    s.dat = s.bytes.size() >= 8 && std::memcmp(s.bytes.data(), kMagic, 8) == 0;
    return s;
}

const Release* release_of(const Source& s) {
    if (!s.found) return nullptr;
    if (s.dat) return s.bytes.size() >= kHeader ? release_by_id(rd32(s.bytes, 12)) : nullptr;
    return release_by_sha256(sha256_hex(s.bytes.data(), s.bytes.size()));
}

bool window(const Source& s, const Release& r, std::vector<uint8_t>& out, std::string& why) {
    if (!s.found) return why = "missing", false;
    if (s.dat) {
        const Release* k = nullptr;
        if (!window_of_dat(s.bytes, k, out, why)) return false;
        if (k != &r) return why = "the data of " + std::string(k->name) + ", not " + r.name, false;
        return true;
    }
    if (!window_of_exe(s.bytes, r, out)) return why = "not " + std::string(r.name) + "'s exe", false;
    return true;
}

}  // namespace pux::exe_data
