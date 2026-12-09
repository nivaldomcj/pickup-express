// PUE2's substitutes of this area: PT-BR's src/pxgame/subst/input.inc
// by tools/re/pue1_subst.py --release pue2, with PUE2's addresses and only the
// functions ported for PUE2; 34 of PT-BR's 34.
// The input devices and handlers (src/game/input.h): the substitutes, with the
// originals' conventions (thiscall; the EnumDevices callback stdcall; the
// x87 values in long double). The other platform functions (sound, CD audio,
// AVI, network) stay the original's (src/game/pending/platform.def).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/input.h"
namespace {

using X87In = long double;

// ---- InputDevice, WinKeyboard ----
void PUX_THISCALL s_0x40fbc0(void* d, void* w, u32 m, u32 wp, u32 lp) { input_message_none_0x40fbc0(d, w, m, wp, lp); }
void* PUX_THISCALL s_0x40fbd0(void* d, u32 f) { return input_delete_0x40fbd0(d, f); }
void* PUX_THISCALL s_0x40fbf0(void* e) { return event_clear_0x40fbf0(e); }
void PUX_THISCALL s_0x40fc00(void* e) { event_unlink_0x40fc00(e); }
void* PUX_THISCALL s_0x40fc30(void* k, void* w) { return winkbd_ctor_0x40fc30(k, w); }
bool PUX_THISCALL s_0x40fc50(void* k) { return winkbd_present_0x40fc50(k); }
void* PUX_THISCALL s_0x40fc60(void* k, u32 f) { return winkbd_delete_0x40fc60(k, f); }
bool PUX_THISCALL s_0x40fcd0(void* k) { return winkbd_enable_0x40fcd0(k); }
bool PUX_THISCALL s_0x40fce0(void* k) { return winkbd_disable_0x40fce0(k); }
void PUX_THISCALL s_0x40fcf0(void* k, void* w, u32 m, u32 wp, u32 lp) { winkbd_message_0x40fcf0(k, w, m, wp, lp); }
bool PUX_THISCALL s_0x40fe70(void* k, void* ev) { return winkbd_next_0x40fe70(k, ev); }
// ---- DIKeyboard, DIMouse ----
void* PUX_THISCALL s_0x40fed0(void* k, void* w) { return dikbd_ctor_0x40fed0(k, w); }
bool PUX_THISCALL s_0x4102a0(void* d) { return didev_present_0x4102a0(d); }
void* PUX_THISCALL s_0x40ff50(void* k, u32 f) { return dikbd_delete_0x40ff50(k, f); }
bool PUX_THISCALL s_0x40ffc0(void* k, void* inst, void* w) { return dikbd_open_0x40ffc0(k, inst, w); }
bool PUX_THISCALL s_0x410100(void* d) { return didev_acquire_0x410100(d); }
bool PUX_THISCALL s_0x410130(void* d) { return didev_unacquire_0x410130(d); }
bool PUX_THISCALL s_0x410160(void* k, void* ev) { return dikbd_next_0x410160(k, ev); }
void* PUX_THISCALL s_0x410220(void* m, void* w) { return dimouse_ctor_0x410220(m, w); }
void* PUX_THISCALL s_0x4102b0(void* m, u32 f) { return dimouse_delete_0x4102b0(m, f); }
bool PUX_THISCALL s_0x410320(void* m, void* inst, void* w) { return dimouse_open_0x410320(m, inst, w); }
bool PUX_THISCALL s_0x410460(void* m, void* ev) { return dimouse_next_0x410460(m, ev); }
void PUX_THISCALL s_0x4104e0(void* m) { dimouse_fill_0x4104e0(m); }
// ---- DIJoystick ----
void* PUX_THISCALL s_0x410650(void* j, void* w) { return dijoy_ctor_0x410650(j, w); }
bool PUX_THISCALL s_0x4106f0(void* j) { return dijoy_present_0x4106f0(j); }
void* PUX_THISCALL s_0x410700(void* j, u32 f) { return dijoy_delete_0x410700(j, f); }
bool PUX_THISCALL s_0x410790(void* j, void* inst, void* w) { return dijoy_open_0x410790(j, inst, w); }
int PUX_STDCALL s_0x410ac0(const void* inst, void* j) { return dijoy_enum_0x410ac0(inst, j); }
bool PUX_THISCALL s_0x410af0(void* j) { return dijoy_acquire_0x410af0(j); }
bool PUX_THISCALL s_0x410b30(void* j) { return dijoy_unacquire_0x410b30(j); }
bool PUX_THISCALL s_0x410b60(void* j, void* ev) { return dijoy_next_0x410b60(j, ev); }
void PUX_THISCALL s_0x410de0(void* j, float a, float b, float s) { joystick_force_0x410de0<X87In>(j, a, b, s); }
// ---- the handlers ----
void PUX_THISCALL s_0x41dc50(Game* g, void* dev) { input_events_0x41dc50<X87In>(g, dev); }
void PUX_THISCALL s_0x41efa0(Game* g, void* ev) { driving_keys_0x41efa0<X87In>(g, ev); }

#define PUX_IN(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_input[] = {
    PUX_IN(0x40fbc0, "input device slot 5: nothing"),
    PUX_IN(0x40fbd0, "InputDevice delete"),
    PUX_IN(0x40fbf0, "input event clear"),
    PUX_IN(0x40fc00, "input event unlink"),
    PUX_IN(0x40fc30, "WinKeyboard ctor"),
    PUX_IN(0x40fc50, "WinKeyboard present"),
    PUX_IN(0x40fc60, "WinKeyboard delete"),
    PUX_IN(0x40fcd0, "WinKeyboard enable"),
    PUX_IN(0x40fce0, "WinKeyboard disable"),
    PUX_IN(0x40fcf0, "WinKeyboard message"),
    PUX_IN(0x40fe70, "WinKeyboard next event"),
    PUX_IN(0x40fed0, "DIKeyboard ctor"),
    PUX_IN(0x4102a0, "DI device present"),
    PUX_IN(0x40ff50, "DIKeyboard delete"),
    PUX_IN(0x40ffc0, "DIKeyboard open"),
    PUX_IN(0x410100, "DI device acquire"),
    PUX_IN(0x410130, "DI device unacquire"),
    PUX_IN(0x410160, "DIKeyboard next event"),
    PUX_IN(0x410220, "DIMouse ctor"),
    PUX_IN(0x4102b0, "DIMouse delete"),
    PUX_IN(0x410320, "DIMouse open"),
    PUX_IN(0x410460, "DIMouse next event"),
    PUX_IN(0x4104e0, "DIMouse records to events"),
    PUX_IN(0x410650, "DIJoystick ctor"),
    PUX_IN(0x4106f0, "DIJoystick present"),
    PUX_IN(0x410700, "DIJoystick delete"),
    PUX_IN(0x410790, "DIJoystick open"),
    PUX_IN(0x410ac0, "DIJoystick enum callback"),
    PUX_IN(0x410af0, "DIJoystick acquire"),
    PUX_IN(0x410b30, "DIJoystick unacquire"),
    PUX_IN(0x410b60, "DIJoystick next event"),
    PUX_IN(0x410de0, "DIJoystick force"),
    PUX_IN(0x41dc50, "input events"),
    PUX_IN(0x41efa0, "driving controls"),
};
#undef PUX_IN
