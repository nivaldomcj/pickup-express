// The input devices' native vtables, and natively the definitions of the
// input functions other areas call by their pending names (platform.def: in
// the substitution build those call the original's, substituted or not).
#include "game/input.h"

#include "game/game.h"

#ifndef PUX_SUBST
namespace pux::pue1::game {

namespace input_vt {
#define PUX_VT(f) ::pux::pue1::game::slot(&f)
// The base's slots 1-4 are pure (_purecall, 0x43b950): never called.
void* const kBase[6] = {PUX_VT(input_delete_0x410120), nullptr, nullptr, nullptr, nullptr, PUX_VT(input_message_none_0x410110)};
void* const kWinKeyboard[6] = {PUX_VT(winkbd_delete_0x4101b0), PUX_VT(winkbd_present_0x4101a0), PUX_VT(winkbd_enable_0x410220),
                               PUX_VT(winkbd_disable_0x410230), PUX_VT(winkbd_next_0x4103c0), PUX_VT(winkbd_message_0x410240)};
void* const kDIKeyboard[6] = {PUX_VT(dikbd_delete_0x4104a0),    PUX_VT(didev_present_0x4107c0), PUX_VT(didev_acquire_0x410650),
                              PUX_VT(didev_unacquire_0x410980), PUX_VT(dikbd_next_0x410680),    PUX_VT(input_message_none_0x410110)};
void* const kDIMouse[6] = {PUX_VT(dimouse_delete_0x4107d0),   PUX_VT(didev_present_0x4107c0), PUX_VT(didev_acquire_0x410650),
                           PUX_VT(didev_unacquire_0x410980), PUX_VT(dimouse_next_0x4109b0),  PUX_VT(input_message_none_0x410110)};
void* const kDIJoystick[6] = {PUX_VT(dijoy_delete_0x410c50),    PUX_VT(dijoy_present_0x410c40), PUX_VT(dijoy_acquire_0x411040),
                              PUX_VT(dijoy_unacquire_0x411080), PUX_VT(dijoy_next_0x4110b0),    PUX_VT(input_message_none_0x410110)};
#undef PUX_VT
}  // namespace input_vt

// The pending names (src/game/pending/platform.def).
void game_update_0x41e040(Game* g, u32 dev) { input_events_0x41e040<pux::cc::Real>(g, ptr_from_bits<void>(dev)); }

}  // namespace pux::pue1::game
#endif
