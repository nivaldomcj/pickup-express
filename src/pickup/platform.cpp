// The sys:: functions of the standalone Pickup.exe (PUX_STANDALONE) that are
// not a single Win32 call (those are inline in src/game/sys.h): the game's
// debug log and, until CD music (milestone 6), the CD mixer and MCI as the
// native build has them (src/game/sys.cpp).
#include "game/game.h"
#include "game/sys.h"

extern "C" int __cdecl _vsnprintf(char*, unsigned, const char*, __builtin_va_list);

namespace pux::game::sys {

// 0x4147e0 is not ported yet: as natively, the line goes out only when
// PUX_LOG is set, here to the debugger (OutputDebugStringA; DebugView shows
// it).
}  // namespace pux::game::sys
extern "C" {
struct FILE;
FILE* __cdecl fopen(const char*, const char*);
int __cdecl fputs(const char*, FILE*);
int __cdecl fflush(FILE*);
}
namespace pux::game::sys {
void log(void*, const char* fmt, ...) {
    static int on = -1;
    if (on < 0) {
        char v[4];
        on = GetEnvironmentVariableA("PUX_LOG", v, sizeof v) != 0;
    }
    if (!on) return;
    char line[0x500];
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    const int n = _vsnprintf(line, sizeof line - 2, fmt, ap);
    __builtin_va_end(ap);
    const unsigned end = n < 0 || n > int(sizeof line - 2) ? sizeof line - 2 : unsigned(n);
    line[end] = '\n';
    line[end + 1] = 0;
    OutputDebugStringA(line);
    // Also to pickup.log beside the exe (the current folder): readable without a debugger.
    static FILE* f = fopen("pickup.log", "w");
    if (f) fputs(line, f), fflush(f);
}

namespace {
u32 g_mixer_value = 0xffff;
}
u32 mixer_set_details(u32, MixerDetails* d, u32) {
    g_mixer_value = *d->value;
    return 0;
}
u32 mixer_get_details(u32, MixerDetails* d, u32) {
    *d->value = g_mixer_value;
    return 0;
}
u32 mci_send_command(u32, u32, u32, void*) { return 0; }

}  // namespace pux::game::sys
