// The native vtables of the computer drivers (ai.h): our functions in the
// original's slot order. In the substitution build the objects keep the
// original's vtables.
#include "game/game.h"
#include "game/ai.h"

#ifndef PUX_SUBST
#include <cstdio>
#include <cstdlib>

namespace pux::pue1::game {
namespace {
// _purecall (0x43b950): the Driver's slots 3 (reset) and 4 (think).
[[noreturn]] void PUX_THISCALL ai_purecall(void*) {
    std::fprintf(stderr, "pure virtual call (Pickup.exe 0x43b950)\n");
    std::abort();
}
template <class F>
void* fp(F f) {
    return ::pux::pue1::game::slot(f);  // checked: thiscall in the 32-bit builds
}
}  // namespace

namespace vt {
void* const kDriver[7] = {
    fp(&driver_vdelete_0x40a730), fp(&ret_this_0x42acf0), fp(&ret0_0x4116b0), fp(&ai_purecall), fp(&ai_purecall),
    fp(&driver_bump_0x40ac00<pux::cc::Real>), fp(&driver_touch_0x40ada0<pux::cc::Real>),
};
void* const kThunderAi[7] = {
    fp(&thunderai_vdelete_0x40af20), fp(&ret_this_0x42acf0), fp(&ret0_0x4116b0), fp(&thunderai_reset_0x40af50),
    fp(&thunderai_think_0x40af80<pux::cc::Real>), fp(&driver_bump_0x40ac00<pux::cc::Real>), fp(&driver_touch_0x40ada0<pux::cc::Real>),
};
void* const kDemoAi[7] = {
    fp(&demoai_vdelete_0x40bd30), fp(&ret_this_0x42acf0), fp(&ret0_0x4116b0), fp(&demoai_reset_0x40bd60),
    fp(&demoai_think_0x40be50<pux::cc::Real>), fp(&driver_bump_0x40ac00<pux::cc::Real>), fp(&driver_touch_0x40ada0<pux::cc::Real>),
};
void* const kDeliveryAi[7] = {
    fp(&deliveryai_vdelete_0x40c6f0), fp(&ret_this_0x42acf0), fp(&ret0_0x4116b0), fp(&deliveryai_reset_0x40c720),
    fp(&deliveryai_think_0x40cae0<pux::cc::Real>), fp(&driver_bump_0x40ac00<pux::cc::Real>), fp(&driver_touch_0x40ada0<pux::cc::Real>),
};
void* const kFormulaAi[7] = {
    fp(&formulaai_vdelete_0x40d460), fp(&ret_this_0x42acf0), fp(&ret0_0x4116b0), fp(&formulaai_reset_0x40d490),
    fp(&formulaai_think_0x40d4b0<pux::cc::Real>), fp(&driver_bump_0x40ac00<pux::cc::Real>), fp(&driver_touch_0x40ada0<pux::cc::Real>),
};
}  // namespace vt
}  // namespace pux::pue1::game
#endif
