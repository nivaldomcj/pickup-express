// PUE1's substitutes from pxgame.cpp's own table of PT-BR's (the clock, the frame tick and
// their first helpers; ROADMAP 10.4.5): the ones reviewed for PUE1 and ready (their
// callees reviewed: tools/re/pue1_ready.py). The frame tick and the clock's tick come
// when everything under them is.
}  // namespace
#include "game/clock.h"
#include "game/modes.h"
#include "game/frontend.h"
#include "game/settings.h"
#include "game/frame.h"
namespace {

}  // namespace
// The tick's entry keeps the caller's EDI and ESI (clock.h, clock::stray_edi), then
// runs the port with the stack as it came.
extern "C" u32 pux_tick_edi = 0, pux_tick_esi = 0;
namespace {
void PUX_THISCALL s_0x41c6b0(Game* g) { clock_reset(g); }
void PUX_THISCALL s_0x41c790_impl(Game* g, bool paused) {
    clock::stray_edi = pux_tick_edi;
    clock::stray_esi = pux_tick_esi;
    clock_tick<long double>(g, paused);
}
void PUX_THISCALL s_0x4069d0(Game* g) { mode3_leave(g); }
void PUX_THISCALL s_0x419630_impl(Game* g) {
    frame::caller_edi = pux_loop_edi;
    frame_tick<long double>(g);
}
void PUX_THISCALL s_0x42b720(void* d, float s) { driver_restart<long double>(d, s); }
void PUX_THISCALL s_0x405390(Game* g) { mode4_leave(g); }
void PUX_THISCALL s_0x428e20(void* o) { obj_0x428e20(o); }
void PUX_THISCALL s_0x408930(void* o) { obj_0x408930(o); }
void PUX_THISCALL s_0x4288e0(Game* g) { game_0x4288e0(g); }
// cdecl (settings, format, ...): PUE1's lock (the map pairs it with nothing: its shape changed)
void PUX_CDECL s_0x40f400(void* c, const char* fmt, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    config_lock_0x40f400(c, fmt, ap);
    __builtin_va_end(ap);
}
void PUX_THISCALL s_0x4273c0(Game* g) { frontend_backdrop_0x4273c0<pux::cc::Real>(g); }  // PUE1 only

}  // namespace
extern "C" __declspec(naked) void s_0x41c790() {
    __asm {
        mov dword ptr [pux_tick_edi], edi
        mov dword ptr [pux_tick_esi], esi
        jmp s_0x41c790_impl
    }
}
// The frame tick's entry keeps the main loop's EDI for the mode frame functions
// (pending.cpp, PENDING_LOOP_EDI), as PT-BR's (pxgame.cpp).
extern "C" __declspec(naked) void s_0x419630() {
    __asm {
        mov dword ptr [pux_loop_edi], edi
        jmp s_0x419630_impl
    }
}
namespace {

const Entry kTable_core[] = {
    {0x41c6b0, reinterpret_cast<void*>(&s_0x41c6b0), "clock reset"},
    {0x41c790, reinterpret_cast<void*>(&s_0x41c790), "clock tick"},
    {0x419630, reinterpret_cast<void*>(&s_0x419630), "frame tick"},
    {0x42b720, reinterpret_cast<void*>(&s_0x42b720), "driver restart"},
    {0x4069d0, reinterpret_cast<void*>(&s_0x4069d0), "leave Thunder Race"},
    {0x405390, reinterpret_cast<void*>(&s_0x405390), "leave mode 4"},
    {0x428e20, reinterpret_cast<void*>(&s_0x428e20), "frontend object +0x50 = 0"},
    {0x408930, reinterpret_cast<void*>(&s_0x408930), "free list +0x78"},
    {0x4288e0, reinterpret_cast<void*>(&s_0x4288e0), "release frontend images"},
    {0x4273c0, reinterpret_cast<void*>(&s_0x4273c0), "quit screen backdrop"},
    {0x40f400, reinterpret_cast<void*>(&s_0x40f400), "settings: lock an item"},
};
