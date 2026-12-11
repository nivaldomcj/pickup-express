// pux-install <the player's copy> <game folder> (milestone 8.2): the game
// folder pux-game reads, made from the player's own copy of the game. The
// install script (install.sh, install.ps1) builds our programs and runs this.
//
// The copy may be:
//   - a folder: the disc's tree (a mounted CD, an extracted image) or an
//     installed copy, with Pickup.exe in it (or the pux-exe.dat this program
//     wrote);
//   - a disc image: .cue (with its .bin or other files), CloneCD .ccd (its .img
//     beside it), or .iso (the data track alone); or a folder holding one image.
// What goes into the game folder: every file of the copy except what only
// Windows used (DirectX's installer, the setup, the DLLs: the renderer and the
// engine are ours) and the exe itself (ROADMAP 10.6): in its place pux-exe.dat,
// its strings and tables (formats/exe_data.h, src/game/exe.h), and its icon as
// pux-icon.png and pux-icon.ico. From an image with audio tracks, the CD music as
// Music/TrackNN.wav (16-bit stereo 44,100 Hz, the disc's samples unchanged),
// the spans of tools/cdtracks.py (docs/game/cd-music.md, "Track spans"). The PT-BR
// disc, the Swedish one of 2000 (PUE1, ROADMAP 10.4) and the English/Swedish one of
// 2001 (PUE2, 10.5: Pickup2.exe, a cue sheet with one .bin per track) are supported:
// the exe is checked by its SHA-256, and pux-game runs the matching port.
// A folder made by this program (pux-exe.dat, no exe) is a copy too: its
// pux-exe.dat is checked and copied as it is.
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
#include <atomic>
#include <chrono>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include <FLAC/stream_encoder.h>

#include "formats/exe_data.h"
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
thread_local bool t_worker = false;  // a music encoder's thread: fail() throws, the main thread fails

[[noreturn]] void fail(const std::string& what) {
    if (t_worker) throw std::runtime_error(what);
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

// The exe builds the port reads: formats/exe_data.h (docs/original/archives.md).
namespace xd = pux::exe_data;

// ---- a disc image: sectors from files (tools/cdtracks.py's model) ----

constexpr u32 kSector = 2352;  // an audio or raw sector

struct Source {
    std::string path;
    std::unique_ptr<std::ifstream> file;
    u64 size = 0, data = 0;  // a WAVE file's PCM: its bytes and where they start
    bool big_endian = false;
    std::mutex lock;  // the music's encoders read one image from several threads
    void read(u64 offset, u8* out, u32 n) {
        const std::lock_guard<std::mutex> hold(lock);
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
    // --music-spans: where the samples of sectors start..start+count are, as
    // "music-span <track> file <byte> <bytes> <big-endian 0|1> <file>" lines (a
    // WAVE source's offset is into the file, past its header) and "music-span
    // <track> silence 0 <bytes> 0 -" for a gap; what audio() writes, in order.
    void spans(u32 track, u32 start, u32 count) const {
        for (const Segment& g : segments) {
            const u32 lo = std::max(start, g.start), hi = std::min(start + count, g.start + g.count);
            if (lo >= hi) continue;
            if (g.source && g.size != kSector) fail("an audio track over sectors of another size (a data track?)");
            const unsigned long long bytes = u64(hi - lo) * kSector;
            if (g.source)
                std::printf("music-span %u file %llu %llu %d %s\n", track,
                            static_cast<unsigned long long>(g.source->data + g.byte + u64(lo - g.start) * kSector), bytes,
                            g.source->big_endian ? 1 : 0, g.source->path.c_str());
            else
                std::printf("music-span %u silence 0 %llu 0 -\n", track, bytes);
        }
    }
    // Disc sectors start .. start + count as PCM, handed to `out` in pieces of up
    // to 256 sectors (silence for a gap).
    void audio(u32 start, u32 count, const std::function<void(const u8*, size_t)>& out) {
        Bytes buf;
        for (const Segment& g : segments) {
            const u32 lo = std::max(start, g.start), hi = std::min(start + count, g.start + g.count);
            if (lo >= hi) continue;
            if (g.source && g.size != kSector) fail("an audio track over sectors of another size (a data track?)");
            for (u32 s = lo; s < hi;) {
                const u32 n = std::min<u32>(hi - s, 256);
                buf.assign(size_t(n) * kSector, 0);
                if (g.source) g.source->read(g.byte + u64(s - g.start) * kSector, buf.data(), n * kSector);
                out(buf.data(), buf.size());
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
// plugins, the engine, the C runtime), and the CD's autorun; on PUE2's disc also
// Internet Explorer's and NT4's installers, the setup's language lists and the
// Tele2 dial-up program its quit screen offers.
bool skipped(const std::string& rel_lower) {
    if (rel_lower.rfind("directx", 0) == 0) return true;  // directx/, directx7/
    if (rel_lower.rfind("internet explorer", 0) == 0 || rel_lower.rfind("nt4 service pack", 0) == 0) return true;
    if (rel_lower.find('/') != std::string::npos) return false;
    return rel_lower == "setup.exe" || rel_lower == "setup.lst" || rel_lower == "autorun.inf" || rel_lower == "english.lst" ||
           rel_lower == "swedish.lst" || rel_lower == "tele2.exe" ||
           (rel_lower.size() > 4 && rel_lower.compare(rel_lower.size() - 4, 4, ".dll") == 0);
}

struct Out {
    fs::path root;
    u64 files = 0, bytes = 0;
    std::optional<Bytes> exe, dat;  // the copy's exe and pux-exe.dat: kept, not written as they are
    std::string exe_rel;  // the exe's name as the disc writes it (PT-BR Pickup.exe, PUE1 PickUp.exe, PUE2 Pickup2.exe)
    void put(const std::string& rel, const std::function<void(std::ostream&)>& write) {
        const std::string low = lower(rel);
        if (low == "pickup.exe" || low == "pickup2.exe" || low == xd::kFileName) {
            std::ostringstream o;
            write(o);
            const std::string b = std::move(o).str();
            (low == xd::kFileName ? dat : exe) = Bytes(b.begin(), b.end());
            if (low != xd::kFileName) exe_rel = rel;
            return;
        }
        store(rel, write);
    }
    void write(const std::string& rel, const Bytes& b) {
        store(rel, [&](std::ostream& o) { o.write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size())); });
    }
    void store(const std::string& rel, const std::function<void(std::ostream&)>& write) {
        const fs::path p = root / path_of(rel);
        fs::create_directories(p.parent_path());
        std::error_code ec;
        if (fs::is_regular_file(p, ec)) --files, bytes -= fs::file_size(p);  // written again (an older folder's icons)
        std::ofstream o(p, std::ios::binary | std::ios::trunc);
        if (!o) fail(text(p) + ": cannot be written");
        write(o);
        o.close();
        if (!o) fail(text(p) + ": write failed (disk full?)");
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
        out.put(rel, [&](std::ostream& o) {
            u8 s[2048];
            for (u32 done = 0; done < e.size; done += 2048) {
                if (!iso.img.user_data(e.lba + done / 2048, s)) fail(rel + ": past the image's end");
                const u32 n = std::min<u32>(2048, e.size - done);
                o.write(reinterpret_cast<const char*>(s), n);
            }
        });
    }
}

// What becomes of the CD music: --music=flac|wav|none.
enum class Music { flac, wav, none };

// A folder made by pux-install may hold its CD music (Music/). none: left out;
// flac: its TrackNN.wav files listed in `wavs` (rel paths), to encode, not copied
// (the rest of Music/ copied as it is); wav: all copied as they are.
void copy_folder(const fs::path& from, Out& out, Music music, std::vector<std::pair<fs::path, std::string>>& wavs) {
    for (auto it = fs::recursive_directory_iterator(from); it != fs::recursive_directory_iterator(); ++it) {
        const std::string rel = text(fs::relative(it->path(), from));
        std::string rel_slash = rel;
        for (char& c : rel_slash)
            if (c == '\\') c = '/';
        const std::string low = lower(rel_slash);
        const bool in_music = low.rfind("music/", 0) == 0;
        if (skipped(low) || (music == Music::none && (low == "music" || in_music))) {
            if (it->is_directory()) it.disable_recursion_pending();
            continue;
        }
        if (!it->is_regular_file()) continue;
        if (music == Music::flac && in_music && low.size() == 17 && low.compare(6, 5, "track") == 0 &&
            low.compare(13, 4, ".wav") == 0 && std::isdigit(static_cast<unsigned char>(low[11])) &&
            std::isdigit(static_cast<unsigned char>(low[12]))) {
            wavs.push_back({it->path(), rel_slash});
            continue;
        }
        out.put(rel_slash, [&](std::ostream& o) {
            std::ifstream in(it->path(), std::ios::binary);
            std::vector<char> buf(1 << 20);
            while (in) {
                in.read(buf.data(), std::streamsize(buf.size()));
                const auto n = in.gcount();
                o.write(buf.data(), n);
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
    img.audio(start, count, [&](const u8* d, size_t n) { o.write(reinterpret_cast<const char*>(d), std::streamsize(n)); });
    if (!o) fail(text(p) + ": write failed (disk full?)");
}

// ---- the CD music as FLAC (ROADMAP 10.8, docs/game/cd-music.md) ----

int g_flac_level = 5;  // libFLAC's compression level (--flac-level)

// A track to write as Music/TrackNN.flac: its samples (16-bit stereo 44,100 Hz,
// little-endian, whole frames) handed to a sink in pieces by `pcm`.
using Sink = std::function<void(const u8*, size_t)>;
struct FlacJob {
    std::string name;  // TrackNN.flac
    u64 frames = 0;
    std::function<void(const Sink&)> pcm;
    u64 bytes = 0;       // the file's size, once written
    std::string error;   // what failed, from its thread
};

// libFLAC's output through an ofstream (its seek and tell let it write STREAMINFO's
// MD5 and frame sizes at the end).
FLAC__StreamEncoderWriteStatus flac_write(const FLAC__StreamEncoder*, const FLAC__byte buffer[], size_t bytes, uint32_t, uint32_t,
                                          void* o) {
    auto& f = *static_cast<std::ofstream*>(o);
    f.write(reinterpret_cast<const char*>(buffer), std::streamsize(bytes));
    return f ? FLAC__STREAM_ENCODER_WRITE_STATUS_OK : FLAC__STREAM_ENCODER_WRITE_STATUS_FATAL_ERROR;
}
FLAC__StreamEncoderSeekStatus flac_seek(const FLAC__StreamEncoder*, FLAC__uint64 at, void* o) {
    auto& f = *static_cast<std::ofstream*>(o);
    f.seekp(std::streamoff(at));
    return f ? FLAC__STREAM_ENCODER_SEEK_STATUS_OK : FLAC__STREAM_ENCODER_SEEK_STATUS_ERROR;
}
FLAC__StreamEncoderTellStatus flac_tell(const FLAC__StreamEncoder*, FLAC__uint64* at, void* o) {
    auto& f = *static_cast<std::ofstream*>(o);
    const auto p = f.tellp();
    if (p < 0) return FLAC__STREAM_ENCODER_TELL_STATUS_ERROR;
    *at = FLAC__uint64(p);
    return FLAC__STREAM_ENCODER_TELL_STATUS_OK;
}

// One track encoded: 16-bit stereo 44,100 Hz, the exact number of frames in
// STREAMINFO, its MD5 too; libFLAC's verify mode decodes each frame again as it
// is made and compares it with the samples given (a mismatch fails the install).
void encode_flac(FlacJob& job, const fs::path& p) {
    std::ofstream o(p, std::ios::binary | std::ios::trunc);
    if (!o) fail(text(p) + ": cannot be written");
    const std::unique_ptr<FLAC__StreamEncoder, void (*)(FLAC__StreamEncoder*)> e(FLAC__stream_encoder_new(), FLAC__stream_encoder_delete);
    if (!e) fail("libFLAC: out of memory");
    bool ok = FLAC__stream_encoder_set_verify(e.get(), true) && FLAC__stream_encoder_set_compression_level(e.get(), unsigned(g_flac_level)) &&
              FLAC__stream_encoder_set_channels(e.get(), 2) && FLAC__stream_encoder_set_bits_per_sample(e.get(), 16) &&
              FLAC__stream_encoder_set_sample_rate(e.get(), 44100) && FLAC__stream_encoder_set_total_samples_estimate(e.get(), job.frames);
    if (!ok || FLAC__stream_encoder_init_stream(e.get(), flac_write, flac_seek, flac_tell, nullptr, &o) != FLAC__STREAM_ENCODER_INIT_STATUS_OK)
        fail(text(p) + ": libFLAC could not start");
    std::vector<FLAC__int32> buf;
    u64 frames = 0;
    job.pcm([&](const u8* d, size_t n) {
        if (n % 4) fail(text(p) + ": samples that are not whole stereo frames");
        buf.resize(n / 2);
        for (size_t i = 0; i < buf.size(); ++i) buf[i] = int16_t(u32(d[2 * i]) | u32(d[2 * i + 1]) << 8);
        if (!FLAC__stream_encoder_process_interleaved(e.get(), buf.data(), uint32_t(n / 4)))
            fail(text(p) + ": " + FLAC__stream_encoder_get_resolved_state_string(e.get()));
        frames += n / 4;
    });
    if (!FLAC__stream_encoder_finish(e.get())) fail(text(p) + ": " + FLAC__stream_encoder_get_resolved_state_string(e.get()));
    o.close();
    if (!o) fail(text(p) + ": write failed (disk full?)");
    if (frames != job.frames) fail(text(p) + ": " + std::to_string(frames) + " frames written, " + std::to_string(job.frames) + " expected");
    job.bytes = fs::file_size(p);
}

// The tracks encoded into `dir`, a thread each (as many at once as the computer has
// cores); a failure in any fails the install (and so removes the game folder).
void write_flac(std::vector<FlacJob>& jobs, const fs::path& dir) {
    if (jobs.empty()) return;
    fs::create_directories(dir);
    const auto t0 = std::chrono::steady_clock::now();
    unsigned threads = std::max(1u, std::min(unsigned(jobs.size()), std::thread::hardware_concurrency()));
#ifdef __EMSCRIPTEN__
    threads = 1;  // (the web page encodes Ogg Vorbis itself: pux-oggenc)
#endif
    std::printf("  CD music: encoding %zu tracks as FLAC (level %d, %u at a time)\n", jobs.size(), g_flac_level, threads);
    std::fflush(stdout);
    std::atomic<size_t> next{0};
    auto work = [&] {
        t_worker = true;
        for (size_t i; (i = next++) < jobs.size();) {
            try {
                encode_flac(jobs[i], dir / jobs[i].name);
            } catch (const std::exception& x) {
                jobs[i].error = x.what();
            }
        }
        t_worker = false;
    };
#ifdef __EMSCRIPTEN__
    work();
#else
    std::vector<std::thread> pool;
    for (unsigned i = 0; i < threads; ++i) pool.emplace_back(work);
    for (std::thread& t : pool) t.join();
#endif
    u64 pcm = 0, flac = 0;
    for (const FlacJob& j : jobs) {
        if (!j.error.empty()) fail(j.error);
        const u32 sectors = u32(j.frames / 588);
        std::printf("  CD music: Music/%s (%u:%02u, %.1f MB)\n", j.name.c_str(), sectors / 4500, sectors / 75 % 60, double(j.bytes) / 1e6);
        pcm += j.frames * 4, flac += j.bytes;
    }
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("  CD music: %.1f MB of samples in %.1f MB of FLAC (%.0f%%), %.1f s\n", double(pcm) / 1e6, double(flac) / 1e6,
                pcm ? 100.0 * double(flac) / double(pcm) : 0.0, secs);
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
bool has_exe(const fs::path& dir) {  // the exe, or the pux-exe.dat of a folder this program made
    for (const auto& e : fs::directory_iterator(dir)) {
        const std::string name = lower(text(e.path().filename()));
        if (name == "pickup.exe" || name == "pickup2.exe" || name == xd::kFileName) return true;
    }
    return false;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::strcmp(argv[1], "--version") == 0) {
        std::printf("pux-install %s\n", pux::version());
        return 0;
    }
    // --music-spans <copy>: writes nothing; prints where each CD-audio track's
    // samples are in the image's files (Image::spans), for the web page, which plays
    // and encodes the tracks from the dropped files themselves (ROADMAP 10.7.5).
    if (argc == 3 && std::strcmp(argv[1], "--music-spans") == 0) {
        fs::path from = path_of(argv[2]);
        if (!fs::exists(from)) fail(text(from) + ": not found");
        if (fs::is_directory(from)) {
            const auto i = image_in(from);
            if (!i) return 0;  // a disc's folder: no audio tracks
            from = *i;
        }
        const std::string ext = lower(text(from.extension()));
        if (ext == ".iso") return 0;
        Image img = ext == ".cue" ? from_cue(from) : ext == ".ccd" ? from_ccd(from) : from_iso(from);
        for (size_t i = 0; i < img.tracks.size(); ++i) {
            const Track& t = img.tracks[i];
            if (!t.audio) continue;
            const u32 stop = i + 1 < img.tracks.size() ? img.tracks[i + 1].start : img.end;
            std::printf("music-track %u %u\n", t.n, stop - t.start);
            img.spans(t.n, t.start, stop - t.start);
        }
        return 0;
    }
    // --music=flac|wav|none (ROADMAP 10.8): the CD music as FLAC (the default:
    // lossless, about half the WAVs' size), as WAV (the disc's samples, as before
    // 10.8) or left out (--no-music, as before: the web page's installer).
    Music music = Music::flac;
    std::vector<const char*> args;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--no-music" || a == "--music=none") music = Music::none;
        else if (a == "--music=flac") music = Music::flac;
        else if (a == "--music=wav") music = Music::wav;
        else if (a.rfind("--flac-level=", 0) == 0 && a.size() == 14 && a[13] >= '0' && a[13] <= '8') g_flac_level = a[13] - '0';
        else if (a.rfind("--", 0) == 0) args.clear(), args.resize(3), i = argc;  // unknown: the usage
        else args.push_back(argv[i]);
    }
    if (args.size() != 2) {
        std::fprintf(stderr,
                     "usage: pux-install [--music=flac|wav|none] <your copy of the game> <game folder>\n"
                     "       pux-install --music-spans <your copy of the game>\n"
                     "       pux-install --version\n"
                     "  your copy: the disc's folder (a mounted CD) or an installed copy, or a disc image\n"
                     "  (.cue with its .bin, CloneCD .ccd with its .img, or .iso), or a folder holding one image\n"
                     "  --music: the CD music from an image with audio tracks, as Music/TrackNN.flac (the\n"
                     "  default), .wav (the disc's samples, about twice the size) or none (--no-music);\n"
                     "  --flac-level=0..8: libFLAC's compression level (default 5)\n");
        return 2;
    }
    fs::path from = path_of(args[0]);
    Out out;
    out.root = path_of(args[1]);
    if (!fs::exists(from)) fail(text(from) + ": not found");
    if (fs::is_directory(from) && !has_exe(from)) {
        if (auto i = image_in(from)) from = *i;
        else fail(text(from) + ": no Pickup.exe, no pux-exe.dat and no disc image (.cue, .ccd, .iso) in it");
    }
    if (fs::exists(out.root) && !fs::is_empty(out.root)) fail(text(out.root) + ": exists and is not empty");
    fs::create_directories(out.root);
    g_made = out.root;

    bool has_music = false;
    std::vector<FlacJob> flac;            // the tracks to encode, once the copy's exe is known
    std::unique_ptr<Image> img;           // the image they come from
    std::vector<std::unique_ptr<Image>> wav_files;  // or a folder's WAVs, each one
    if (fs::is_directory(from)) {
        std::printf("copying the game's files from the folder %s\n", text(from).c_str());
        std::vector<std::pair<fs::path, std::string>> wavs;
        copy_folder(from, out, music, wavs);
        std::sort(wavs.begin(), wavs.end(), [](const auto& a, const auto& b) { return lower(a.second) < lower(b.second); });
        for (const auto& [path, rel] : wavs) {
            std::string name = "Track" + rel.substr(11, 2) + ".flac";
            if (fs::exists(out.root / "Music" / name)) continue;  // the copy has it as FLAC already
            wav_files.push_back(std::make_unique<Image>());
            Source* s = wav_files.back()->open(path, "WAVE");
            if (s->size % 4) fail(s->path + ": samples that are not whole stereo frames");
            flac.push_back({name, s->size / 4, [s](const Sink& sink) {
                                Bytes buf;
                                for (u64 at = 0; at < s->size;) {
                                    const u32 n = u32(std::min<u64>(s->size - at, 256 * kSector));
                                    buf.resize(n);
                                    s->read(at, buf.data(), n);
                                    sink(buf.data(), n);
                                    at += n;
                                }
                            },
                            0, {}});
        }
        has_music = fs::exists(out.root / "Music") || !flac.empty();
    } else {
        const std::string ext = lower(text(from.extension()));
        img = std::make_unique<Image>(ext == ".cue" ? from_cue(from) : ext == ".ccd" ? from_ccd(from) : from_iso(from));
        if (ext != ".cue" && ext != ".ccd" && ext != ".iso") std::printf("%s: read as an ISO image\n", text(from).c_str());
        if (img->tracks.empty() || img->tracks[0].audio) fail(text(from) + ": its first track is not the data track");
        std::printf("copying the game's files from the image %s\n", text(from).c_str());
        Iso iso(*img);
        copy_iso(iso, iso.root_lba, iso.root_size, "", out);
        for (size_t i = 0; i < img->tracks.size(); ++i) {
            const Track& t = img->tracks[i];
            if (!t.audio || music == Music::none) continue;
            const u32 stop = i + 1 < img->tracks.size() ? img->tracks[i + 1].start : img->end;
            char name[32];
            std::snprintf(name, sizeof name, music == Music::flac ? "Track%02u.flac" : "Track%02u.wav", t.n);
            has_music = true;
            if (music == Music::flac) {
                Image* m = img.get();
                const u32 start = t.start, count = stop - t.start;
                flac.push_back({name, u64(count) * 588, [m, start, count](const Sink& sink) { m->audio(start, count, sink); }, 0, {}});
                continue;
            }
            fs::create_directories(out.root / "Music");
            write_wav(*img, t.start, stop - t.start, out.root / "Music" / name);
            std::printf("  CD music: Music/%s (%u:%02u)\n", name, (stop - t.start) / 4500, (stop - t.start) / 75 % 60);
        }
    }
    // The exe's data as pux-exe.dat (10.6), the exe itself left out; from a
    // folder this program made, its pux-exe.dat checked and copied.
    const xd::Release* v = nullptr;
    if (out.exe) {
        const std::string sha = xd::sha256_hex(out.exe->data(), out.exe->size());
        v = xd::release_by_sha256(sha);
        if (!v) fail(out.exe_rel + " is not an exe the port knows (SHA-256 " + sha + ")");
        Bytes window;
        if (!xd::window_of_exe(*out.exe, *v, window)) fail(out.exe_rel + ": its data sections cannot be read");
        out.write(xd::kFileName, xd::dat_file(*v, sha, window));
        // The game's icon for a desktop entry (install.sh's on Linux) and the game's
        // window: from the copy's exe, beside the game's files. Also as an .ico (the
        // original images, byte for byte) for a Windows build's own icon resource
        // (install.ps1 links it into pux-game.exe); pux-game reads it for its window.
        const std::vector<pux::IconImage> icons = pux::exe_icons(*out.exe);
        if (!icons.empty()) out.write("pux-icon.png", pux::png_of(icons.front()));
        const Bytes ico = pux::exe_icon_file(*out.exe);
        if (!ico.empty()) out.write("pux-icon.ico", ico);
    } else if (out.dat) {
        Bytes window;
        std::string why;
        if (!xd::window_of_dat(*out.dat, v, window, why)) fail(std::string(xd::kFileName) + " in the copy: " + why);
        out.write(xd::kFileName, *out.dat);
    } else {
        fail("no Pickup.exe (or Pickup2.exe, or the pux-exe.dat of a game folder) in the copy");
    }
    write_flac(flac, out.root / "Music");
    g_made.clear();
    std::printf("%s: %llu files of the game, %.1f MB, in %s\n", v->name, static_cast<unsigned long long>(out.files), double(out.bytes) / 1e6,
                text(out.root).c_str());
    if (music == Music::none)
        std::printf("no CD music (--music=none)\n");
    else if (!has_music)
        std::printf("no CD music: a folder or an .iso has no audio tracks. For the music, give a .cue/.bin or CloneCD image\n"
                    "of your CD, or put its tracks in %s as Track02.wav ... (docs/game/cd-music.md)\n",
                    text(out.root / "Music").c_str());
    return 0;
}
