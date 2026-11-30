// The standalone Pickup.exe's entry (PUX_STANDALONE): what the original's
// C runtime start-up (0x43cbd1, MSVC 6's WinMainCRTStartup) does before
// WinMain, then the game's ported WinMain (0x42c940, through game_main).
//
//   - __set_app_type(GUI) and the x87 precision (_controlfp(_PC_53,
//     _MCW_PC), as the original's 0x43cd3c), so the game's arithmetic rounds
//     as the original's;
//   - our own static initializers (.CRT$XCA..XCZ);
//   - the original's data: PickupOriginal.exe beside our exe (a copy of the
//     PT-BR disc's Pickup.exe), read by exe::load and loaded as a data file
//     for its resources (the renderer dialog); a message box and exit code 1
//     when it is missing or another version;
//   - the command line after the program's name (quoted or not, then the
//     blanks), and the show command from GetStartupInfoA (SW_SHOWDEFAULT
//     unless STARTF_USESHOWWINDOW);
//   - WinMain's result to msvcrt's exit (which flushes the C streams).
#include "game/exe.h"
#include "game/game.h"
#include "game/startup.h"
#include "game/sys.h"

extern "C" {
void __cdecl __set_app_type(int);
unsigned __cdecl _controlfp(unsigned value, unsigned mask);
__attribute__((noreturn)) void __cdecl exit(int);
// No float-to-integer helper calls (clang converts inline); msvcrt's
// floating-point support is in, as the linker's marker wants.
int _fltused = 0;
}

namespace pux::pickup {
void* g_original_resources = nullptr;
}

namespace {

using Init = void(__cdecl*)();
#pragma section(".CRT$XCA", read)
#pragma section(".CRT$XCZ", read)
__declspec(allocate(".CRT$XCA")) const Init g_init_first = nullptr;
__declspec(allocate(".CRT$XCZ")) const Init g_init_last = nullptr;

void run_initializers() {
    // The linker sorts .CRT$XC* by name: ours (XCU) between these two.
    for (const Init* p = &g_init_first + 1; p < &g_init_last; ++p)
        if (*p) (*p)();
}

// GetModuleFileNameA's folder with PickupOriginal.exe.
bool original_path(char* out, unsigned size) {
    const unsigned long n = GetModuleFileNameA(nullptr, out, size);
    if (n == 0 || n >= size) return false;
    unsigned dir = 0;
    for (unsigned i = 0; i < n; ++i)
        if (out[i] == '\\' || out[i] == '/') dir = i + 1;
    const char name[] = "PickupOriginal.exe";
    if (dir + sizeof name > size) return false;
    for (unsigned i = 0; i < sizeof name; ++i) out[dir + i] = name[i];
    return true;
}

[[noreturn]] void fail_original(const char* path) {
    char text[600];
    const char* head =
        "PickupOriginal.exe was not found beside Pickup.exe, or it is not the Pickup.exe of the "
        "Pickup Express PT-BR disc (2002-10-15).\n\nThis Pickup.exe reads the original's strings "
        "and tables from that copy. Expected at:\n";
    unsigned n = 0;
    for (const char* s = head; *s && n < sizeof text - 1; ++s) text[n++] = *s;
    for (const char* s = path; *s && n < sizeof text - 1; ++s) text[n++] = *s;
    text[n] = 0;
    MessageBoxA(nullptr, text, "Pickup Express", 0x10);  // MB_ICONERROR
    ExitProcess(1);
}

// The command line after the program's name (0x43cc80..0x43cce7).
const char* args() {
    const char* p = GetCommandLineA();
    if (*p == '"') {
        for (++p; *p && *p != '"'; ++p) {
        }
        if (*p == '"') ++p;
    } else {
        while (static_cast<unsigned char>(*p) > ' ') ++p;
    }
    while (*p && static_cast<unsigned char>(*p) <= ' ') ++p;
    return p;
}

// STARTUPINFOA (0x44): dwFlags +0x2c, wShowWindow +0x30.
int show_command() {
    alignas(4) unsigned char si[0x44] = {};
    si[0] = 0x44;
    GetStartupInfoA(si);
    if (si[0x2c] & 1) return si[0x30] | si[0x31] << 8;  // STARTF_USESHOWWINDOW
    return 10;                                          // SW_SHOWDEFAULT
}

}  // namespace

extern "C" __attribute__((noreturn)) void __cdecl WinMainCRTStartup() {
    __set_app_type(2);           // _GUI_APP
    _controlfp(0x10000, 0x30000);  // _PC_53, _MCW_PC
    run_initializers();
    char path[260];
    if (!original_path(path, sizeof path)) fail_original("(the folder of Pickup.exe)");
    if (!pux::game::exe::load(path)) fail_original(path);
    pux::pickup::g_original_resources = LoadLibraryExA(path, nullptr, 2);  // LOAD_LIBRARY_AS_DATAFILE
    exit(pux::game::game_main(args(), show_command()));
}
