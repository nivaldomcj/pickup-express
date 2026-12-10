// pux-game [<game folder>] [-driver gtgl] [other Pickup.exe options]
//
// The game itself, natively, for every release the port knows (ROADMAP 10.4.4):
// the folder's pux-exe.dat (the exe's data, written by pux-install, 10.6) names
// the release, or else the folder's exe does by its SHA-256 (a disc tree or an
// older install: Pickup.exe in any case, PUE1's PickUp.exe, PUE2's Pickup2.exe;
// formats/exe_data.h), and that release's game code runs: run_ptbr.cpp
// (src/game), run_pue1.cpp (src/pue1/game) or run_pue2.cpp (src/pue2/game), all
// run.inc, which documents the options and the debugging aids. Anything else,
// a missing file included, goes to PT-BR's, whose message names what it needs.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>  // Windows: WinMain, so the game opens no console window

#include <cstring>
#include <string>

#include "formats/exe_data.h"

int pux_run_ptbr(int argc, char** argv);
int pux_run_pue1(int argc, char** argv);
int pux_run_pue2(int argc, char** argv);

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
        const pux::exe_data::Release* r = pux::exe_data::release_of(pux::exe_data::read(dir));
        if (r && r->id == 2) return pux_run_pue1(argc, argv);
        if (r && r->id == 3) return pux_run_pue2(argc, argv);
    }
    return pux_run_ptbr(argc, argv);
}
