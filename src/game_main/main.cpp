// pux-game [<game folder>] [-driver gtgl] [other Pickup.exe options]
//
// The game itself, natively, for every release the port knows (ROADMAP 10.4.4):
// the folder's Pickup.exe (its name matched in any case: PUE1's is PickUp.exe),
// or else its Pickup2.exe (PUE2, 10.5.4), is hashed, and that release's game
// code runs: run_ptbr.cpp (src/game), run_pue1.cpp (src/pue1/game) or
// run_pue2.cpp (src/pue2/game), all run.inc, which documents the options and
// the debugging aids. Anything else, a missing exe included, goes to PT-BR's,
// whose message names what it needs.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>  // Windows: WinMain, so the game opens no console window

#include <cctype>
#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include "formats/files.h"
#include "formats/sha256.h"

int pux_run_ptbr(int argc, char** argv);
int pux_run_pue1(int argc, char** argv);
int pux_run_pue2(int argc, char** argv);

std::string pux_game_exe(const std::string& dir) {
    namespace fs = std::filesystem;
    std::error_code ec;
    std::string pue2;
    for (const fs::directory_entry& e : fs::directory_iterator(fs::path(dir), ec)) {
        std::string name = e.path().filename().string();
        for (char& c : name) c = char(std::tolower(static_cast<unsigned char>(c)));
        if (name == "pickup.exe" && e.is_regular_file(ec)) return e.path().string();
        if (name == "pickup2.exe" && e.is_regular_file(ec)) pue2 = e.path().string();
    }
    if (!pue2.empty()) return pue2;  // PUE2's (10.5.4), when the folder has no Pickup.exe
    return dir + "/Pickup.exe";  // missing: the name the message gives
}

namespace {

// The SHA-256 of the executables (docs/original/archives.md; src/install's kVersions).
constexpr const char* kPue1 = "7a92d971ef7cdddaf1c7653afee75b397a46b54ce7e42cdd27585f066957403e";
constexpr const char* kPue2 = "5d79f3a4cdf7360d5b2df9555fcf43439ae2ded20a9af6ddf5822db1274dfa3f";  // Pickup2.exe

// The exe's SHA-256, or "" if it cannot be read.
std::string exe_hash(const std::string& exe) {
    std::vector<uint8_t> d;
    try {
        d = pux::read_file(exe);
    } catch (...) {
        return "";
    }
    pux::Sha256 sha;
    sha.add(d.data(), d.size());
    return sha.hex();
}

}  // namespace

int main(int argc, char** argv) {
    // The game folder as the runner finds it: the first argument, else "game" beside the program.
    std::string dir;
    if (argc >= 2 && argv[1][0] != '-') {
        dir = argv[1];
    } else {
        const char* base = SDL_GetBasePath();
        dir = std::string(base ? base : "./") + "game";
    }
    if (!(argc == 2 && std::strcmp(argv[1], "--version") == 0)) {
        const std::string hash = exe_hash(pux_game_exe(dir));
        if (hash == kPue1) return pux_run_pue1(argc, argv);
        if (hash == kPue2) return pux_run_pue2(argc, argv);
    }
    return pux_run_ptbr(argc, argv);
}
