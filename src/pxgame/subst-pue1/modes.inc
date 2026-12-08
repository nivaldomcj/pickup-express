// PUE1's substitutes of this area (ROADMAP 10.4.5): PT-BR's src/pxgame/subst/modes.inc
// by tools/re/pue1_subst.py, with PUE1's addresses and only the functions
// ported for PUE1 (docs/port/pue1.md); 19 of PT-BR's 19.
// The game modes and the state machine's glue (src/game/gamemodes.h,
// states.h): the substitutes, with the originals' conventions (thiscall; the
// x87 values in long double).
//
// The mode frame functions' entries are naked thunks that keep the incoming
// EDI (the main loop's, as the original's tick leaves it) in pux_loop_edi
// before the port runs: the AI think methods they call read it from the
// stack (gamemodes.cpp, ai_think).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/states.h"
namespace {

using X87 = long double;

void PUX_THISCALL s_0x405330(Game* g) { mode4_enter_0x405330<X87>(g); }
void PUX_THISCALL s_0x405410_impl(Game* g) { mode4_frame_0x405410<X87>(g); }
void PUX_THISCALL s_0x405a60(Game* g) { mode1_enter_0x405a60<X87>(g); }
void PUX_THISCALL s_0x405b70(Game* g) { mode1_leave_0x405b70<X87>(g); }
void PUX_THISCALL s_0x405c70_impl(Game* g) { mode1_frame_0x405c70<X87>(g); }
void PUX_THISCALL s_0x406910(Game* g) { mode3_enter_0x406910<X87>(g); }
void PUX_THISCALL s_0x406a20_impl(Game* g) { mode3_frame_0x406a20<X87>(g); }
void PUX_THISCALL s_0x4074f0(Game* g) { mode2_enter_0x4074f0<X87>(g); }
void PUX_THISCALL s_0x4075e0(Game* g) { mode2_leave_0x4075e0(g); }
void PUX_THISCALL s_0x4076a0_impl(Game* g) { mode2_frame_0x4076a0<X87>(g); }
int64_t PUX_THISCALL s_0x423e60(Game* g) { return race_time_0x423e60(g); }
bool PUX_THISCALL s_0x41b7f0(Game* g, int32_t w, int32_t h) { return game_set_mode_0x41b7f0(g, w, h); }
void PUX_THISCALL s_0x41a600(Game* g) { state3_enter_0x41a600<X87>(g); }
void PUX_THISCALL s_0x41a760(Game* g) { state2_leave_0x41a760<X87>(g); }
void PUX_THISCALL s_0x41b610(Game* g) { state2_frame_0x41b610<X87>(g); }
void PUX_THISCALL s_0x4198e0(Game* g) { state1_enter_0x4198e0(g); }
void PUX_THISCALL s_0x41a920(Game* g) { state1_frame_0x41a920<X87>(g); }
void PUX_THISCALL s_0x419c40(Game* g) { state2_enter_0x419c40<X87>(g); }
void* PUX_THISCALL s_0x41a5d0(void* msg, u32 a, u32 type) { return st::msg_init_0x41a5d0(msg, a, type); }

}  // namespace
extern "C" __declspec(naked) void s_0x405410() {
    __asm {
        mov dword ptr [pux_loop_edi], edi
        jmp s_0x405410_impl
    }
}
extern "C" __declspec(naked) void s_0x405c70() {
    __asm {
        mov dword ptr [pux_loop_edi], edi
        jmp s_0x405c70_impl
    }
}
extern "C" __declspec(naked) void s_0x406a20() {
    __asm {
        mov dword ptr [pux_loop_edi], edi
        jmp s_0x406a20_impl
    }
}
extern "C" __declspec(naked) void s_0x4076a0() {
    __asm {
        mov dword ptr [pux_loop_edi], edi
        jmp s_0x4076a0_impl
    }
}
namespace {

const Entry kTable_modes[] = {
    {0x405330, reinterpret_cast<void*>(&s_0x405330), "enter the demo (mode 4)"},
    {0x405410, reinterpret_cast<void*>(&s_0x405410), "demo frame"},
    {0x405a60, reinterpret_cast<void*>(&s_0x405a60), "enter Delivery Express (mode 1)"},
    {0x405b70, reinterpret_cast<void*>(&s_0x405b70), "leave Delivery Express"},
    {0x405c70, reinterpret_cast<void*>(&s_0x405c70), "Delivery Express frame"},
    {0x406910, reinterpret_cast<void*>(&s_0x406910), "enter Thunder Race (mode 3)"},
    {0x406a20, reinterpret_cast<void*>(&s_0x406a20), "Thunder Race frame"},
    {0x4074f0, reinterpret_cast<void*>(&s_0x4074f0), "enter Formula Express (mode 2)"},
    {0x4075e0, reinterpret_cast<void*>(&s_0x4075e0), "leave Formula Express"},
    {0x4076a0, reinterpret_cast<void*>(&s_0x4076a0), "Formula Express frame"},
    {0x423e60, reinterpret_cast<void*>(&s_0x423e60), "race time limit"},
    {0x41b7f0, reinterpret_cast<void*>(&s_0x41b7f0), "set the screen mode"},
    {0x41a600, reinterpret_cast<void*>(&s_0x41a600), "enter state 3 (race)"},
    {0x41a760, reinterpret_cast<void*>(&s_0x41a760), "leave state 2"},
    {0x41b610, reinterpret_cast<void*>(&s_0x41b610), "state 2 frame"},
    {0x4198e0, reinterpret_cast<void*>(&s_0x4198e0), "enter state 1 (menus)"},
    {0x41a920, reinterpret_cast<void*>(&s_0x41a920), "state 1 frame"},
    {0x419c40, reinterpret_cast<void*>(&s_0x419c40), "enter state 2"},
    {0x41a5d0, reinterpret_cast<void*>(&s_0x41a5d0), "message 0x50 init"},
};
