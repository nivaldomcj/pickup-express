// PUE2's substitutes from pxgame.cpp's own table of PT-BR's (the clock, the frame tick and
// their first helpers; ROADMAP 10.5.6): the ones reviewed for PUE2 and ready (their
// callees reviewed: tools/re/pue1_ready.py --release pue2). PUE2's clock functions are
// PT-BR's but for the game object's offsets (no stray EDI/ESI as PUE1's: clock.h is
// PT-BR's). The frame tick and the driver restart came last, with everything under them.
}  // namespace
#include "game/clock.h"
#include "game/modes.h"
#include "game/frontend.h"
#include "game/frame.h"
namespace {

void PUX_THISCALL s_0x41c3a0(Game* g) { clock_reset(g); }
void PUX_THISCALL s_0x41c480(Game* g, bool paused) { clock_tick<long double>(g, paused); }
void PUX_THISCALL s_0x406910(Game* g) { mode3_leave(g); }
void PUX_THISCALL s_0x4052f0(Game* g) { mode4_leave(g); }
void PUX_THISCALL s_0x428c00(void* o) { obj_0x428c00(o); }
void PUX_THISCALL s_0x4088a0(void* o) { obj_0x4088a0(o); }
void PUX_THISCALL s_0x4286b0(Game* g) { game_0x4286b0(g); }
void PUX_THISCALL s_0x419130_impl(Game* g) { frame_tick<long double>(g); }
void PUX_THISCALL s_0x42b4d0(void* d, float s) { driver_restart<long double>(d, s); }

}  // namespace
// The frame tick's entry keeps the main loop's EDI for the mode frame functions
// (pending.cpp, PENDING_LOOP_EDI), as PT-BR's (pxgame.cpp).
extern "C" __declspec(naked) void s_0x419130() {
    __asm {
        mov dword ptr [pux_loop_edi], edi
        jmp s_0x419130_impl
    }
}
namespace {

const Entry kTable_core[] = {
    {0x41c3a0, reinterpret_cast<void*>(&s_0x41c3a0), "clock reset"},
    {0x41c480, reinterpret_cast<void*>(&s_0x41c480), "clock tick"},
    {0x419130, reinterpret_cast<void*>(&s_0x419130), "frame tick"},
    {0x42b4d0, reinterpret_cast<void*>(&s_0x42b4d0), "driver restart"},
    {0x406910, reinterpret_cast<void*>(&s_0x406910), "leave Thunder Race"},
    {0x4052f0, reinterpret_cast<void*>(&s_0x4052f0), "leave mode 4"},
    {0x428c00, reinterpret_cast<void*>(&s_0x428c00), "frontend object +0x50 = 0"},
    {0x4088a0, reinterpret_cast<void*>(&s_0x4088a0), "free list +0x78"},
    {0x4286b0, reinterpret_cast<void*>(&s_0x4286b0), "release frontend images"},
};
