// The sys:: functions of the standalone Pickup.exe (PUX_STANDALONE) that are
// not a single Win32 call (those are inline in src/game/sys.h): the game's
// log (the console's lines) and, until CD music (milestone 6), the CD mixer and MCI as the
// native build has them (src/game/sys.cpp).
#include "game/game.h"
#include "game/sys.h"

extern "C" int __cdecl _vsnprintf(char*, unsigned, const char*, __builtin_va_list);

namespace pux::game {
void game_log_line_0x4147e0(void* game, const char* text);  // startup.h
}
extern "C" {
struct FILE;
FILE* __cdecl fopen(const char*, const char*);
int __cdecl fputs(const char*, FILE*);
int __cdecl fflush(FILE*);
}
namespace pux::game::sys {
// 0x4147e0: the line formatted into 0x100 bytes as the original's vsprintf
// buffer, then the console's (game_log_line_0x4147e0). With PUX_LOG set,
// also to the debugger (OutputDebugStringA; DebugView shows it) and to
// pickup.log beside the exe (the current folder), readable without one.
void log(void* game, const char* fmt, ...) {
    char text[0x100];
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    const int n = _vsnprintf(text, sizeof text - 1, fmt, ap);
    __builtin_va_end(ap);
    text[n < 0 || n > int(sizeof text - 1) ? sizeof text - 1 : unsigned(n)] = 0;
    if (game) game_log_line_0x4147e0(game, text);
    static int on = -1;
    if (on < 0) {
        char v[4];
        on = GetEnvironmentVariableA("PUX_LOG", v, sizeof v) != 0;
    }
    if (!on) return;
    char line[0x102];
    const unsigned len = static_cast<unsigned>(__builtin_strlen(text));
    __builtin_memcpy(line, text, len);
    line[len] = '\n';
    line[len + 1] = 0;
    OutputDebugStringA(line);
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
u32 mixer_get_line_info(u32, void*, u32) { return 6; }      // MMSYSERR_NODRIVER: no CD line
u32 mixer_get_line_controls(u32, void*, u32) { return 6; }
u32 mci_send_command(u32, u32, u32, void*) { return 0x101; }  // MCIERR_INVALID_DEVICE_ID: no CD device

}  // namespace pux::game::sys
