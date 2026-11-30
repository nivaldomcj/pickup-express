// The input devices and handlers (src/game/input.h): the substitutes, with the
// originals' conventions (thiscall; the EnumDevices callback stdcall; the
// x87 values in long double). The other platform functions (sound, CD audio,
// AVI, network) stay the original's (src/game/pending/platform.def).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/input.h"
namespace {

using X87In = long double;

// ---- InputDevice, WinKeyboard ----
void PUX_THISCALL s_0x40feb0(void* d, void* w, u32 m, u32 wp, u32 lp) { input_message_none_0x40feb0(d, w, m, wp, lp); }
void* PUX_THISCALL s_0x40fec0(void* d, u32 f) { return input_delete_0x40fec0(d, f); }
void* PUX_THISCALL s_0x40fee0(void* e) { return event_clear_0x40fee0(e); }
void PUX_THISCALL s_0x40fef0(void* e) { event_unlink_0x40fef0(e); }
void* PUX_THISCALL s_0x40ff20(void* k, void* w) { return winkbd_ctor_0x40ff20(k, w); }
bool PUX_THISCALL s_0x40ff40(void* k) { return winkbd_present_0x40ff40(k); }
void* PUX_THISCALL s_0x40ff50(void* k, u32 f) { return winkbd_delete_0x40ff50(k, f); }
bool PUX_THISCALL s_0x40ffc0(void* k) { return winkbd_enable_0x40ffc0(k); }
bool PUX_THISCALL s_0x40ffd0(void* k) { return winkbd_disable_0x40ffd0(k); }
void PUX_THISCALL s_0x40ffe0(void* k, void* w, u32 m, u32 wp, u32 lp) { winkbd_message_0x40ffe0(k, w, m, wp, lp); }
bool PUX_THISCALL s_0x410160(void* k, void* ev) { return winkbd_next_0x410160(k, ev); }
// ---- DIKeyboard, DIMouse ----
void* PUX_THISCALL s_0x4101c0(void* k, void* w) { return dikbd_ctor_0x4101c0(k, w); }
bool PUX_THISCALL s_0x410240(void* d) { return didev_present_0x410240(d); }
void* PUX_THISCALL s_0x410250(void* k, u32 f) { return dikbd_delete_0x410250(k, f); }
bool PUX_THISCALL s_0x4102c0(void* k, void* inst, void* w) { return dikbd_open_0x4102c0(k, inst, w); }
bool PUX_THISCALL s_0x410400(void* d) { return didev_acquire_0x410400(d); }
bool PUX_THISCALL s_0x410430(void* d) { return didev_unacquire_0x410430(d); }
bool PUX_THISCALL s_0x410460(void* k, void* ev) { return dikbd_next_0x410460(k, ev); }
void* PUX_THISCALL s_0x410520(void* m, void* w) { return dimouse_ctor_0x410520(m, w); }
void* PUX_THISCALL s_0x4105a0(void* m, u32 f) { return dimouse_delete_0x4105a0(m, f); }
bool PUX_THISCALL s_0x410610(void* m, void* inst, void* w) { return dimouse_open_0x410610(m, inst, w); }
bool PUX_THISCALL s_0x410750(void* m, void* ev) { return dimouse_next_0x410750(m, ev); }
void PUX_THISCALL s_0x4107d0(void* m) { dimouse_fill_0x4107d0(m); }
// ---- DIJoystick ----
void* PUX_THISCALL s_0x410940(void* j, void* w) { return dijoy_ctor_0x410940(j, w); }
bool PUX_THISCALL s_0x4109e0(void* j) { return dijoy_present_0x4109e0(j); }
void* PUX_THISCALL s_0x4109f0(void* j, u32 f) { return dijoy_delete_0x4109f0(j, f); }
bool PUX_THISCALL s_0x410a80(void* j, void* inst, void* w) { return dijoy_open_0x410a80(j, inst, w); }
int PUX_STDCALL s_0x410db0(const void* inst, void* j) { return dijoy_enum_0x410db0(inst, j); }
bool PUX_THISCALL s_0x410de0(void* j) { return dijoy_acquire_0x410de0(j); }
bool PUX_THISCALL s_0x410e20(void* j) { return dijoy_unacquire_0x410e20(j); }
bool PUX_THISCALL s_0x410e50(void* j, void* ev) { return dijoy_next_0x410e50(j, ev); }
void PUX_THISCALL s_0x4110d0(void* j, float a, float b, float s) { joystick_force_0x4110d0<X87In>(j, a, b, s); }
// ---- the handlers ----
void PUX_THISCALL s_0x41e680(Game* g, void* dev) { input_events_0x41e680<X87In>(g, dev); }
void PUX_THISCALL s_0x41fa70(Game* g, void* ev) { driving_keys_0x41fa70<X87In>(g, ev); }

#define PUX_IN(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_input[] = {
    PUX_IN(0x40feb0, "input device slot 5: nothing"),
    PUX_IN(0x40fec0, "InputDevice delete"),
    PUX_IN(0x40fee0, "input event clear"),
    PUX_IN(0x40fef0, "input event unlink"),
    PUX_IN(0x40ff20, "WinKeyboard ctor"),
    PUX_IN(0x40ff40, "WinKeyboard present"),
    PUX_IN(0x40ff50, "WinKeyboard delete"),
    PUX_IN(0x40ffc0, "WinKeyboard enable"),
    PUX_IN(0x40ffd0, "WinKeyboard disable"),
    PUX_IN(0x40ffe0, "WinKeyboard message"),
    PUX_IN(0x410160, "WinKeyboard next event"),
    PUX_IN(0x4101c0, "DIKeyboard ctor"),
    PUX_IN(0x410240, "DI device present"),
    PUX_IN(0x410250, "DIKeyboard delete"),
    PUX_IN(0x4102c0, "DIKeyboard open"),
    PUX_IN(0x410400, "DI device acquire"),
    PUX_IN(0x410430, "DI device unacquire"),
    PUX_IN(0x410460, "DIKeyboard next event"),
    PUX_IN(0x410520, "DIMouse ctor"),
    PUX_IN(0x4105a0, "DIMouse delete"),
    PUX_IN(0x410610, "DIMouse open"),
    PUX_IN(0x410750, "DIMouse next event"),
    PUX_IN(0x4107d0, "DIMouse records to events"),
    PUX_IN(0x410940, "DIJoystick ctor"),
    PUX_IN(0x4109e0, "DIJoystick present"),
    PUX_IN(0x4109f0, "DIJoystick delete"),
    PUX_IN(0x410a80, "DIJoystick open"),
    PUX_IN(0x410db0, "DIJoystick enum callback"),
    PUX_IN(0x410de0, "DIJoystick acquire"),
    PUX_IN(0x410e20, "DIJoystick unacquire"),
    PUX_IN(0x410e50, "DIJoystick next event"),
    PUX_IN(0x4110d0, "DIJoystick force"),
    PUX_IN(0x41e680, "input events"),
    PUX_IN(0x41fa70, "driving controls"),
};
#undef PUX_IN
