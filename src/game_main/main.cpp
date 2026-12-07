// pux-game [<game folder>] [-driver gtgl] [other Pickup.exe options]
//
// The game itself, natively, for every release the port knows (ROADMAP 10.4.4):
// the folder's Pickup.exe (its name matched in any case: PUE1's is PickUp.exe)
// is hashed, and that release's game code runs: run_ptbr.cpp (src/game) or
// run_pue1.cpp (src/pue1/game), both run.inc, which documents the options and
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

std::string pux_game_exe(const std::string& dir) {
    namespace fs = std::filesystem;
    std::error_code ec;
    for (const fs::directory_entry& e : fs::directory_iterator(fs::path(dir), ec)) {
        std::string name = e.path().filename().string();
        for (char& c : name) c = char(std::tolower(static_cast<unsigned char>(c)));
        if (name == "pickup.exe" && e.is_regular_file(ec)) return e.path().string();
    }
    return dir + "/Pickup.exe";  // missing: the name the message gives
}

namespace {

// The SHA-256 of the executables (docs/original/archives.md; src/install's kVersions).
constexpr const char* kPue1 = "7a92d971ef7cdddaf1c7653afee75b397a46b54ce7e42cdd27585f066957403e";

bool is_pue1(const std::string& exe) {
    std::vector<uint8_t> d;
    try {
        d = pux::read_file(exe);
    } catch (...) {
        return false;
    }
    pux::Sha256 sha;
    sha.add(d.data(), d.size());
    return sha.hex() == kPue1;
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
    if (!(argc == 2 && std::strcmp(argv[1], "--version") == 0) && is_pue1(pux_game_exe(dir))) return pux_run_pue1(argc, argv);
    return pux_run_ptbr(argc, argv);
}
