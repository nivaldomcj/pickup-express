// PUE1's substitutes of this area (ROADMAP 10.4.5): PT-BR's src/pxgame/subst/ai.inc
// by tools/re/pue1_subst.py, with PUE1's addresses and only the functions
// ported for PUE1 (docs/port/pue1.md); 31 of PT-BR's 31.
// The computer drivers (src/game/ai.h): the substitutes, with the originals'
// conventions (thiscall; the x87 values in long double). The think methods
// (slot 4) take the frame time, their only argument, as the original's do
// (ai.h: they read no stray stack value).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/ai.h"
namespace {

using X87ai = long double;

void* PUX_THISCALL s_0x40a6c0(void* d, Game* g) { return driver_ctor_0x40a6c0(d, g); }
void* PUX_THISCALL s_0x40a730(void* d, u32 flags) { return driver_vdelete_0x40a730(d, flags); }
void PUX_THISCALL s_0x40a790(void* d) { driver_dtor_0x40a790(d); }
int32_t PUX_THISCALL s_0x40a7d0(void* d) { return driver_free_characters_0x40a7d0(d); }
void* PUX_THISCALL s_0x40a830(void* d, int32_t n) { return driver_free_character_0x40a830(d, n); }
int32_t PUX_THISCALL s_0x40a8a0(void* d) { return driver_free_vehicle_types_0x40a8a0(d); }
void* PUX_THISCALL s_0x40a910(void* d, int32_t n) { return driver_free_vehicle_type_0x40a910(d, n); }
void PUX_THISCALL s_0x40a990(void* d) { driver_setup_0x40a990(d); }
void PUX_THISCALL s_0x40ac00(void* d, void* o) { driver_bump_0x40ac00<X87ai>(d, o); }
void PUX_THISCALL s_0x40ada0(void* d, void* o) { driver_touch_0x40ada0<X87ai>(d, o); }
void* PUX_THISCALL s_0x40aed0(void* d, Game* g) { return thunderai_ctor_0x40aed0(d, g); }
void* PUX_THISCALL s_0x40af20(void* d, u32 flags) { return thunderai_vdelete_0x40af20(d, flags); }
void PUX_THISCALL s_0x40af50(void* d) { thunderai_reset_0x40af50(d); }
void PUX_THISCALL s_0x40af80(void* d, float dt) { thunderai_think_0x40af80<X87ai>(d, dt); }
void* PUX_THISCALL s_0x40bcf0(void* d, Game* g) { return demoai_ctor_0x40bcf0(d, g); }
void* PUX_THISCALL s_0x40bd30(void* d, u32 flags) { return demoai_vdelete_0x40bd30(d, flags); }
void PUX_THISCALL s_0x40bd60(void* d) { demoai_reset_0x40bd60(d); }
void PUX_THISCALL s_0x40bd90(void* d) { demoai_setup_0x40bd90(d); }
void PUX_THISCALL s_0x40be50(void* d, float dt) { demoai_think_0x40be50<X87ai>(d, dt); }
void* PUX_THISCALL s_0x40c670(void* d, Game* g) { return deliveryai_ctor_0x40c670(d, g); }
void* PUX_THISCALL s_0x40c6f0(void* d, u32 flags) { return deliveryai_vdelete_0x40c6f0(d, flags); }
void PUX_THISCALL s_0x40c720(void* d) { deliveryai_reset_0x40c720(d); }
u8 PUX_THISCALL s_0x40c780(void* d, const CcCoord3d* p, CcCoord3d** target, float* best) {
    return deliveryai_nearest_package_0x40c780<X87ai>(d, p, target, best) ? 1 : 0;
}
int32_t PUX_THISCALL s_0x40c860(void* d, const CcCoord3d* p) { return deliveryai_choose_target_0x40c860<X87ai>(d, p); }
void PUX_THISCALL s_0x40cac0(void* d) { deliveryai_retarget_0x40cac0(d); }
void PUX_THISCALL s_0x40cae0(void* d, float dt) { deliveryai_think_0x40cae0<X87ai>(d, dt); }
void* PUX_THISCALL s_0x40d420(void* d, Game* g) { return formulaai_ctor_0x40d420(d, g); }
void* PUX_THISCALL s_0x40d460(void* d, u32 flags) { return formulaai_vdelete_0x40d460(d, flags); }
void PUX_THISCALL s_0x40d490(void* d) { formulaai_reset_0x40d490(d); }
void PUX_THISCALL s_0x40d4b0(void* d, float dt) { formulaai_think_0x40d4b0<X87ai>(d, dt); }
void PUX_THISCALL s_0x41c4a0(Game* g) { game_create_drivers_0x41c4a0(g); }

#define AI(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_ai[] = {
    AI(0x40a6c0, "Driver ctor"),
    AI(0x40a730, "Driver delete"),
    AI(0x40a790, "Driver dtor"),
    AI(0x40a7d0, "Driver: free characters"),
    AI(0x40a830, "Driver: n-th free character"),
    AI(0x40a8a0, "Driver: free vehicle types"),
    AI(0x40a910, "Driver: n-th free vehicle type"),
    AI(0x40a990, "Driver setup"),
    AI(0x40ac00, "Driver bump (slot 5)"),
    AI(0x40ada0, "Driver touch (slot 6)"),
    AI(0x40aed0, "ThunderRaceAI ctor"),
    AI(0x40af20, "ThunderRaceAI delete"),
    AI(0x40af50, "ThunderRaceAI reset"),
    AI(0x40af80, "ThunderRaceAI think"),
    AI(0x40bcf0, "DemoAI ctor"),
    AI(0x40bd30, "DemoAI delete"),
    AI(0x40bd60, "DemoAI reset"),
    AI(0x40bd90, "DemoAI setup"),
    AI(0x40be50, "DemoAI think"),
    AI(0x40c670, "DeliveryAI ctor"),
    AI(0x40c6f0, "DeliveryAI delete"),
    AI(0x40c720, "DeliveryAI reset"),
    AI(0x40c780, "DeliveryAI nearest package"),
    AI(0x40c860, "DeliveryAI choose target"),
    AI(0x40cac0, "DeliveryAI retarget"),
    AI(0x40cae0, "DeliveryAI think"),
    AI(0x40d420, "FormulaAI ctor"),
    AI(0x40d460, "FormulaAI delete"),
    AI(0x40d490, "FormulaAI reset"),
    AI(0x40d4b0, "FormulaAI think"),
    AI(0x41c4a0, "create the race's drivers"),
};
#undef AI
