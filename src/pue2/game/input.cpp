// The input devices' native vtables, and natively the definitions of the
// input functions other areas call by their pending names (platform.def: in
// the substitution build those call the original's, substituted or not).
#include "game/input.h"

#include "game/game.h"

#ifndef PUX_SUBST
namespace pux::pue2::game {

namespace input_vt {
#define PUX_VT(f) ::pux::pue2::game::slot(&f)
// The base's slots 1-4 are pure (_purecall, 0x43c9b0): never called.
void* const kBase[6] = {PUX_VT(input_delete_0x40fec0), nullptr, nullptr, nullptr, nullptr, PUX_VT(input_message_none_0x40feb0)};
void* const kWinKeyboard[6] = {PUX_VT(winkbd_delete_0x40ff50), PUX_VT(winkbd_present_0x40ff40), PUX_VT(winkbd_enable_0x40ffc0),
                               PUX_VT(winkbd_disable_0x40ffd0), PUX_VT(winkbd_next_0x410160), PUX_VT(winkbd_message_0x40ffe0)};
void* const kDIKeyboard[6] = {PUX_VT(dikbd_delete_0x410250),    PUX_VT(didev_present_0x410240), PUX_VT(didev_acquire_0x410400),
                              PUX_VT(didev_unacquire_0x410430), PUX_VT(dikbd_next_0x410460),    PUX_VT(input_message_none_0x40feb0)};
void* const kDIMouse[6] = {PUX_VT(dimouse_delete_0x4105a0),   PUX_VT(didev_present_0x410240), PUX_VT(didev_acquire_0x410400),
                           PUX_VT(didev_unacquire_0x410430), PUX_VT(dimouse_next_0x410750),  PUX_VT(input_message_none_0x40feb0)};
void* const kDIJoystick[6] = {PUX_VT(dijoy_delete_0x4109f0),    PUX_VT(dijoy_present_0x4109e0), PUX_VT(dijoy_acquire_0x410de0),
                              PUX_VT(dijoy_unacquire_0x410e20), PUX_VT(dijoy_next_0x410e50),    PUX_VT(input_message_none_0x40feb0)};
#undef PUX_VT
}  // namespace input_vt

// The pending names (src/game/pending/platform.def).
void game_update_0x41e680(Game* g, u32 dev) { input_events_0x41e680<pux::cc::Real>(g, ptr_from_bits<void>(dev)); }

}  // namespace pux::pue2::game
#endif
