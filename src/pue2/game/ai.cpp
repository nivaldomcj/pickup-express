// The native vtables of the computer drivers (ai.h): our functions in the
// original's slot order. In the substitution build the objects keep the
// original's vtables.
#include "game/game.h"
#include "game/ai.h"

#ifndef PUX_SUBST
#include <cstdio>
#include <cstdlib>

namespace pux::pue2::game {
namespace {
// _purecall (0x43b3d0): the Driver's slots 3 (reset) and 4 (think).
[[noreturn]] void PUX_THISCALL ai_purecall(void*) {
    std::fprintf(stderr, "pure virtual call (Pickup.exe 0x43b3d0)\n");
    std::abort();
}
template <class F>
void* fp(F f) {
    return ::pux::pue2::game::slot(f);  // checked: thiscall in the 32-bit builds
}
}  // namespace

namespace vt {
void* const kDriver[7] = {
    fp(&driver_vdelete_0x40a680), fp(&ret_this_0x4289c0), fp(&ret0_0x40a670), fp(&ai_purecall), fp(&ai_purecall),
    fp(&driver_bump_0x40ab10<pux::cc::Real>), fp(&driver_touch_0x40ac80<pux::cc::Real>),
};
void* const kThunderAi[7] = {
    fp(&thunderai_vdelete_0x40adf0), fp(&ret_this_0x4289c0), fp(&ret0_0x40a670), fp(&thunderai_reset_0x40ae20),
    fp(&thunderai_think_0x40ae50<pux::cc::Real>), fp(&driver_bump_0x40ab10<pux::cc::Real>), fp(&driver_touch_0x40ac80<pux::cc::Real>),
};
void* const kDemoAi[7] = {
    fp(&demoai_vdelete_0x40bbf0), fp(&ret_this_0x4289c0), fp(&ret0_0x40a670), fp(&demoai_reset_0x40bc20),
    fp(&demoai_think_0x40bd10<pux::cc::Real>), fp(&driver_bump_0x40ab10<pux::cc::Real>), fp(&driver_touch_0x40ac80<pux::cc::Real>),
};
void* const kDeliveryAi[7] = {
    fp(&deliveryai_vdelete_0x40c580), fp(&ret_this_0x4289c0), fp(&ret0_0x40a670), fp(&deliveryai_reset_0x40c5b0),
    fp(&deliveryai_think_0x40c980<pux::cc::Real>), fp(&driver_bump_0x40ab10<pux::cc::Real>), fp(&driver_touch_0x40ac80<pux::cc::Real>),
};
void* const kFormulaAi[7] = {
    fp(&formulaai_vdelete_0x40d310), fp(&ret_this_0x4289c0), fp(&ret0_0x40a670), fp(&formulaai_reset_0x40d340),
    fp(&formulaai_think_0x40d360<pux::cc::Real>), fp(&driver_bump_0x40ab10<pux::cc::Real>), fp(&driver_touch_0x40ac80<pux::cc::Real>),
};
}  // namespace vt
}  // namespace pux::pue2::game
#endif
