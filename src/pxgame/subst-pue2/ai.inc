// PUE2's substitutes of this area: PT-BR's src/pxgame/subst/ai.inc
// by tools/re/pue1_subst.py --release pue2, with PUE2's addresses and only the
// functions ported for PUE2; 31 of PT-BR's 31.
// The computer drivers (src/game/ai.h): the substitutes, with the originals'
// conventions (thiscall; the x87 values in long double). The think methods
// (slot 4) take the frame time, their only argument, as the original's do
// (ai.h: they read no stray stack value).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/ai.h"
namespace {

using X87ai = long double;

void* PUX_THISCALL s_0x40a600(void* d, Game* g) { return driver_ctor_0x40a600(d, g); }
void* PUX_THISCALL s_0x40a680(void* d, u32 flags) { return driver_vdelete_0x40a680(d, flags); }
void PUX_THISCALL s_0x40a6e0(void* d) { driver_dtor_0x40a6e0(d); }
int32_t PUX_THISCALL s_0x40a720(void* d) { return driver_free_characters_0x40a720(d); }
void* PUX_THISCALL s_0x40a770(void* d, int32_t n) { return driver_free_character_0x40a770(d, n); }
int32_t PUX_THISCALL s_0x40a7d0(void* d) { return driver_free_vehicle_types_0x40a7d0(d); }
void* PUX_THISCALL s_0x40a840(void* d, int32_t n) { return driver_free_vehicle_type_0x40a840(d, n); }
void PUX_THISCALL s_0x40a8b0(void* d) { driver_setup_0x40a8b0(d); }
void PUX_THISCALL s_0x40ab10(void* d, void* o) { driver_bump_0x40ab10<X87ai>(d, o); }
void PUX_THISCALL s_0x40ac80(void* d, void* o) { driver_touch_0x40ac80<X87ai>(d, o); }
void* PUX_THISCALL s_0x40ada0(void* d, Game* g) { return thunderai_ctor_0x40ada0(d, g); }
void* PUX_THISCALL s_0x40adf0(void* d, u32 flags) { return thunderai_vdelete_0x40adf0(d, flags); }
void PUX_THISCALL s_0x40ae20(void* d) { thunderai_reset_0x40ae20(d); }
void PUX_THISCALL s_0x40ae50(void* d, float dt) { thunderai_think_0x40ae50<X87ai>(d, dt); }
void* PUX_THISCALL s_0x40bbb0(void* d, Game* g) { return demoai_ctor_0x40bbb0(d, g); }
void* PUX_THISCALL s_0x40bbf0(void* d, u32 flags) { return demoai_vdelete_0x40bbf0(d, flags); }
void PUX_THISCALL s_0x40bc20(void* d) { demoai_reset_0x40bc20(d); }
void PUX_THISCALL s_0x40bc50(void* d) { demoai_setup_0x40bc50(d); }
void PUX_THISCALL s_0x40bd10(void* d, float dt) { demoai_think_0x40bd10<X87ai>(d, dt); }
void* PUX_THISCALL s_0x40c500(void* d, Game* g) { return deliveryai_ctor_0x40c500(d, g); }
void* PUX_THISCALL s_0x40c580(void* d, u32 flags) { return deliveryai_vdelete_0x40c580(d, flags); }
void PUX_THISCALL s_0x40c5b0(void* d) { deliveryai_reset_0x40c5b0(d); }
u8 PUX_THISCALL s_0x40c610(void* d, const CcCoord3d* p, CcCoord3d** target, float* best) {
    return deliveryai_nearest_package_0x40c610<X87ai>(d, p, target, best) ? 1 : 0;
}
int32_t PUX_THISCALL s_0x40c6f0(void* d, const CcCoord3d* p) { return deliveryai_choose_target_0x40c6f0<X87ai>(d, p); }
void PUX_THISCALL s_0x40c960(void* d) { deliveryai_retarget_0x40c960(d); }
void PUX_THISCALL s_0x40c980(void* d, float dt) { deliveryai_think_0x40c980<X87ai>(d, dt); }
void* PUX_THISCALL s_0x40d2d0(void* d, Game* g) { return formulaai_ctor_0x40d2d0(d, g); }
void* PUX_THISCALL s_0x40d310(void* d, u32 flags) { return formulaai_vdelete_0x40d310(d, flags); }
void PUX_THISCALL s_0x40d340(void* d) { formulaai_reset_0x40d340(d); }
void PUX_THISCALL s_0x40d360(void* d, float dt) { formulaai_think_0x40d360<X87ai>(d, dt); }
void PUX_THISCALL s_0x41c190(Game* g) { game_create_drivers_0x41c190(g); }

#define AI(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_ai[] = {
    AI(0x40a600, "Driver ctor"),
    AI(0x40a680, "Driver delete"),
    AI(0x40a6e0, "Driver dtor"),
    AI(0x40a720, "Driver: free characters"),
    AI(0x40a770, "Driver: n-th free character"),
    AI(0x40a7d0, "Driver: free vehicle types"),
    AI(0x40a840, "Driver: n-th free vehicle type"),
    AI(0x40a8b0, "Driver setup"),
    AI(0x40ab10, "Driver bump (slot 5)"),
    AI(0x40ac80, "Driver touch (slot 6)"),
    AI(0x40ada0, "ThunderRaceAI ctor"),
    AI(0x40adf0, "ThunderRaceAI delete"),
    AI(0x40ae20, "ThunderRaceAI reset"),
    AI(0x40ae50, "ThunderRaceAI think"),
    AI(0x40bbb0, "DemoAI ctor"),
    AI(0x40bbf0, "DemoAI delete"),
    AI(0x40bc20, "DemoAI reset"),
    AI(0x40bc50, "DemoAI setup"),
    AI(0x40bd10, "DemoAI think"),
    AI(0x40c500, "DeliveryAI ctor"),
    AI(0x40c580, "DeliveryAI delete"),
    AI(0x40c5b0, "DeliveryAI reset"),
    AI(0x40c610, "DeliveryAI nearest package"),
    AI(0x40c6f0, "DeliveryAI choose target"),
    AI(0x40c960, "DeliveryAI retarget"),
    AI(0x40c980, "DeliveryAI think"),
    AI(0x40d2d0, "FormulaAI ctor"),
    AI(0x40d310, "FormulaAI delete"),
    AI(0x40d340, "FormulaAI reset"),
    AI(0x40d360, "FormulaAI think"),
    AI(0x41c190, "create the race's drivers"),
};
#undef AI
