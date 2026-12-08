// PUE1's substitutes of this area (ROADMAP 10.4.5): PT-BR's src/pxgame/subst/input.inc
// by tools/re/pue1_subst.py, with PUE1's addresses and only the functions
// ported for PUE1 (docs/port/pue1.md); 34 of PT-BR's 34.
// The input devices and handlers (src/game/input.h): the substitutes, with the
// originals' conventions (thiscall; the EnumDevices callback stdcall; the
// x87 values in long double). The other platform functions (sound, CD audio,
// AVI, network) stay the original's (src/game/pending/platform.def).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/input.h"
namespace {

using X87In = long double;

// ---- InputDevice, WinKeyboard ----
void PUX_THISCALL s_0x410110(void* d, void* w, u32 m, u32 wp, u32 lp) { input_message_none_0x410110(d, w, m, wp, lp); }
void* PUX_THISCALL s_0x410120(void* d, u32 f) { return input_delete_0x410120(d, f); }
void* PUX_THISCALL s_0x410140(void* e) { return event_clear_0x410140(e); }
void PUX_THISCALL s_0x410150(void* e) { event_unlink_0x410150(e); }
void* PUX_THISCALL s_0x410180(void* k, void* w) { return winkbd_ctor_0x410180(k, w); }
bool PUX_THISCALL s_0x4101a0(void* k) { return winkbd_present_0x4101a0(k); }
void* PUX_THISCALL s_0x4101b0(void* k, u32 f) { return winkbd_delete_0x4101b0(k, f); }
bool PUX_THISCALL s_0x410220(void* k) { return winkbd_enable_0x410220(k); }
bool PUX_THISCALL s_0x410230(void* k) { return winkbd_disable_0x410230(k); }
void PUX_THISCALL s_0x410240(void* k, void* w, u32 m, u32 wp, u32 lp) { winkbd_message_0x410240(k, w, m, wp, lp); }
bool PUX_THISCALL s_0x4103c0(void* k, void* ev) { return winkbd_next_0x4103c0(k, ev); }
// ---- DIKeyboard, DIMouse ----
void* PUX_THISCALL s_0x410420(void* k, void* w) { return dikbd_ctor_0x410420(k, w); }
bool PUX_THISCALL s_0x4107c0(void* d) { return didev_present_0x4107c0(d); }
void* PUX_THISCALL s_0x4104a0(void* k, u32 f) { return dikbd_delete_0x4104a0(k, f); }
bool PUX_THISCALL s_0x410510(void* k, void* inst, void* w) { return dikbd_open_0x410510(k, inst, w); }
bool PUX_THISCALL s_0x410650(void* d) { return didev_acquire_0x410650(d); }
bool PUX_THISCALL s_0x410980(void* d) { return didev_unacquire_0x410980(d); }
bool PUX_THISCALL s_0x410680(void* k, void* ev) { return dikbd_next_0x410680(k, ev); }
void* PUX_THISCALL s_0x410740(void* m, void* w) { return dimouse_ctor_0x410740(m, w); }
void* PUX_THISCALL s_0x4107d0(void* m, u32 f) { return dimouse_delete_0x4107d0(m, f); }
bool PUX_THISCALL s_0x410840(void* m, void* inst, void* w) { return dimouse_open_0x410840(m, inst, w); }
bool PUX_THISCALL s_0x4109b0(void* m, void* ev) { return dimouse_next_0x4109b0(m, ev); }
void PUX_THISCALL s_0x410a30(void* m) { dimouse_fill_0x410a30(m); }
// ---- DIJoystick ----
void* PUX_THISCALL s_0x410ba0(void* j, void* w) { return dijoy_ctor_0x410ba0(j, w); }
bool PUX_THISCALL s_0x410c40(void* j) { return dijoy_present_0x410c40(j); }
void* PUX_THISCALL s_0x410c50(void* j, u32 f) { return dijoy_delete_0x410c50(j, f); }
bool PUX_THISCALL s_0x410ce0(void* j, void* inst, void* w) { return dijoy_open_0x410ce0(j, inst, w); }
int PUX_STDCALL s_0x411010(const void* inst, void* j) { return dijoy_enum_0x411010(inst, j); }
bool PUX_THISCALL s_0x411040(void* j) { return dijoy_acquire_0x411040(j); }
bool PUX_THISCALL s_0x411080(void* j) { return dijoy_unacquire_0x411080(j); }
bool PUX_THISCALL s_0x4110b0(void* j, void* ev) { return dijoy_next_0x4110b0(j, ev); }
void PUX_THISCALL s_0x411330(void* j, float a, float b, float s) { joystick_force_0x411330<X87In>(j, a, b, s); }
// ---- the handlers ----
void PUX_THISCALL s_0x41e040(Game* g, void* dev) { input_events_0x41e040<X87In>(g, dev); }
void PUX_THISCALL s_0x41f590(Game* g, void* ev) { driving_keys_0x41f590<X87In>(g, ev); }

#define PUX_IN(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_input[] = {
    PUX_IN(0x410110, "input device slot 5: nothing"),
    PUX_IN(0x410120, "InputDevice delete"),
    PUX_IN(0x410140, "input event clear"),
    PUX_IN(0x410150, "input event unlink"),
    PUX_IN(0x410180, "WinKeyboard ctor"),
    PUX_IN(0x4101a0, "WinKeyboard present"),
    PUX_IN(0x4101b0, "WinKeyboard delete"),
    PUX_IN(0x410220, "WinKeyboard enable"),
    PUX_IN(0x410230, "WinKeyboard disable"),
    PUX_IN(0x410240, "WinKeyboard message"),
    PUX_IN(0x4103c0, "WinKeyboard next event"),
    PUX_IN(0x410420, "DIKeyboard ctor"),
    PUX_IN(0x4107c0, "DI device present"),
    PUX_IN(0x4104a0, "DIKeyboard delete"),
    PUX_IN(0x410510, "DIKeyboard open"),
    PUX_IN(0x410650, "DI device acquire"),
    PUX_IN(0x410980, "DI device unacquire"),
    PUX_IN(0x410680, "DIKeyboard next event"),
    PUX_IN(0x410740, "DIMouse ctor"),
    PUX_IN(0x4107d0, "DIMouse delete"),
    PUX_IN(0x410840, "DIMouse open"),
    PUX_IN(0x4109b0, "DIMouse next event"),
    PUX_IN(0x410a30, "DIMouse records to events"),
    PUX_IN(0x410ba0, "DIJoystick ctor"),
    PUX_IN(0x410c40, "DIJoystick present"),
    PUX_IN(0x410c50, "DIJoystick delete"),
    PUX_IN(0x410ce0, "DIJoystick open"),
    PUX_IN(0x411010, "DIJoystick enum callback"),
    PUX_IN(0x411040, "DIJoystick acquire"),
    PUX_IN(0x411080, "DIJoystick unacquire"),
    PUX_IN(0x4110b0, "DIJoystick next event"),
    PUX_IN(0x411330, "DIJoystick force"),
    PUX_IN(0x41e040, "input events"),
    PUX_IN(0x41f590, "driving controls"),
};
#undef PUX_IN
