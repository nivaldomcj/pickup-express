// PUE2's substitutes of this area: PT-BR's src/pxgame/subst/modes.inc
// by tools/re/pue1_subst.py --release pue2, with PUE2's addresses and only the
// functions ported for PUE2; 19 of PT-BR's 19.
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

void PUX_THISCALL s_0x405280(Game* g) { mode4_enter_0x405280<X87>(g); }
void PUX_THISCALL s_0x405370_impl(Game* g) { mode4_frame_0x405370<X87>(g); }
void PUX_THISCALL s_0x4059a0(Game* g) { mode1_enter_0x4059a0<X87>(g); }
void PUX_THISCALL s_0x405ac0(Game* g) { mode1_leave_0x405ac0<X87>(g); }
void PUX_THISCALL s_0x405bd0_impl(Game* g) { mode1_frame_0x405bd0<X87>(g); }
void PUX_THISCALL s_0x406830(Game* g) { mode3_enter_0x406830<X87>(g); }
void PUX_THISCALL s_0x406960_impl(Game* g) { mode3_frame_0x406960<X87>(g); }
void PUX_THISCALL s_0x407440(Game* g) { mode2_enter_0x407440<X87>(g); }
void PUX_THISCALL s_0x407550(Game* g) { mode2_leave_0x407550(g); }
void PUX_THISCALL s_0x407610_impl(Game* g) { mode2_frame_0x407610<X87>(g); }
int64_t PUX_THISCALL s_0x423ba0(Game* g) { return race_time_0x423ba0(g); }
bool PUX_THISCALL s_0x41b4a0(Game* g, int32_t w, int32_t h) { return game_set_mode_0x41b4a0(g, w, h); }
void PUX_THISCALL s_0x41a1c0(Game* g) { state3_enter_0x41a1c0<X87>(g); }
void PUX_THISCALL s_0x41a320(Game* g) { state2_leave_0x41a320<X87>(g); }
void PUX_THISCALL s_0x41b2c0(Game* g) { state2_frame_0x41b2c0<X87>(g); }
void PUX_THISCALL s_0x4193e0(Game* g) { state1_enter_0x4193e0(g); }
void PUX_THISCALL s_0x41a540(Game* g) { state1_frame_0x41a540<X87>(g); }
void PUX_THISCALL s_0x419730(Game* g) { state2_enter_0x419730<X87>(g); }
void* PUX_THISCALL s_0x41a190(void* msg, u32 a, u32 type) { return st::msg_init_0x41a190(msg, a, type); }

}  // namespace
extern "C" __declspec(naked) void s_0x405370() {
    __asm {
        mov dword ptr [pux_loop_edi], edi
        jmp s_0x405370_impl
    }
}
extern "C" __declspec(naked) void s_0x405bd0() {
    __asm {
        mov dword ptr [pux_loop_edi], edi
        jmp s_0x405bd0_impl
    }
}
extern "C" __declspec(naked) void s_0x406960() {
    __asm {
        mov dword ptr [pux_loop_edi], edi
        jmp s_0x406960_impl
    }
}
extern "C" __declspec(naked) void s_0x407610() {
    __asm {
        mov dword ptr [pux_loop_edi], edi
        jmp s_0x407610_impl
    }
}
namespace {

const Entry kTable_modes[] = {
    {0x405280, reinterpret_cast<void*>(&s_0x405280), "enter the demo (mode 4)"},
    {0x405370, reinterpret_cast<void*>(&s_0x405370), "demo frame"},
    {0x4059a0, reinterpret_cast<void*>(&s_0x4059a0), "enter Delivery Express (mode 1)"},
    {0x405ac0, reinterpret_cast<void*>(&s_0x405ac0), "leave Delivery Express"},
    {0x405bd0, reinterpret_cast<void*>(&s_0x405bd0), "Delivery Express frame"},
    {0x406830, reinterpret_cast<void*>(&s_0x406830), "enter Thunder Race (mode 3)"},
    {0x406960, reinterpret_cast<void*>(&s_0x406960), "Thunder Race frame"},
    {0x407440, reinterpret_cast<void*>(&s_0x407440), "enter Formula Express (mode 2)"},
    {0x407550, reinterpret_cast<void*>(&s_0x407550), "leave Formula Express"},
    {0x407610, reinterpret_cast<void*>(&s_0x407610), "Formula Express frame"},
    {0x423ba0, reinterpret_cast<void*>(&s_0x423ba0), "race time limit"},
    {0x41b4a0, reinterpret_cast<void*>(&s_0x41b4a0), "set the screen mode"},
    {0x41a1c0, reinterpret_cast<void*>(&s_0x41a1c0), "enter state 3 (race)"},
    {0x41a320, reinterpret_cast<void*>(&s_0x41a320), "leave state 2"},
    {0x41b2c0, reinterpret_cast<void*>(&s_0x41b2c0), "state 2 frame"},
    {0x4193e0, reinterpret_cast<void*>(&s_0x4193e0), "enter state 1 (menus)"},
    {0x41a540, reinterpret_cast<void*>(&s_0x41a540), "state 1 frame"},
    {0x419730, reinterpret_cast<void*>(&s_0x419730), "enter state 2"},
    {0x41a190, reinterpret_cast<void*>(&s_0x41a190), "message 0x50 init"},
};
