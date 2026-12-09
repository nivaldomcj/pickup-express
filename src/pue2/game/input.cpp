// The input devices' native vtables, and natively the definitions of the
// input functions other areas call by their pending names (platform.def: in
// the substitution build those call the original's, substituted or not).
#include "game/input.h"

#include "game/game.h"

#ifndef PUX_SUBST
namespace pux::pue2::game {

namespace input_vt {
#define PUX_VT(f) ::pux::pue2::game::slot(&f)
// The base's slots 1-4 are pure (_purecall, 0x43b3d0): never called.
void* const kBase[6] = {PUX_VT(input_delete_0x40fbd0), nullptr, nullptr, nullptr, nullptr, PUX_VT(input_message_none_0x40fbc0)};
void* const kWinKeyboard[6] = {PUX_VT(winkbd_delete_0x40fc60), PUX_VT(winkbd_present_0x40fc50), PUX_VT(winkbd_enable_0x40fcd0),
                               PUX_VT(winkbd_disable_0x40fce0), PUX_VT(winkbd_next_0x40fe70), PUX_VT(winkbd_message_0x40fcf0)};
void* const kDIKeyboard[6] = {PUX_VT(dikbd_delete_0x40ff50),    PUX_VT(didev_present_0x4102a0), PUX_VT(didev_acquire_0x410100),
                              PUX_VT(didev_unacquire_0x410130), PUX_VT(dikbd_next_0x410160),    PUX_VT(input_message_none_0x40fbc0)};
void* const kDIMouse[6] = {PUX_VT(dimouse_delete_0x4102b0),   PUX_VT(didev_present_0x4102a0), PUX_VT(didev_acquire_0x410100),
                           PUX_VT(didev_unacquire_0x410130), PUX_VT(dimouse_next_0x410460),  PUX_VT(input_message_none_0x40fbc0)};
void* const kDIJoystick[6] = {PUX_VT(dijoy_delete_0x410700),    PUX_VT(dijoy_present_0x4106f0), PUX_VT(dijoy_acquire_0x410af0),
                              PUX_VT(dijoy_unacquire_0x410b30), PUX_VT(dijoy_next_0x410b60),    PUX_VT(input_message_none_0x40fbc0)};
#undef PUX_VT
}  // namespace input_vt

// The pending names (src/game/pending/platform.def).
void game_update_0x41dc50(Game* g, u32 dev) { input_events_0x41dc50<pux::cc::Real>(g, ptr_from_bits<void>(dev)); }

}  // namespace pux::pue2::game
#endif
