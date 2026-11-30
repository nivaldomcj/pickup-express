// The computer drivers (src/game/ai.h): the substitutes, with the originals'
// conventions (thiscall; the x87 values in long double). The think methods
// (slot 4) take the frame time, their only argument, as the original's do
// (ai.h: they read no stray stack value).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/ai.h"
namespace {

using X87ai = long double;

void* PUX_THISCALL s_0x40a610(void* d, Game* g) { return driver_ctor_0x40a610(d, g); }
void* PUX_THISCALL s_0x40a690(void* d, u32 flags) { return driver_vdelete_0x40a690(d, flags); }
void PUX_THISCALL s_0x40a6f0(void* d) { driver_dtor_0x40a6f0(d); }
int32_t PUX_THISCALL s_0x40a730(void* d) { return driver_free_characters_0x40a730(d); }
void* PUX_THISCALL s_0x40a780(void* d, int32_t n) { return driver_free_character_0x40a780(d, n); }
int32_t PUX_THISCALL s_0x40a7e0(void* d) { return driver_free_vehicle_types_0x40a7e0(d); }
void* PUX_THISCALL s_0x40a850(void* d, int32_t n) { return driver_free_vehicle_type_0x40a850(d, n); }
void PUX_THISCALL s_0x40a8c0(void* d) { driver_setup_0x40a8c0(d); }
void PUX_THISCALL s_0x40ab20(void* d, void* o) { driver_bump_0x40ab20<X87ai>(d, o); }
void PUX_THISCALL s_0x40ac90(void* d, void* o) { driver_touch_0x40ac90<X87ai>(d, o); }
void* PUX_THISCALL s_0x40adb0(void* d, Game* g) { return thunderai_ctor_0x40adb0(d, g); }
void* PUX_THISCALL s_0x40ae00(void* d, u32 flags) { return thunderai_vdelete_0x40ae00(d, flags); }
void PUX_THISCALL s_0x40ae30(void* d) { thunderai_reset_0x40ae30(d); }
void PUX_THISCALL s_0x40ae60(void* d, float dt) { thunderai_think_0x40ae60<X87ai>(d, dt); }
void* PUX_THISCALL s_0x40bde0(void* d, Game* g) { return demoai_ctor_0x40bde0(d, g); }
void* PUX_THISCALL s_0x40be20(void* d, u32 flags) { return demoai_vdelete_0x40be20(d, flags); }
void PUX_THISCALL s_0x40be50(void* d) { demoai_reset_0x40be50(d); }
void PUX_THISCALL s_0x40be80(void* d) { demoai_setup_0x40be80(d); }
void PUX_THISCALL s_0x40bf40(void* d, float dt) { demoai_think_0x40bf40<X87ai>(d, dt); }
void* PUX_THISCALL s_0x40c800(void* d, Game* g) { return deliveryai_ctor_0x40c800(d, g); }
void* PUX_THISCALL s_0x40c880(void* d, u32 flags) { return deliveryai_vdelete_0x40c880(d, flags); }
void PUX_THISCALL s_0x40c8b0(void* d) { deliveryai_reset_0x40c8b0(d); }
u8 PUX_THISCALL s_0x40c910(void* d, const CcCoord3d* p, CcCoord3d** target, float* best) {
    return deliveryai_nearest_package_0x40c910<X87ai>(d, p, target, best) ? 1 : 0;
}
int32_t PUX_THISCALL s_0x40c9f0(void* d, const CcCoord3d* p) { return deliveryai_choose_target_0x40c9f0<X87ai>(d, p); }
void PUX_THISCALL s_0x40cc60(void* d) { deliveryai_retarget_0x40cc60(d); }
void PUX_THISCALL s_0x40cc80(void* d, float dt) { deliveryai_think_0x40cc80<X87ai>(d, dt); }
void* PUX_THISCALL s_0x40d5d0(void* d, Game* g) { return formulaai_ctor_0x40d5d0(d, g); }
void* PUX_THISCALL s_0x40d610(void* d, u32 flags) { return formulaai_vdelete_0x40d610(d, flags); }
void PUX_THISCALL s_0x40d640(void* d) { formulaai_reset_0x40d640(d); }
void PUX_THISCALL s_0x40d660(void* d, float dt) { formulaai_think_0x40d660<X87ai>(d, dt); }
void PUX_THISCALL s_0x41cbc0(Game* g) { game_create_drivers_0x41cbc0(g); }

#define AI(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_ai[] = {
    AI(0x40a610, "Driver ctor"),
    AI(0x40a690, "Driver delete"),
    AI(0x40a6f0, "Driver dtor"),
    AI(0x40a730, "Driver: free characters"),
    AI(0x40a780, "Driver: n-th free character"),
    AI(0x40a7e0, "Driver: free vehicle types"),
    AI(0x40a850, "Driver: n-th free vehicle type"),
    AI(0x40a8c0, "Driver setup"),
    AI(0x40ab20, "Driver bump (slot 5)"),
    AI(0x40ac90, "Driver touch (slot 6)"),
    AI(0x40adb0, "ThunderRaceAI ctor"),
    AI(0x40ae00, "ThunderRaceAI delete"),
    AI(0x40ae30, "ThunderRaceAI reset"),
    AI(0x40ae60, "ThunderRaceAI think"),
    AI(0x40bde0, "DemoAI ctor"),
    AI(0x40be20, "DemoAI delete"),
    AI(0x40be50, "DemoAI reset"),
    AI(0x40be80, "DemoAI setup"),
    AI(0x40bf40, "DemoAI think"),
    AI(0x40c800, "DeliveryAI ctor"),
    AI(0x40c880, "DeliveryAI delete"),
    AI(0x40c8b0, "DeliveryAI reset"),
    AI(0x40c910, "DeliveryAI nearest package"),
    AI(0x40c9f0, "DeliveryAI choose target"),
    AI(0x40cc60, "DeliveryAI retarget"),
    AI(0x40cc80, "DeliveryAI think"),
    AI(0x40d5d0, "FormulaAI ctor"),
    AI(0x40d610, "FormulaAI delete"),
    AI(0x40d640, "FormulaAI reset"),
    AI(0x40d660, "FormulaAI think"),
    AI(0x41cbc0, "create the race's drivers"),
};
#undef AI
