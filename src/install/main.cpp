// pux-install <the player's copy> <game folder> (milestone 8.2): the game
// folder pux-game reads, made from the player's own copy of the game. The
// install script (install.sh, install.ps1) builds our programs and runs this.
//
// The copy may be:
//   - a folder: the disc's tree (a mounted CD, an extracted image) or an
//     installed copy, with Pickup.exe in it;
//   - a disc image: .cue (with its .bin or other files), CloneCD .ccd (its .img
//     beside it), or .iso (the data track alone); or a folder holding one image.
// What goes into the game folder: every file of the copy except what only
// Windows used (DirectX's installer, the setup, the DLLs: the renderer and the
// engine are ours), Pickup.exe included as a data file (its strings and
// tables, src/game/exe.h). From an image with audio tracks, the CD music as
// Music/TrackNN.wav (16-bit stereo 44,100 Hz, the disc's samples unchanged),
// the spans of tools/cdtracks.py (docs/game/cd-music.md, "Track spans"). Only the
// PT-BR disc is supported for now: its Pickup.exe is checked by its SHA-256.
//
// The image readers are the C++ counterparts of tools/cdtracks.py and
// tools/bin2iso.py, so the install needs no Python.
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "formats/exe_icon.h"
#include "formats/files.h"
#include "version/version.h"

namespace fs = std::filesystem;

namespace {

using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;
using Bytes = std::vector<u8>;

fs::path g_made;  // the game folder, once made: removed again on a failure

[[noreturn]] void fail(const std::string& what) {
    std::fflush(stdout);
    std::fprintf(stderr, "pux-install: %s\n", what.c_str());
    if (!g_made.empty()) {
        std::error_code ec;
        fs::remove_all(g_made, ec);
    }
    std::exit(1);
}

std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return s;
}
// Paths as UTF-8 text and back (Windows keeps them in UTF-16).
std::string text(const fs::path& p) {
    const std::u8string s = p.u8string();
    return std::string(s.begin(), s.end());
}
fs::path path_of(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }

// ---- SHA-256 (FIPS 180-4), to know the disc ----

struct Sha256 {
    u32 h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    u8 block[64];
    size_t used = 0;
    u64 total = 0;
    static u32 rotr(u32 x, int n) { return x >> n | x << (32 - n); }
    void compress(const u8* p) {
        static const u32 k[64] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
            0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
            0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
            0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
            0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
            0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
        u32 w[64];
        for (int i = 0; i < 16; ++i) w[i] = u32(p[4 * i]) << 24 | u32(p[4 * i + 1]) << 16 | u32(p[4 * i + 2]) << 8 | p[4 * i + 3];
        for (int i = 16; i < 64; ++i) {
            const u32 s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const u32 s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        u32 a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            const u32 t1 = hh + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
            const u32 t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            hh = g, g = f, f = e, e = d + t1, d = c, c = b, b = a, a = t1 + t2;
        }
        h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e, h[5] += f, h[6] += g, h[7] += hh;
    }
    void add(const u8* p, size_t n) {
        total += n;
        while (n) {
            const size_t m = std::min(n, 64 - used);
            std::memcpy(block + used, p, m);
            used += m, p += m, n -= m;
            if (used == 64) compress(block), used = 0;
        }
    }
    std::string hex() {
        const u64 bits = total * 8;
        const u8 one = 0x80, zero = 0;
        add(&one, 1);
        while (used != 56) add(&zero, 1);
        u8 len[8];
        for (int i = 0; i < 8; ++i) len[i] = u8(bits >> (56 - 8 * i));
        add(len, 8);
        char out[65];
        for (int i = 0; i < 8; ++i) std::snprintf(out + 8 * i, 9, "%08x", h[i]);
        return out;
    }
};

// The Pickup.exe builds the port reads (docs/original/archives.md).
struct Version {
    const char* sha256;
    const char* name;
    bool supported;
};
const Version kVersions[] = {
    {"d62ca4f0d9f9c671fa4cd14e65cc665ba6a86658d6614f119d3400652ae6ae61", "PickUp Express, Brazilian release (Gugu Games, 2002)", true},
    {"7a92d971ef7cdddaf1c7653afee75b397a46b54ce7e42cdd27585f066957403e", "PickUp Express, Swedish (2000)", false},
    {"5d79f3a4cdf7360d5b2df9555fcf43439ae2ded20a9af6ddf5822db1274dfa3f", "PickUp Express 2, English/Swedish (2001)", false},
};

// ---- a disc image: sectors from files (tools/cdtracks.py's model) ----

constexpr u32 kSector = 2352;  // an audio or raw sector

struct Source {
    std::string path;
    std::unique_ptr<std::ifstream> file;
    u64 size = 0, data = 0;  // a WAVE file's PCM: its bytes and where they start
    bool big_endian = false;
    void read(u64 offset, u8* out, u32 n) {
        file->seekg(std::streamoff(data + offset));
        file->read(reinterpret_cast<char*>(out), n);
        if (u32(file->gcount()) != n) fail(path + ": ends early");
        if (big_endian)
            for (u32 i = 0; i + 1 < n; i += 2) std::swap(out[i], out[i + 1]);
    }
};

struct Segment {
    u32 start, count;  // disc sectors
    Source* source;    // null: silence
    u64 byte;          // where its first sector is in the source
    u32 size;          // the source's sector size
};
struct Track {
    u32 n;
    bool audio;
    u32 start;  // INDEX 01
};
struct Image {
    std::vector<std::unique_ptr<Source>> sources;
    std::vector<Segment> segments;
    std::vector<Track> tracks;
    u32 end = 0;  // the disc's sectors

    Source* open(const fs::path& p, const std::string& kind) {
        auto s = std::make_unique<Source>();
        s->path = text(p);
        s->file = std::make_unique<std::ifstream>(p, std::ios::binary);
        if (!*s->file) fail(s->path + ": cannot be read");
        s->file->seekg(0, std::ios::end);
        s->size = u64(s->file->tellg());
        s->big_endian = kind == "MOTOROLA";
        if (kind == "WAVE") {  // the "data" chunk of a 16-bit stereo 44,100 Hz WAV
            u8 h[12];
            s->read(0, h, 12);
            if (std::memcmp(h, "RIFF", 4) || std::memcmp(h + 8, "WAVE", 4)) fail(s->path + ": not a WAV file");
            u64 at = 12;
            bool fmt_ok = false;
            for (;;) {
                u8 c[8];
                s->read(at, c, 8);
                const u32 len = u32(c[4]) | u32(c[5]) << 8 | u32(c[6]) << 16 | u32(c[7]) << 24;
                if (!std::memcmp(c, "fmt ", 4)) {
                    u8 f[16];
                    s->read(at + 8, f, 16);
                    fmt_ok = f[0] == 1 && f[2] == 2 && (f[4] | f[5] << 8 | f[6] << 16) == 44100 && f[14] == 16;
                } else if (!std::memcmp(c, "data", 4)) {
                    if (!fmt_ok) fail(s->path + ": not 16-bit stereo 44,100 Hz");
                    s->data = at + 8;
                    s->size = len;
                    break;
                }
                at += 8 + len + (len & 1);
            }
        }
        sources.push_back(std::move(s));
        return sources.back().get();
    }

    // Sector `lba` of the disc as stored (size bytes).
    std::optional<std::pair<Bytes, u32>> raw(u32 lba) {
        for (const Segment& g : segments) {
            if (lba < g.start || lba >= g.start + g.count) continue;
            Bytes b(g.size, 0);
            if (g.source) g.source->read(g.byte + u64(lba - g.start) * g.size, b.data(), g.size);
            return std::make_pair(std::move(b), g.size);
        }
        return std::nullopt;
    }
    // The 2,048 user bytes of a data sector (Mode 1, or Mode 2 Form 1: XA).
    bool user_data(u32 lba, u8* out) {
        auto r = raw(lba);
        if (!r) return false;
        const auto& [b, size] = *r;
        u32 off = 0;
        if (size == 2352) off = b[15] == 2 ? 24 : 16;
        else if (size == 2336) off = 8;
        else if (size != 2048) return false;
        std::memcpy(out, b.data() + off, 2048);
        return true;
    }
    // Disc sectors start .. start + count as PCM.
    void audio(u32 start, u32 count, std::ofstream& out) {
        Bytes buf;
        for (const Segment& g : segments) {
            const u32 lo = std::max(start, g.start), hi = std::min(start + count, g.start + g.count);
            if (lo >= hi) continue;
            if (g.source && g.size != kSector) fail("an audio track over sectors of another size (a data track?)");
            for (u32 s = lo; s < hi;) {
                const u32 n = std::min<u32>(hi - s, 256);
                buf.assign(size_t(n) * kSector, 0);
                if (g.source) g.source->read(g.byte + u64(s - g.start) * kSector, buf.data(), n * kSector);
                out.write(reinterpret_cast<const char*>(buf.data()), std::streamsize(buf.size()));
                s += n;
            }
        }
    }
};

u32 msf(const std::string& t) {
    unsigned m = 0, s = 0, f = 0;
    if (std::sscanf(t.c_str(), "%u:%u:%u", &m, &s, &f) != 3) fail("a time is not mm:ss:ff: " + t);
    return (m * 60 + s) * 75 + f;
}
std::vector<std::string> words(const std::string& line) {  // "quoted words" kept whole
    std::vector<std::string> w;
    for (size_t i = 0; i < line.size();) {
        while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
        if (i >= line.size()) break;
        std::string t;
        if (line[i] == '"') {
            const size_t e = line.find('"', i + 1);
            t = line.substr(i + 1, e == std::string::npos ? std::string::npos : e - i - 1);
            i = e == std::string::npos ? line.size() : e + 1;
        } else {
            while (i < line.size() && line[i] != ' ' && line[i] != '\t') t += line[i++];
        }
        w.push_back(t);
    }
    return w;
}
u32 sector_size(const std::string& mode) {
    static const std::map<std::string, u32> k = {{"AUDIO", 2352},      {"CDG", 2448},        {"MODE1/2048", 2048}, {"MODE1/2352", 2352},
                                                 {"MODE2/2336", 2336}, {"MODE2/2352", 2352}, {"CDI/2336", 2336},   {"CDI/2352", 2352}};
    const auto it = k.find(mode);
    if (it == k.end()) fail("track mode " + mode + " not supported");
    return it->second;
}

// A cue sheet (tools/cdtracks.py from_cue).
Image from_cue(const fs::path& path) {
    std::ifstream in(path);
    if (!in) fail(text(path) + ": cannot be read");
    struct T {
        u32 n, size, pregap = 0, postgap = 0;
        bool audio;
        std::map<u32, u32> index;
    };
    std::vector<std::pair<Source*, std::vector<T>>> files;
    Image img;
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto w = words(line);
        if (w.empty()) continue;
        const std::string key = w[0];
        if (key == "FILE" && w.size() >= 3) {
            std::string kind = w[2];
            for (char& c : kind) c = char(std::toupper(static_cast<unsigned char>(c)));
            if (kind != "BINARY" && kind != "MOTOROLA" && kind != "WAVE") fail(text(path) + ": FILE type " + kind + " not supported");
            fs::path f = path.parent_path() / path_of(w[1]);
            if (!fs::exists(f)) {  // names in cue sheets often differ in case
                for (const auto& e : fs::directory_iterator(path.parent_path()))
                    if (lower(text(e.path().filename())) == lower(w[1])) f = e.path();
            }
            files.push_back({img.open(f, kind), {}});
        } else if (key == "TRACK" && w.size() >= 3 && !files.empty()) {
            std::string mode = w[2];
            for (char& c : mode) c = char(std::toupper(static_cast<unsigned char>(c)));
            files.back().second.push_back(T{u32(std::stoul(w[1])), sector_size(mode), 0, 0, mode == "AUDIO", {}});
        } else if (key == "INDEX" && w.size() >= 3 && !files.empty() && !files.back().second.empty()) {
            files.back().second.back().index[u32(std::stoul(w[1]))] = msf(w[2]);
        } else if (key == "PREGAP" && w.size() >= 2 && !files.empty() && !files.back().second.empty()) {
            files.back().second.back().pregap = msf(w[1]);
        } else if (key == "POSTGAP" && w.size() >= 2 && !files.empty() && !files.back().second.empty()) {
            files.back().second.back().postgap = msf(w[1]);
        }
    }
    u32 disc = 0;
    for (auto& [source, ts] : files) {
        u64 byte = 0;
        u32 at = 0, size = ts.empty() ? kSector : ts[0].size;
        auto take = [&](u32 upto) {
            if (upto > at) {
                img.segments.push_back({disc, upto - at, source, byte, size});
                disc += upto - at;
                byte += u64(upto - at) * size;
                at = upto;
            }
        };
        for (const T& t : ts) {
            if (!t.index.count(1)) fail(text(path) + ": track " + std::to_string(t.n) + " has no INDEX 01");
            take(t.index.begin()->second);  // the previous track's sectors
            size = t.size;
            take(t.index.at(1));  // this track's INDEX 00 part
            if (t.pregap) img.segments.push_back({disc, t.pregap, nullptr, 0, kSector}), disc += t.pregap;
            img.tracks.push_back({t.n, t.audio, disc});
        }
        if (source->size > byte) {
            const u32 rest = u32((source->size - byte) / size);
            if (rest) img.segments.push_back({disc, rest, source, byte, size}), disc += rest;
        }
        for (const T& t : ts)
            if (t.postgap) img.segments.push_back({disc, t.postgap, nullptr, 0, kSector}), disc += t.postgap;
    }
    img.end = disc;
    return img;
}

// A CloneCD control file and its .img (tools/cdtracks.py from_ccd).
Image from_ccd(const fs::path& path) {
    fs::path imgp = path;
    imgp.replace_extension(".img");
    if (!fs::exists(imgp)) fail(text(imgp) + ": not found (the CloneCD image beside its .ccd)");
    std::ifstream in(path);
    Image img;
    std::map<std::string, std::string> e;
    std::optional<u32> leadout;
    auto entry = [&] {
        if (!e.count("point") || !e.count("plba")) return;
        const u32 point = u32(std::stoul(e["point"], nullptr, 0));
        const u32 lba = u32(std::stoul(e["plba"]));
        if (point == 0xa2) leadout = lba;
        else if (point >= 1 && point <= 99) img.tracks.push_back({point, !(std::stoul(e.count("control") ? e["control"] : "0", nullptr, 0) & 4), lba});
    };
    bool in_entry = false;
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty() && line[0] == '[') {
            if (in_entry) entry();
            e.clear();
            in_entry = lower(line).rfind("[entry", 0) == 0;
            continue;
        }
        const size_t eq = line.find('=');
        if (in_entry && eq != std::string::npos) e[lower(line.substr(0, eq))] = line.substr(eq + 1);
    }
    if (in_entry) entry();
    if (!leadout || img.tracks.empty()) fail(text(path) + ": no track entries or lead-out in the TOC");
    std::sort(img.tracks.begin(), img.tracks.end(), [](const Track& a, const Track& b) { return a.n < b.n; });
    Source* s = img.open(imgp, "BINARY");
    if (s->size < u64(*leadout) * kSector) fail(text(imgp) + ": smaller than its TOC says");
    img.segments.push_back({0, *leadout, s, 0, kSector});
    img.end = *leadout;
    return img;
}

Image from_iso(const fs::path& path) {
    Image img;
    Source* s = img.open(path, "BINARY");
    img.end = u32(s->size / 2048);
    img.segments.push_back({0, img.end, s, 0, 2048});
    img.tracks.push_back({1, false, 0});
    return img;
}

// ---- ISO 9660 (Joliet names when the disc has them) ----

struct Entry {
    std::string name;
    bool dir;
    u32 lba, size;
};

u32 le32(const u8* p) { return u32(p[0]) | u32(p[1]) << 8 | u32(p[2]) << 16 | u32(p[3]) << 24; }

struct Iso {
    Image& img;
    bool joliet = false;
    u32 root_lba = 0, root_size = 0;

    explicit Iso(Image& i) : img(i) {
        u8 s[2048];
        bool primary = false;
        for (u32 lba = 16; lba < 64; ++lba) {
            if (!img.user_data(lba, s) || std::memcmp(s + 1, "CD001", 5)) fail("the data track has no ISO 9660 file system");
            if (s[0] == 255) break;  // the set's terminator
            const bool j = s[0] == 2 && s[88] == '%' && s[89] == '/' && (s[90] == '@' || s[90] == 'C' || s[90] == 'E');
            if ((s[0] == 1 && !primary && !joliet) || j) {
                root_lba = le32(s + 156 + 2);
                root_size = le32(s + 156 + 10);
                primary = true;
                joliet = joliet || j;
            }
        }
        if (!primary) fail("the data track has no ISO 9660 volume");
    }

    std::vector<Entry> list(u32 lba, u32 size) {
        std::vector<Entry> out;
        u8 s[2048];
        for (u32 done = 0; done < size; done += 2048) {
            if (!img.user_data(lba + done / 2048, s)) fail("a directory past the image's end");
            for (u32 at = 0; at < 2048;) {
                const u8 len = s[at];
                if (!len) break;  // the rest of this sector is unused
                const u8 nlen = s[at + 32];
                const u8* n = s + at + 33;
                if (!(nlen == 1 && (n[0] == 0 || n[0] == 1))) {  // not "." or ".."
                    std::string name;
                    if (joliet) {
                        for (u32 i = 0; i + 1 < nlen; i += 2) {  // UCS-2 big-endian to UTF-8
                            const unsigned c = unsigned(n[i]) << 8 | n[i + 1];
                            if (c < 0x80) name += char(c);
                            else if (c < 0x800) name += char(0xc0 | c >> 6), name += char(0x80 | (c & 0x3f));
                            else name += char(0xe0 | c >> 12), name += char(0x80 | (c >> 6 & 0x3f)), name += char(0x80 | (c & 0x3f));
                        }
                    } else {
                        name.assign(reinterpret_cast<const char*>(n), nlen);
                    }
                    if (const size_t v = name.find(';'); v != std::string::npos) name.resize(v);
                    if (!name.empty() && name.back() == '.') name.pop_back();
                    out.push_back({name, (s[at + 25] & 2) != 0, le32(s + at + 2), le32(s + at + 10)});
                }
                at += len;
            }
        }
        return out;
    }
};

// ---- what goes into the game folder ----

// Only Windows used these: DirectX's installer, the setup, the DLLs (renderer
// plugins, the engine, the C runtime), and the CD's autorun.
bool skipped(const std::string& rel_lower) {
    if (rel_lower.rfind("directx", 0) == 0) return true;  // directx/, directx7/
    if (rel_lower.find('/') != std::string::npos) return false;
    return rel_lower == "setup.exe" || rel_lower == "setup.lst" || rel_lower == "autorun.inf" ||
           (rel_lower.size() > 4 && rel_lower.compare(rel_lower.size() - 4, 4, ".dll") == 0);
}

struct Out {
    fs::path root;
    u64 files = 0, bytes = 0;
    std::optional<std::string> exe_sha;
    void put(const std::string& rel, const std::function<void(std::ofstream&, Sha256*)>& write) {
        const fs::path p = root / path_of(rel);
        fs::create_directories(p.parent_path());
        std::ofstream o(p, std::ios::binary | std::ios::trunc);
        if (!o) fail(text(p) + ": cannot be written");
        Sha256 sha;
        const bool exe = lower(rel) == "pickup.exe";
        write(o, exe ? &sha : nullptr);
        o.close();
        if (!o) fail(text(p) + ": write failed (disk full?)");
        if (exe) exe_sha = sha.hex();
        ++files;
        bytes += fs::file_size(p);
    }
};

void copy_iso(Iso& iso, u32 lba, u32 size, const std::string& prefix, Out& out) {
    for (const Entry& e : iso.list(lba, size)) {
        const std::string rel = prefix + e.name;
        if (skipped(lower(rel))) continue;
        if (e.dir) {
            copy_iso(iso, e.lba, e.size, rel + "/", out);
            continue;
        }
        out.put(rel, [&](std::ofstream& o, Sha256* sha) {
            u8 s[2048];
            for (u32 done = 0; done < e.size; done += 2048) {
                if (!iso.img.user_data(e.lba + done / 2048, s)) fail(rel + ": past the image's end");
                const u32 n = std::min<u32>(2048, e.size - done);
                o.write(reinterpret_cast<const char*>(s), n);
                if (sha) sha->add(s, n);
            }
        });
    }
}

// no_music: without its CD music (a folder made by pux-install has Music/).
void copy_folder(const fs::path& from, Out& out, bool no_music) {
    for (auto it = fs::recursive_directory_iterator(from); it != fs::recursive_directory_iterator(); ++it) {
        const std::string rel = text(fs::relative(it->path(), from));
        std::string rel_slash = rel;
        for (char& c : rel_slash)
            if (c == '\\') c = '/';
        const std::string low = lower(rel_slash);
        if (skipped(low) || (no_music && (low == "music" || low.rfind("music/", 0) == 0))) {
            if (it->is_directory()) it.disable_recursion_pending();
            continue;
        }
        if (!it->is_regular_file()) continue;
        out.put(rel_slash, [&](std::ofstream& o, Sha256* sha) {
            std::ifstream in(it->path(), std::ios::binary);
            std::vector<char> buf(1 << 20);
            while (in) {
                in.read(buf.data(), std::streamsize(buf.size()));
                const auto n = in.gcount();
                o.write(buf.data(), n);
                if (sha) sha->add(reinterpret_cast<const u8*>(buf.data()), size_t(n));
            }
        });
    }
}

void write_wav(Image& img, u32 start, u32 count, const fs::path& p) {
    std::ofstream o(p, std::ios::binary | std::ios::trunc);
    if (!o) fail(text(p) + ": cannot be written");
    const u32 data = count * kSector;
    u8 h[44] = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 2, 0,
                0x44, 0xac, 0, 0, 0x10, 0xb1, 2, 0, 4, 0, 16, 0, 'd', 'a', 't', 'a', 0, 0, 0, 0};  // 44,100 Hz, 176,400 bytes/s
    const u32 riff = 36 + data;
    for (int i = 0; i < 4; ++i) h[4 + i] = u8(riff >> (8 * i)), h[40 + i] = u8(data >> (8 * i));
    o.write(reinterpret_cast<const char*>(h), 44);
    img.audio(start, count, o);
    if (!o) fail(text(p) + ": write failed (disk full?)");
}

std::optional<fs::path> image_in(const fs::path& dir) {  // one .cue / .ccd / .iso in a folder
    std::optional<fs::path> found;
    for (const char* ext : {".cue", ".ccd", ".iso"}) {
        for (const auto& e : fs::directory_iterator(dir))
            if (e.is_regular_file() && lower(text(e.path().extension())) == ext) {
                if (found) fail(text(dir) + ": more than one disc image; give the one to use");
                found = e.path();
            }
        if (found) return found;
    }
    return found;
}
bool has_exe(const fs::path& dir) {
    for (const auto& e : fs::directory_iterator(dir))
        if (lower(text(e.path().filename())) == "pickup.exe") return true;
    return false;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::strcmp(argv[1], "--version") == 0) {
        std::printf("pux-install %s\n", pux::version());
        return 0;
    }
    // --no-music: no CD music in the game folder (the packages that carry the
    // game, build.sh: no music for now, docs/project/improvements.md 10.10).
    const bool no_music = argc == 4 && std::strcmp(argv[1], "--no-music") == 0;
    if (no_music) ++argv, --argc;
    if (argc != 3) {
        std::fprintf(stderr,
                     "usage: pux-install [--no-music] <your copy of the game> <game folder>\n"
                     "       pux-install --version\n"
                     "  your copy: the disc's folder (a mounted CD) or an installed copy, or a disc image\n"
                     "  (.cue with its .bin, CloneCD .ccd with its .img, or .iso), or a folder holding one image\n");
        return 2;
    }
    fs::path from = path_of(argv[1]);
    Out out;
    out.root = path_of(argv[2]);
    if (!fs::exists(from)) fail(text(from) + ": not found");
    if (fs::is_directory(from) && !has_exe(from)) {
        if (auto i = image_in(from)) from = *i;
        else fail(text(from) + ": no Pickup.exe and no disc image (.cue, .ccd, .iso) in it");
    }
    if (fs::exists(out.root) && !fs::is_empty(out.root)) fail(text(out.root) + ": exists and is not empty");
    fs::create_directories(out.root);
    g_made = out.root;

    bool music = false;
    if (fs::is_directory(from)) {
        std::printf("copying the game's files from the folder %s\n", text(from).c_str());
        copy_folder(from, out, no_music);
        music = fs::exists(out.root / "Music");
    } else {
        const std::string ext = lower(text(from.extension()));
        Image img = ext == ".cue" ? from_cue(from) : ext == ".ccd" ? from_ccd(from) : ext == ".iso" ? from_iso(from) : from_iso(from);
        if (ext != ".cue" && ext != ".ccd" && ext != ".iso") std::printf("%s: read as an ISO image\n", text(from).c_str());
        if (img.tracks.empty() || img.tracks[0].audio) fail(text(from) + ": its first track is not the data track");
        std::printf("copying the game's files from the image %s\n", text(from).c_str());
        Iso iso(img);
        copy_iso(iso, iso.root_lba, iso.root_size, "", out);
        for (size_t i = 0; i < img.tracks.size(); ++i) {
            const Track& t = img.tracks[i];
            if (!t.audio || no_music) continue;
            const u32 stop = i + 1 < img.tracks.size() ? img.tracks[i + 1].start : img.end;
            char name[32];
            std::snprintf(name, sizeof name, "Track%02u.wav", t.n);
            fs::create_directories(out.root / "Music");
            write_wav(img, t.start, stop - t.start, out.root / "Music" / name);
            std::printf("  CD music: Music/%s (%u:%02u)\n", name, (stop - t.start) / 4500, (stop - t.start) / 75 % 60);
            music = true;
        }
    }
    if (!out.exe_sha) fail("no Pickup.exe in the copy");
    const Version* v = nullptr;
    for (const Version& k : kVersions)
        if (*out.exe_sha == k.sha256) v = &k;
    if (!v) fail("this Pickup.exe is not one the port knows (SHA-256 " + *out.exe_sha + ")");
    if (!v->supported) fail(std::string(v->name) + ": not supported yet; the port plays the Brazilian release's data");
    // The game's icon for a desktop entry (install.sh's on Linux): from the
    // copy's Pickup.exe, beside the game's files; not needed to play.
    // Also as an .ico (the original images, byte for byte) for a Windows build's
    // own icon resource (install.ps1 links it into pux-game.exe).
    try {
        const std::vector<uint8_t> exe = pux::read_file(out.root / "Pickup.exe");
        const std::vector<pux::IconImage> icons = pux::exe_icons(exe);
        if (!icons.empty()) {
            const std::vector<uint8_t> png = pux::png_of(icons.front());
            std::ofstream(out.root / "pux-icon.png", std::ios::binary).write(reinterpret_cast<const char*>(png.data()), std::streamsize(png.size()));
        }
        const std::vector<uint8_t> ico = pux::exe_icon_file(exe);
        if (!ico.empty()) std::ofstream(out.root / "pux-icon.ico", std::ios::binary).write(reinterpret_cast<const char*>(ico.data()), std::streamsize(ico.size()));
    } catch (const std::exception&) {
    }
    g_made.clear();
    std::printf("%s: %llu files of the game, %.1f MB, in %s\n", v->name, static_cast<unsigned long long>(out.files), double(out.bytes) / 1e6,
                text(out.root).c_str());
    if (no_music)
        std::printf("no CD music (--no-music)\n");
    else if (!music)
        std::printf("no CD music: a folder or an .iso has no audio tracks. For the music, give a .cue/.bin or CloneCD image\n"
                    "of your CD, or put its tracks in %s as Track02.wav ... (docs/game/cd-music.md)\n",
                    text(out.root / "Music").c_str());
    return 0;
}
