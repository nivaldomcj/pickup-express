// The original exe's initialized data, the part the port reads (ROADMAP 10.6):
// each release's data window (the tail of .text, .rdata and .data, with .data's
// zero-filled tail), copied from the player's exe, and pux-exe.dat, the file
// pux-install writes into the game folder instead of the exe. The format:
// docs/formats/pux-exe-dat.md. Read at run time from the player's copy; nothing
// of it is kept in our sources.
//
//   pux-install   window_of_exe() -> dat_file() -> game/pux-exe.dat
//   pux-game      read_folder() -> release_of() -> window() (each tree's exe::load)
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace pux::exe_data {

// A release the port knows, by its exe (docs/original/archives.md).
struct Release {
    uint32_t id;             // in pux-exe.dat: 1 PT-BR, 2 PUE1, 3 PUE2
    const char* key;         // "ptbr", "pue1", "pue2"
    const char* name;        // for messages
    const char* exe_sha256;  // the exe's SHA-256, lower-case hex
    uint32_t first, end;     // the data window (src/game/exe.h and the PUE trees')
    uint32_t rdata, data;    // where .rdata and .data start: both must be there
    uint32_t stamp;          // the PE time stamp, 0: not checked
};

const std::vector<Release>& releases();
const Release* release_by_id(uint32_t id);
const Release* release_by_key(const std::string& key);
const Release* release_by_sha256(const std::string& hex);

constexpr const char* kFileName = "pux-exe.dat";
constexpr char kMagic[8] = {'P', 'U', 'X', 'E', 'X', 'D', 'A', 'T'};
constexpr uint32_t kVersion = 1;
constexpr size_t kHeader = 152;  // magic, version, release, first, end, two SHA-256 in hex

std::string sha256_hex(const uint8_t* p, size_t n);

// The window of `r` from an exe's bytes: its sections' file bytes copied in
// place, the rest zero (as the game's loader always did). False when the image
// is not a 32-bit PE at 0x400000, the stamp differs, .rdata or .data is not
// where `r` has them, or a section runs past the file's end.
bool window_of_exe(const std::vector<uint8_t>& pe, const Release& r, std::vector<uint8_t>& window);

// pux-exe.dat for a window of `r` read from the exe whose SHA-256 is `exe_sha256`.
std::vector<uint8_t> dat_file(const Release& r, const std::string& exe_sha256, const std::vector<uint8_t>& window);

// The window in a pux-exe.dat. False, with a reason, unless the magic, the
// version, the release, its window and exe SHA-256 and the window's SHA-256 all
// agree; `r` (out) is the file's release.
bool window_of_dat(const std::vector<uint8_t>& dat, const Release*& r, std::vector<uint8_t>& window, std::string& why);

// The game folder's data: its pux-exe.dat, or else its exe (a disc tree, a
// folder installed before 10.6): Pickup.exe in any case (PUE1's is PickUp.exe),
// else Pickup2.exe (PUE2).
struct Source {
    std::filesystem::path path;  // the file read; when neither is there, the exe's name the message gives
    bool dat = false;            // pux-exe.dat rather than an exe
    bool found = false;
    std::vector<uint8_t> bytes;  // the whole file
};
// `at`: a game folder, or a file (a pux-exe.dat, or an exe).
Source read(const std::filesystem::path& at);
std::filesystem::path exe_in(const std::filesystem::path& dir);  // the folder's exe, as above

// The release of a source: pux-exe.dat's header, or the exe's SHA-256; null if neither knows it.
const Release* release_of(const Source& s);

// The window of `r` from a source: a pux-exe.dat of that release, or an exe
// whose sections are where `r` has them (as the game's loader always took it,
// so a changed exe of the same layout still loads). False, with a reason.
bool window(const Source& s, const Release& r, std::vector<uint8_t>& out, std::string& why);

}  // namespace pux::exe_data
