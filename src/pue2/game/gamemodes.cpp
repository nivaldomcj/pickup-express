// The AI's frame-time call as the game modes make it (gamemodes.h, "The AI
// think methods").
#include "game/gamemodes.h"
#include "game/game.h"

namespace pux::pue2::game {

#ifdef PUX_SUBST
// EDI as the main loop had it, stored by the entry thunks of the frame tick
// (pxgame.cpp) and of each mode frame function (subst/modes.inc).
extern "C" u32 pux_loop_edi;
u32 mode_frame_edi() { return pux_loop_edi; }

// fn(obj, arg): thiscall, one dword argument (the callee pops it), with
// `above` as the dword right above the argument, where the original's mode
// frame functions have their saved EDI and the AI reads it ([esp+0x18c] in
// the think methods: 0x178 of locals, three pushes, the return address, the
// argument).
extern "C" __declspec(naked) void __cdecl pux_call_above(void* /*fn*/, void* /*obj*/, u32 /*arg*/, u32 /*above*/) {
    __asm {
        push dword ptr [esp + 16]
        push dword ptr [esp + 16]
        mov ecx, dword ptr [esp + 16]
        call dword ptr [esp + 12]
        add esp, 4
        ret
    }
}

void ai_think(void* driver, Game* g) { pux_call_above(vslot(driver, 4), driver, at<u32>(g, gm::kFrameSeconds), mode_frame_edi()); }
#else
// The value the AI reads natively, until its port takes it as an input: 4,
// as in every call recorded (docs/dev/replay.md).
u32 mode_frame_edi() { return 4; }

void ai_think(void* driver, Game* g) { vcall(driver, 4, at<float>(g, gm::kFrameSeconds)); }
#endif

}  // namespace pux::pue2::game
