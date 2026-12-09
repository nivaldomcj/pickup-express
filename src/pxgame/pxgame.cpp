// pxgame.dll: the ported game code (src/game) inside the original Pickup.exe.
// The dinput proxy (src/pxrec) loads it when PXGAME is set and calls
// pxgame_install, which writes a jump to our function at the entry of each
// original function chosen (docs/port/game-port.md, "Substitution"). Our
// functions have the originals' calling conventions; methods are thiscall.
// PUX_PUE1 (build.sh, the Swedish disc; ROADMAP 10.4.4): PUE1's copy of the game
// code (src/pue1/game) and its own substitutes (src/pxgame/subst-pue1), none
// of PT-BR's below: their addresses are PT-BR's. PUX_PUE2 (the English/Swedish
// disc; 10.5.4): the same with PUE2's copy (src/pue2/game) and src/pxgame/subst-pue2.
#if defined(PUX_PUE1) || defined(PUX_PUE2)
#define PUX_VARIANT 1  // a release other than PT-BR: only its own tables
#endif
#include "game/frame.h"
#include "game/game.h"

typedef int BOOL;
extern "C" {
__declspec(dllimport) BOOL __stdcall VirtualProtect(void*, unsigned long, unsigned long, unsigned long*);
__declspec(dllimport) BOOL __stdcall FlushInstructionCache(void*, const void*, unsigned long);
__declspec(dllimport) void* __stdcall GetCurrentProcess();
__declspec(dllimport) int __cdecl wsprintfA(char*, const char*, ...);
}

namespace {

#ifdef PUX_PUE1
using namespace pux::pue1::game;
#elif defined(PUX_PUE2)
using namespace pux::pue2::game;
#else
using namespace pux::game;

// ---- the substitutes (one per original function) ----
void PUX_THISCALL clock_reset_0x41cdd0(Game* g) { clock_reset(g); }
void PUX_THISCALL clock_tick_0x41ceb0(Game* g, bool paused) { clock_tick<long double>(g, paused); }
void PUX_THISCALL frame_tick_impl(Game* g) { frame_tick<long double>(g); }
void PUX_THISCALL s_0x429c00(void* o) { obj_0x429c00(o); }
void PUX_THISCALL s_0x4088a0(void* o) { obj_0x4088a0(o); }
void PUX_THISCALL s_0x4296c0(Game* g) { game_0x4296c0(g); }
void PUX_THISCALL s_0x406910(Game* g) { mode3_leave(g); }
void PUX_THISCALL s_0x4052f0(Game* g) { mode4_leave(g); }
void PUX_THISCALL s_0x42c470(void* d, float s) { driver_restart<long double>(d, s); }
#endif
}  // namespace
// The tick's entry: keep the main loop's EDI for the mode frame functions
// (pending.cpp, PENDING_LOOP_EDI), then the port.
extern "C" u32 pux_loop_edi = 0;
#ifndef PUX_VARIANT
extern "C" __declspec(naked) void frame_tick_0x419980() {
    __asm {
        mov dword ptr [pux_loop_edi], edi
        jmp frame_tick_impl
    }
}
#endif
// The PE time stamp of the program this DLL's addresses are for (build.sh passes it).
#ifndef PUX_EXE_STAMP
#define PUX_EXE_STAMP 0x3dac4dcb  // PT-BR Pickup.exe, 2002-10-15
#endif

namespace {

struct Entry {
    u32 addr;
    void* fn;
    const char* name;
};
#ifdef PUX_VARIANT
const Entry kTable[] = {{0, nullptr, nullptr}};  // none: the areas' tables (subst-pue1, subst-pue2) only
#else
const Entry kTable[] = {
    {0x41cdd0, reinterpret_cast<void*>(&clock_reset_0x41cdd0), "clock reset"},
    {0x41ceb0, reinterpret_cast<void*>(&clock_tick_0x41ceb0), "clock tick"},
    {0x419980, reinterpret_cast<void*>(&frame_tick_0x419980), "frame tick"},
    {0x429c00, reinterpret_cast<void*>(&s_0x429c00), "frontend object +0x50 = 0"},
    {0x4088a0, reinterpret_cast<void*>(&s_0x4088a0), "free list +0x78"},
    {0x4296c0, reinterpret_cast<void*>(&s_0x4296c0), "release frontend images"},
    {0x406910, reinterpret_cast<void*>(&s_0x406910), "leave Thunder Race"},
    {0x4052f0, reinterpret_cast<void*>(&s_0x4052f0), "leave mode 4"},
    {0x42c470, reinterpret_cast<void*>(&s_0x42c470), "driver restart"},
};
#endif

}  // namespace
// Each area's substitutes and table (src/pxgame/subst/<area>.inc), listed in
// subst/all.inc: SUBST_TABLE(name) after each file's `const Entry name[]`.
namespace {
#ifdef PUX_PUE1
#include "subst-pue1/all.inc"
#elif defined(PUX_PUE2)
#include "subst-pue2/all.inc"
#else
#include "subst/all.inc"
#endif

// PXGAME: "all", a list of hexadecimal addresses, or "all,-addr,-addr": all but those.
u32 parse_hex(const char*& p) {
    u32 v = 0;
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) p += 2;
    for (;; ++p) {
        const char c = *p;
        const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return v;
        v = v * 16 + u32(d);
    }
}
bool chosen(const char* which, u32 addr) {
    bool all = false, listed = false;
    for (const char* p = which; *p;) {
        if (p[0] == 'a' && p[1] == 'l' && p[2] == 'l' && (!p[3] || p[3] == ',')) {
            all = true;
            p += 3;
        } else if (*p == '-') {
            ++p;
            if (parse_hex(p) == addr) return false;
        } else if (parse_hex(p) == addr) {
            listed = true;
        }
        while (*p && *p != ',') ++p;
        if (*p == ',') ++p;
    }
    return all || listed;
}

void jump(u32 from, void* to) {
    unsigned long old;
    u8* p = reinterpret_cast<u8*>(from);
    VirtualProtect(p, 5, 0x40 /* PAGE_EXECUTE_READWRITE */, &old);
    p[0] = 0xe9;
    const u32 rel = reinterpret_cast<u32>(to) - (from + 5);
    __builtin_memcpy(p + 1, &rel, 4);
    VirtualProtect(p, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 5);
}

}  // namespace

extern "C" {
__declspec(dllexport) int __cdecl pxgame_install(const char* which, void (*log)(const char*)) {
    int n = 0;
    // Built for one release's program (src/pxgame/build.sh sets PUX_EXE_STAMP from the
    // disc's exe, 10.4.2): in another its addresses would patch the wrong code.
    {
        const u8* image = reinterpret_cast<const u8*>(0x400000);
        const u32 stamp = *reinterpret_cast<const u32*>(image + *reinterpret_cast<const u32*>(image + 0x3c) + 8);
        if (stamp != PUX_EXE_STAMP) {
            char line[120];
            wsprintfA(line, "PXGAME: pxgame.dll is for the program stamped %08x, this one is %08x: nothing substituted\r\n",
                      u32(PUX_EXE_STAMP), stamp);
            log(line);
            return 0;
        }
    }
    struct Table {
        const Entry* first;
        unsigned n;
    };
#define SUBST_TABLE(t) {t, sizeof t / sizeof t[0]},
    const Table tables[] = {{kTable, sizeof kTable / sizeof kTable[0]},
#ifdef PUX_PUE1
#include "subst-pue1/tables.inc"
#elif defined(PUX_PUE2)
#include "subst-pue2/tables.inc"
#else
#include "subst/tables.inc"
#endif
    };
#undef SUBST_TABLE
    for (const Table& t : tables)
    for (const Entry* ep = t.first; ep != t.first + t.n; ++ep) {
        const Entry& e = *ep;
        if (!e.addr || !chosen(which, e.addr)) continue;  // (a variant's empty kTable: a null entry)
        jump(e.addr, e.fn);
        char line[100];
        wsprintfA(line, "PXGAME: 0x%x %s -> ours\r\n", e.addr, e.name);
        log(line);
        ++n;
    }
    return n;
}
BOOL __stdcall DllMainCRTStartup(void*, unsigned long, void*) { return 1; }
// The compiler's x87 control-word helpers are not needed (no float-to-int casts yet).
int _fltused = 0;
}
