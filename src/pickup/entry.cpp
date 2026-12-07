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
#include "game/net.h"
#include "game/startup.h"
#include "game/sys.h"

extern "C" {
struct FILE;
FILE* __cdecl fopen(const char*, const char*);
int __cdecl fprintf(FILE*, const char*, ...);
int __cdecl fclose(FILE*);
__declspec(dllimport) void* __stdcall AddVectoredExceptionHandler(unsigned long first, void* handler);
__declspec(dllimport) unsigned long __stdcall VirtualQuery(const void* address, void* info, unsigned long size);
__declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(void* module, char* name, unsigned long size);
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

// Faults are logged to pickup-crash.log beside the exe (code, address,
// registers, the stack words that point into our image): a test build has no
// debugger attached. Map the addresses with build-pickup/Pickup.map.
struct ExceptionPointers {
    unsigned* record;    // EXCEPTION_RECORD: code, flags, next, address, nparams, info[]
    unsigned char* ctx;  // x86 CONTEXT
};
long __stdcall crash_log(ExceptionPointers* ep) {
    static int left = 4;
    const unsigned code = ep->record[0];
    if (code == 0x40010006 || code == 0x406d1388 || code == 0x4001000a || code == 0x80000003 || left <= 0) return 0;
    --left;
    FILE* f = fopen("pickup-crash.log", "a");
    if (!f) return 0;
    auto reg = [ep](int off) { return *reinterpret_cast<const unsigned*>(ep->ctx + off); };
    const unsigned base = reinterpret_cast<unsigned>(GetModuleHandleA(nullptr));
    fprintf(f, "EXCEPTION %08x at %08x (info %08x %08x); image base %08x\n", code, ep->record[3], ep->record[5], ep->record[6], base);
    fprintf(f, "  eip %08x esp %08x ebp %08x eax %08x ebx %08x ecx %08x edx %08x esi %08x edi %08x\n", reg(0xb8), reg(0xc4), reg(0xb4),
            reg(0xb0), reg(0xa4), reg(0xac), reg(0xa8), reg(0xa0), reg(0x9c));
    struct Mbi {
        void *base, *alloc_base;
        unsigned protect0, size, state, protect, type;
    } mbi{};
    char mod[260] = "?";
    if (VirtualQuery(reinterpret_cast<void*>(ep->record[3]), &mbi, sizeof mbi))
        if (!GetModuleFileNameA(mbi.alloc_base, mod, sizeof mod)) mod[0] = '-', mod[1] = 0;
    fprintf(f, "  fault address in allocation %08x (%s), state %x type %x protect %x\n", reinterpret_cast<unsigned>(mbi.alloc_base), mod,
            mbi.state, mbi.type, mbi.protect);
    const unsigned* st = reinterpret_cast<const unsigned*>(reg(0xc4));
    fprintf(f, "  stack top:");
    for (int i = 0; i < 12; ++i) fprintf(f, " %08x", st[i]);
    fprintf(f, "\n");
    const unsigned* const pe = reinterpret_cast<const unsigned*>(base + *reinterpret_cast<const unsigned*>(base + 0x3c));
    const unsigned size = pe[0x50 / 4];  // OptionalHeader.SizeOfImage
    fprintf(f, "  stack words in the image:");
    for (int i = 0; i < 2048 && reinterpret_cast<unsigned>(st + i) < 0x7fff0000; ++i)
        if (st[i] >= base && st[i] < base + size) fprintf(f, " [%x]%08x", i * 4, st[i]);
    fprintf(f, "\n");
    fclose(f);
    return 0;  // EXCEPTION_CONTINUE_SEARCH
}

}  // namespace

extern "C" __attribute__((noreturn)) void __cdecl WinMainCRTStartup() {
    AddVectoredExceptionHandler(1, reinterpret_cast<void*>(&crash_log));
    __set_app_type(2);           // _GUI_APP
    _controlfp(0x10000, 0x30000);  // _PC_53, _MCW_PC
    run_initializers();
    char path[260];
    if (!original_path(path, sizeof path)) fail_original("(the folder of Pickup.exe)");
    if (!pux::game::exe::load(path)) fail_original(path);
    pux::pickup::g_original_resources = LoadLibraryExA(path, nullptr, 2);  // LOAD_LIBRARY_AS_DATAFILE
    exit(pux::game::game_main(args(), show_command()));
}

// For pxrec (src/pxrec, docs/dev/replay.md): what it hooks in the original at fixed
// addresses, where it is in this exe: the car vtable (0x43dbb0) and, since
// version 2 (milestone 7.4), the four network links' vtables (the original's
// 0x43d4ec UdpHost, 0x43d504 UdpClient, 0x43d4a0 IpxHost, 0x43d4b8 IpxClient;
// pxrec hooks their slots 0 and 1) and what a replay needs to hand the game a
// recorded link message: the message's free (0x401010) and the allocator its
// payload is freed with (the original's operator new 0x43c9b6). pxrec finds it
// by name in the exe's export table; without it, pxrec takes the exe for the
// original.
namespace pux::game::vt {
extern void* const kVehicle[21];
extern void* const kUdpHost[6];
extern void* const kUdpClient[7];
extern void* const kIpxHost[6];
extern void* const kIpxClient[7];
}
namespace {
void __cdecl pxrec_msg_free(void* m) { pux::game::net_msg_free_0x401010(m); }
void* __cdecl pxrec_alloc(unsigned n) { return ::operator new(n); }
}  // namespace
extern "C" __declspec(dllexport) const struct {
    unsigned version;
    void* const* vehicle;   // slot 2: the update (0x435250)
    void* const* links[4];  // UdpHost, UdpClient, IpxHost, IpxClient
    void(__cdecl* msg_free)(void*);
    void*(__cdecl* alloc)(unsigned);
} pux_pxrec = {2,
               pux::game::vt::kVehicle,
               {pux::game::vt::kUdpHost, pux::game::vt::kUdpClient, pux::game::vt::kIpxHost, pux::game::vt::kIpxClient},
               &pxrec_msg_free,
               &pxrec_alloc};
