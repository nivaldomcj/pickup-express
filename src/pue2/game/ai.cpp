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
// _purecall (0x43c9b0): the Driver's slots 3 (reset) and 4 (think).
[[noreturn]] void PUX_THISCALL ai_purecall(void*) {
    std::fprintf(stderr, "pure virtual call (Pickup.exe 0x43c9b0)\n");
    std::abort();
}
template <class F>
void* fp(F f) {
    return ::pux::pue2::game::slot(f);  // checked: thiscall in the 32-bit builds
}
}  // namespace

namespace vt {
void* const kDriver[7] = {
    fp(&driver_vdelete_0x40a690), fp(&ret_this_0x40a680), fp(&ret0_0x42bee0), fp(&ai_purecall), fp(&ai_purecall),
    fp(&driver_bump_0x40ab20<pux::cc::Real>), fp(&driver_touch_0x40ac90<pux::cc::Real>),
};
void* const kThunderAi[7] = {
    fp(&thunderai_vdelete_0x40ae00), fp(&ret_this_0x40a680), fp(&ret0_0x42bee0), fp(&thunderai_reset_0x40ae30),
    fp(&thunderai_think_0x40ae60<pux::cc::Real>), fp(&driver_bump_0x40ab20<pux::cc::Real>), fp(&driver_touch_0x40ac90<pux::cc::Real>),
};
void* const kDemoAi[7] = {
    fp(&demoai_vdelete_0x40be20), fp(&ret_this_0x40a680), fp(&ret0_0x42bee0), fp(&demoai_reset_0x40be50),
    fp(&demoai_think_0x40bf40<pux::cc::Real>), fp(&driver_bump_0x40ab20<pux::cc::Real>), fp(&driver_touch_0x40ac90<pux::cc::Real>),
};
void* const kDeliveryAi[7] = {
    fp(&deliveryai_vdelete_0x40c880), fp(&ret_this_0x40a680), fp(&ret0_0x42bee0), fp(&deliveryai_reset_0x40c8b0),
    fp(&deliveryai_think_0x40cc80<pux::cc::Real>), fp(&driver_bump_0x40ab20<pux::cc::Real>), fp(&driver_touch_0x40ac90<pux::cc::Real>),
};
void* const kFormulaAi[7] = {
    fp(&formulaai_vdelete_0x40d610), fp(&ret_this_0x40a680), fp(&ret0_0x42bee0), fp(&formulaai_reset_0x40d640),
    fp(&formulaai_think_0x40d660<pux::cc::Real>), fp(&driver_bump_0x40ab20<pux::cc::Real>), fp(&driver_touch_0x40ac90<pux::cc::Real>),
};
}  // namespace vt
}  // namespace pux::pue2::game
#endif
