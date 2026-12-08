// Input (inventory step 11; docs/game/pickup-exe.md "Input"), ported from the
// assembly: the input devices (0x410110-0x411330), the input events of the
// current state (0x41e040) and the driving controls (0x41f590).
//
// DirectInput is called through its COM interfaces as the original calls it:
// in the substitution build the real DirectInput (pxrec's proxy hooks its
// devices' GetDeviceData, so recordings still replay with these substituted),
// natively the emulation in sys.cpp that the native program feeds (sys.h,
// "input"). The Windows calls go through sys:: (GetTickCount, SetActiveWindow,
// GetModuleHandleA, CreateDirectoryA).
//
// The devices (objects of the original's layout; vtables of 6 slots):
//   +0x00 vtable  +0x04 the queued events (head)
//   InputDevice (vtable 0x43c784): the base; slots 1-4 pure
//   WinKeyboard (0x10, vtable 0x43c79c): +0x08 the window, +0x0c (byte) enabled
//   DIKeyboard, DIMouse (0x10, vtables 0x43c7b4, 0x43c7cc): +0x08 (byte)
//     acquired, +0x0c the IDirectInputDevice
//   DIJoystick (0xa0, vtable 0x43c7e4): +0x08 (byte) acquired, +0x0c the
//     instance GUID (16), +0x1c the IDirectInputDevice, +0x20 its
//     IDirectInputDevice2, +0x24 the constant-force effect (wheels with force
//     feedback), +0x28 the next axis to report (0: poll first), +0x2c the
//     axes (6), +0x30 DIJOYSTATE (0x50), +0x80 the buttons as last reported
//     (32 bytes, 0 / 1)
//   slots: 0 scalar deleting destructor, 1 present, 2 acquire (enable),
//   3 unacquire (disable), 4 the next event (copied out; false: none),
//   5 a window message (window, message, wParam, lParam; WinKeyboard only,
//   the others' is 0x410110: nothing)
// The game holds them at +0x68 (WinKeyboard or DIKeyboard, by the byte
// +0x22), +0x6c (DIMouse), +0x70 (DIJoystick). They share one IDirectInputA
// (the word at 0x442644), with the count of its users at 0x442648.
//
// An event (0x18): +0x00 next, +0x04 prev, +0x08 the device, +0x0c time (ms:
// DirectInput's time stamp; GetTickCount for the joystick; not set by the
// WinKeyboard), +0x10 type, +0x14 value:
//   1 / 2      key down / up (DIK_ code)                   DIKeyboard
//   3 / 4      key down (not repeats) / up (VK_ code)      WinKeyboard
//   5 / 6      mouse button down / up (0-3)                DIMouse
//   7 / 8 / 9  mouse x / y / wheel (relative)              DIMouse
//   0xa / 0xb  joystick button down / up (0-31)            DIJoystick
//   0xc 0xe 0x10 / 0xd 0xf 0x11  joystick x y z / rx ry rz, -255..255 (y
//              inverted), every axis at every poll         DIJoystick
//
// The game fields the handlers use: +0x20 (byte) -cdrun: no screenshots, +0x24 (byte)
// a championship is on, +0x64 / +0x65 (bytes) up / down held (sub-state 10),
// +0x74 the settings (+0x30: the joystick steers), +0x78 (float) the mouse's
// steering (-1..1), +0x84 any modifier, +0x85 Ctrl, +0x86 / +0x87 left /
// right Ctrl, +0x88 Shift (+0x89, +0x8a), +0x8b Alt (+0x8c, +0x8d), +0x8e the
// Windows keys (+0x8f, +0x90), +0x94 the frontend (its menu: +0x44 shown,
// +0x50 the item; an item's label +0x1c), +0x98 the second frontend object,
// +0x1118 (i64) the time the mouse's steering is applied (clock tick), +0x10e0
// (i64) the game time, +0x1148 (i64), +0x1168 (byte), +0x116c the time-limit
// index (table of i64 at 0x43c860), +0x1178 the laps, +0x1228 the
// championship (+0x20 next race, +0x24 races), +0x1230 the drivers (next
// +0x4), +0x1240 the towns (next +0x110, prev +0x114; +0x144 locked,
// +0x145..+0x147 the modes it has, +0x178 its picture), +0x1288 (float) the
// attract-mode timer, +0x128c the intro AVI, +0x12a8 the camera (0-5), +0x12ac
// / +0x12ad the rear-view mirror (before, now), +0x12c3 (byte) every town
// unlocked, +0x12c4 the language table, +0x12c8 the town (+0x134 its CD track,
// +0x14c its name), +0x12cc the town chosen, +0x12d0 / +0x12d4 / +0x12d8 menu
// choices, +0x12dc the local player (+0x44 its car), +0x12e0 the car the
// camera follows, +0x12e8 the GtDevice, +0x12f4..+0x12f9 and +0x309 (bytes)
// debug displays (Ctrl+B P L S I F, Ctrl+D), +0x161c (byte) paused, +0x161d
// (byte) the HUD shown (Ctrl+Tab toggles), +0x161f..+0x1622 (bytes) an arrow's press
// time wanted (+0x1628..+0x1640: up, down, left, right), +0x1623 (byte), +0x2a0
// the mode, +0x2a4 the game kind (2 network, 3 championship), +0x2a8 (byte),
// +0x284 / +0x288 / +0x28c / +0x290 state requests, +0x294 the state, +0x298
// / +0x29c its sub-states.
#pragma once

#include "cc/gtdevice.h"
#include "cc/gtimage.h"
#include "cc/gttexture.h"
#include "game/crt.h"
#include "game/exe.h"
#include "game/fpu.h"
#include "game/lang.h"
#include "game/leaf.h"
#include "game/menu.h"
#include "game/modes.h"
#include "game/pending.h"
#include "game/sys.h"
#include "game/town.h"

#ifndef PUX_SUBST
#include "vehicle/controls.h"
#include "game/settings.h"
#include "game/vehicle.h"
#endif

namespace pux::pue1::game {

namespace inev {
constexpr unsigned kSize = 0x18, kNext = 0x00, kPrev = 0x04, kDevice = 0x08, kTime = 0x0c, kType = 0x10, kValue = 0x14;
}
namespace indev {
constexpr unsigned kEvents = 0x04, kWindow = 0x08, kEnabled = 0x0c, kAcquired = 0x08, kDevice = 0x0c;
// DIJoystick
constexpr unsigned kGuid = 0x0c, kJoyDevice = 0x1c, kJoyDevice2 = 0x20, kEffect = 0x24, kAxisNext = 0x28, kAxes = 0x2c,
                   kState = 0x30, kButtonsNow = 0x60, kButtonsSeen = 0x80;
constexpr u32 kDi = 0x442644, kDiUsers = 0x442648;
}  // namespace indev

// The devices' vtables: the original's in the substitution build, ours natively (input.cpp).
namespace input_vt {
#ifdef PUX_SUBST
inline void* const* at_addr(u32 a) { return reinterpret_cast<void* const*>(a); }
inline void* const* base() { return at_addr(0x43c784); }
inline void* const* win_keyboard() { return at_addr(0x43c79c); }
inline void* const* di_keyboard() { return at_addr(0x43c7b4); }
inline void* const* di_mouse() { return at_addr(0x43c7cc); }
inline void* const* di_joystick() { return at_addr(0x43c7e4); }
#else
extern void* const kBase[6];
extern void* const kWinKeyboard[6];
extern void* const kDIKeyboard[6];
extern void* const kDIMouse[6];
extern void* const kDIJoystick[6];
inline void* const* base() { return kBase; }
inline void* const* win_keyboard() { return kWinKeyboard; }
inline void* const* di_keyboard() { return kDIKeyboard; }
inline void* const* di_mouse() { return kDIMouse; }
inline void* const* di_joystick() { return kDIJoystick; }
#endif
}  // namespace input_vt

namespace input_detail {

// A COM method (stdcall, the interface first) of the interface whose pointer
// is the 32-bit word w.
template <class R = int32_t, class... A>
inline R com(u32 w, unsigned slot, A... a) {
    void* o = ptr_from_bits<void>(w);
    return reinterpret_cast<R(PUX_STDCALL*)(void*, A...)>(vslot(o, slot))(o, a...);
}
// MAKEDIPROPERTY(n): a property's "GUID" is its number.
inline const void* di_prop(u32 n) { return reinterpret_cast<const void*>(static_cast<uintptr_t>(n)); }
// The slots used (dinput.h, DirectInput 7).
constexpr unsigned kRelease = 2;
constexpr unsigned kCreateDevice = 3, kEnumDevices = 4, kGetDeviceStatus = 5;  // IDirectInputA
constexpr unsigned kQueryInterface = 0, kGetCapabilities = 3, kSetProperty = 6, kAcquire = 7, kUnacquire = 8,
                   kGetDeviceState = 9, kGetDeviceData = 10, kSetDataFormat = 11, kSetCooperativeLevel = 13,
                   kCreateEffect = 18, kPoll = 25;  // IDirectInputDevice2A
constexpr unsigned kSetParameters = 6, kStart = 7;  // IDirectInputEffect
using EnumCb = int(PUX_STDCALL*)(const void* instance, void* ref);

inline u32& di() { return exe::ref<u32>(indev::kDi); }
// The shared IDirectInputA released by its last user (inlined in each
// destructor and failed constructor).
inline void release_di() {
    u32& d = di();
    if (!d) return;
    int32_t& n = exe::ref<int32_t>(indev::kDiUsers);
    n = int32_t(u32(n) - 1);
    if (n != 0) return;
    com(d, kRelease);
    d = 0;
}
// An interface field released and cleared.
inline void release(void* o, unsigned off) {
    if (const u32 w = at<u32>(o, off)) {
        com(w, kRelease);
        at<u32>(o, off) = 0;
    }
}

// Enter, Space, keypad Enter or Esc (DirectInput keys), Return, Space or
// Escape (window keys): the keys that leave a screen.
inline bool ok_or_back(u32 type, int32_t v) {
    if (type == 1) return v == 0x1c || v == 0x39 || v == 0x9c || v == 1;
    if (type == 3) return v == 0xd || v == 0x20 || v == 0x1b;
    return false;
}

// The car's control setters (0x432710..0x4329c0): the original's in the
// substitution build; natively the vehicle port's (src/vehicle/controls.h; its
// horn only sets the flag: the original's also plays the horn).
#ifdef PUX_SUBST
inline void car_set(u32 addr, void* car, float v) { orig<void(PUX_THISCALL*)(void*, float)>(addr)(car, v); }
inline void throttle(void* c, float v) { car_set(0x432710, c, v); }
inline void brake(void* c, float v) { car_set(0x432760, c, v); }
inline void left(void* c, float v) { car_set(0x4327b0, c, v); }
inline void right(void* c, float v) { car_set(0x432800, c, v); }
inline void analog_steer(void* c, float v) { car_set(0x432850, c, v); }
inline void axis(void* c, float v) { car_set(0x4328a0, c, v); }
inline void zoom_in(void* c, float v) { car_set(0x432920, c, v); }
inline void zoom_out(void* c, float v) { car_set(0x432970, c, v); }
inline void horn(void* c, bool on) { orig<void(PUX_THISCALL*)(void*, u32)>(0x4329c0)(c, on ? 1u : 0u); }
#else
inline pux::pue1::vehicle::Car& car_of(void* c) { return *static_cast<pux::pue1::vehicle::Car*>(c); }
inline void throttle(void* c, float v) { pux::pue1::vehicle::set_throttle(car_of(c), v); }
inline void brake(void* c, float v) { pux::pue1::vehicle::set_brake(car_of(c), v); }
inline void left(void* c, float v) { pux::pue1::vehicle::set_left(car_of(c), v); }
inline void right(void* c, float v) { pux::pue1::vehicle::set_right(car_of(c), v); }
inline void analog_steer(void* c, float v) { pux::pue1::vehicle::set_analog_steer(car_of(c), v); }
inline void axis(void* c, float v) { pux::pue1::vehicle::set_axis(car_of(c), v); }
inline void zoom_in(void* c, float v) { pux::pue1::vehicle::set_zoom_in(car_of(c), v); }
inline void zoom_out(void* c, float v) { pux::pue1::vehicle::set_zoom_out(car_of(c), v); }
inline void horn(void* c, bool on) { vehicle_horn_0x4329c0(c, on); }  // message 3 too (7.4: net4's host)
#endif

template <class X>
inline X xabs(X v) {
    if constexpr (sizeof(X) > sizeof(double)) return __builtin_fabsl(v);  // fabs
    else return __builtin_fabsf(v);
}

}  // namespace input_detail

// ---- the event list ----------------------------------------------------------

// 0x410140: an event's links cleared (+0x00, +0x04, +0x08).
inline void* event_clear_0x410140(void* e) {
    at<u32>(e, inev::kNext) = 0;
    at<u32>(e, inev::kPrev) = 0;
    at<u32>(e, inev::kDevice) = 0;
    return e;
}

// 0x410150: an event taken out of its device's list (nothing without a device).
inline void event_unlink_0x410150(void* e) {
    u8* dev = ptr<u8>(e, inev::kDevice);
    if (!dev) return;
    if (u8* p = ptr<u8>(e, inev::kPrev)) at<u32>(p, inev::kNext) = at<u32>(e, inev::kNext);
    else at<u32>(dev, indev::kEvents) = at<u32>(e, inev::kNext);
    if (u8* n = ptr<u8>(e, inev::kNext)) at<u32>(n, inev::kPrev) = at<u32>(e, inev::kPrev);
}

namespace input_detail {
// A new event (operator new 0x18) appended to the device's list (inlined in
// 0x410240 and 0x410a30): its device, its prev the last event (walked from
// the head), next 0. (A failed new: the original goes on writing at address 0.)
inline u8* event_new(void* dev) {
    u8* e = static_cast<u8*>(::operator new(inev::kSize));
    if (!e) return nullptr;
    set_ptr(e, inev::kDevice, dev);
    u8* last = ptr<u8>(dev, indev::kEvents);
    at<u32>(e, inev::kPrev) = at<u32>(dev, indev::kEvents);
    if (last) {
        while (at<u32>(last, inev::kNext)) last = ptr<u8>(last, inev::kNext);
        set_ptr(e, inev::kPrev, last);
        set_ptr(last, inev::kNext, e);
    } else {
        set_ptr(dev, indev::kEvents, e);
    }
    at<u32>(e, inev::kNext) = 0;
    return e;
}
// The first queued event copied out (0x18 bytes, links included), unlinked and
// freed (inlined in 0x4103c0 and 0x4109b0); false if none.
inline bool event_pop(void* dev, void* out) {
    u8* e = ptr<u8>(dev, indev::kEvents);
    if (!e) return false;
    for (unsigned i = 0; i < inev::kSize; i += 4) at<u32>(out, i) = at<u32>(e, i);
    if ((e = ptr<u8>(dev, indev::kEvents))) {
        event_unlink_0x410150(e);
        ::operator delete(e);
    }
    return true;
}
// Every queued event freed (the destructors).
inline void events_free(void* dev) {
    while (u8* e = ptr<u8>(dev, indev::kEvents)) {
        event_unlink_0x410150(e);
        ::operator delete(e);
    }
}
}  // namespace input_detail

// ---- InputDevice (vtable 0x43c784) -------------------------------------------

// 0x410110 (window, message, wParam, lParam): slot 5 of the DirectInput
// devices: nothing.
inline void PUX_THISCALL input_message_none_0x410110(void*, void*, u32, u32, u32) {}

// 0x410120 (flags): the base's scalar deleting destructor.
inline void* PUX_THISCALL input_delete_0x410120(void* d, u32 flags) {
    set_vtable(d, input_vt::base());
    if (flags & 1) ::operator delete(d);
    return d;
}

// ---- WinKeyboard (0x10, vtable 0x43c79c): keys from WM_KEYDOWN / WM_KEYUP ----

// 0x410180 (window): enabled, no events.
inline void* PUX_THISCALL winkbd_ctor_0x410180(void* k, void* wnd) {
    set_vtable(k, input_vt::win_keyboard());
    set_ptr(k, indev::kWindow, wnd);
    at<u8>(k, indev::kEnabled) = 1;
    at<u32>(k, indev::kEvents) = 0;
    return k;
}
// 0x4101a0: slot 1, present.
inline bool PUX_THISCALL winkbd_present_0x4101a0(void*) { return true; }
// 0x4101b0 (flags): slot 0, the events freed, then the base's.
inline void* PUX_THISCALL winkbd_delete_0x4101b0(void* k, u32 flags) {
    set_vtable(k, input_vt::win_keyboard());
    input_detail::events_free(k);
    set_vtable(k, input_vt::base());
    if (flags & 1) ::operator delete(k);
    return k;
}
// 0x410220 / 0x410230: slots 2 and 3, enabled / disabled (true).
inline bool PUX_THISCALL winkbd_enable_0x410220(void* k) {
    at<u8>(k, indev::kEnabled) = 1;
    return true;
}
inline bool PUX_THISCALL winkbd_disable_0x410230(void* k) {
    at<u8>(k, indev::kEnabled) = 0;
    return true;
}
// 0x410240 (window, message, wParam, lParam): slot 5. While enabled,
// WM_KEYDOWN (not a repeat: lParam bit 30) queues event 3 and WM_KEYUP event 4,
// the value wParam (the VK_ code), each first logged with OutputDebugStringA
// ("KEYDOWN: wParam: %08x, lParam: %08x\n", 0x44050c; "KEYUP...", 0x440534).
inline void PUX_THISCALL winkbd_message_0x410240(void* k, void*, u32 msg, u32 wp, u32 lp) {
    char line[0x100];
    u32 type;
    if (msg == 0x100) {  // WM_KEYDOWN
        if (!at<u8>(k, indev::kEnabled) || (lp & 0x40000000u)) return;
        crt::sprintf(line, exe::str(0x44050c), wp, lp);
        type = 3;
    } else if (msg == 0x101) {  // WM_KEYUP
        if (!at<u8>(k, indev::kEnabled)) return;
        crt::sprintf(line, exe::str(0x440534), wp, lp);
        type = 4;
    } else {
        return;
    }
    crt::output_debug_string(line);
    if (u8* e = input_detail::event_new(k)) {
        at<u32>(e, inev::kType) = type;
        at<u32>(e, inev::kValue) = wp;
    }
}
// 0x4103c0 (event): slot 4, the first queued event.
inline bool PUX_THISCALL winkbd_next_0x4103c0(void* k, void* out) { return input_detail::event_pop(k, out); }

// ---- DIKeyboard / DIMouse (0x10, vtables 0x43c7b4 / 0x43c7cc) -----------------

namespace input_detail {
// 0x410510 / 0x410840 (instance, window): the device opened. The shared
// IDirectInputA first (DirectInput 7, else 3), its users counted, the device
// attached (GetDeviceStatus), created, its data format, cooperative level
// and buffer size set; then slot 2 (acquire), whose result is returned. Any
// failure: false.
// A DIDATAFORMAT of the exe's data (c_dfDIKeyboard and the others, linked in
// from dinput.lib) as DirectInput gets it. It holds the original's absolute
// addresses (its object list +0x14, each object's GUID pointer), valid inside
// the original but not in the copy of its data our standalone exe reads: there
// a translated copy is made (once per format). Elsewhere the data itself.
inline const void* di_format(u32 format) {
#ifdef PUX_STANDALONE
    struct Copy {
        u32 addr;
        u32 head[6];
        u32 objs[256][4];
    };
    static Copy copies[4];
    for (Copy& c : copies) {
        if (c.addr == format) return c.head;
        if (c.addr) continue;
        const u32* src = exe::ptr<const u32>(format);  // size, object size, flags, data size, objects, object list
        for (int i = 0; i < 6; ++i) c.head[i] = src[i];
        const u32 n = c.head[4] < 256 ? c.head[4] : 256;
        const u32* list = exe::ptr<const u32>(c.head[5]);
        for (u32 i = 0; i < n; ++i) {
            for (int k = 0; k < 4; ++k) c.objs[i][k] = list[4 * i + k];
            if (c.objs[i][0]) c.objs[i][0] = reinterpret_cast<u32>(exe::ptr<const void>(c.objs[i][0]));  // the GUID
        }
        c.head[5] = reinterpret_cast<u32>(c.objs);
        c.addr = format;
        return c.head;
    }
    return nullptr;
#else
    return exe::ptr<const void>(format);
#endif
}

inline bool di_open(void* d, void* inst, void* wnd, u32 guid, u32 format, u32 level, u32 buffer) {
    at<u8>(d, indev::kAcquired) = 0;
    at<u32>(d, indev::kDevice) = 0;
    if (!di() && sys::di_create(inst, 0x700, &di()) != 0 && sys::di_create(inst, 0x300, &di()) != 0) return false;
    exe::ref<int32_t>(indev::kDiUsers) = int32_t(exe::ref<u32>(indev::kDiUsers) + 1);
    if (com(di(), kGetDeviceStatus, exe::ptr<const void>(guid)) != 0) return false;
    if (com(di(), kCreateDevice, exe::ptr<const void>(guid), &at<u32>(d, indev::kDevice), static_cast<void*>(nullptr)) != 0)
        return false;
    const u32 dev = at<u32>(d, indev::kDevice);
    if (com(dev, kSetDataFormat, di_format(format)) != 0) return false;
    if (com(at<u32>(d, indev::kDevice), kSetCooperativeLevel, wnd, level) != 0) return false;
    u32 dipdw[5] = {0x14, 0x10, 0, 0, buffer};  // DIPROPDWORD: header (size, header size, object, how), value
    if (com(at<u32>(d, indev::kDevice), kSetProperty, di_prop(1), static_cast<const void*>(dipdw)) != 0) return false;  // DIPROP_BUFFERSIZE
    return vcall<bool>(d, 2);
}
// The constructors' failure path: slot 3 (unacquire), the device released,
// the shared IDirectInputA's use dropped.
inline void di_ctor_failed(void* d) {
    vcall(d, 3);
    release(d, indev::kDevice);
    release_di();
}
}  // namespace input_detail

// 0x410510 (instance, window): the keyboard opened: GUID_SysKeyboard
// (0x43cc80), c_dfDIKeyboard (0x43cd40), DISCL_NONEXCLUSIVE | DISCL_FOREGROUND,
// a buffer of 0x8000 records.
inline bool PUX_THISCALL dikbd_open_0x410510(void* k, void* inst, void* wnd) {
    return input_detail::di_open(k, inst, wnd, 0x43cc80, 0x43cd40, 6, 0x8000);
}
// 0x410840 (instance, window): the mouse: GUID_SysMouse (0x43cc90),
// c_dfDIMouse (0x43cd58), DISCL_EXCLUSIVE | DISCL_FOREGROUND, 0x1000 records.
inline bool PUX_THISCALL dimouse_open_0x410840(void* m, void* inst, void* wnd) {
    return input_detail::di_open(m, inst, wnd, 0x43cc90, 0x43cd58, 5, 0x1000);
}
// 0x410420 (window): SetActiveWindow, then opened with GetModuleHandleA(0).
inline void* PUX_THISCALL dikbd_ctor_0x410420(void* k, void* wnd) {
    at<u32>(k, indev::kEvents) = 0;
    set_vtable(k, input_vt::di_keyboard());
    sys::set_active_window(wnd);
    if (!dikbd_open_0x410510(k, sys::module_handle(), wnd)) input_detail::di_ctor_failed(k);
    return k;
}
// 0x410740 (window): the same for the mouse.
inline void* PUX_THISCALL dimouse_ctor_0x410740(void* m, void* wnd) {
    at<u32>(m, indev::kEvents) = 0;
    set_vtable(m, input_vt::di_mouse());
    sys::set_active_window(wnd);
    if (!dimouse_open_0x410840(m, sys::module_handle(), wnd)) input_detail::di_ctor_failed(m);
    return m;
}
// 0x4107c0: slot 1, present: the device was created.
inline bool PUX_THISCALL didev_present_0x4107c0(void* d) { return at<u32>(d, indev::kDevice) != 0; }
// 0x410650: slot 2, Acquire; acquired if it succeeded.
inline bool PUX_THISCALL didev_acquire_0x410650(void* d) {
    const u32 dev = at<u32>(d, indev::kDevice);
    if (!dev) return false;
    if (input_detail::com(dev, input_detail::kAcquire) != 0) return false;
    at<u8>(d, indev::kAcquired) = 1;
    return true;
}
// 0x410980: slot 3, Unacquire.
inline bool PUX_THISCALL didev_unacquire_0x410980(void* d) {
    const u32 dev = at<u32>(d, indev::kDevice);
    if (!dev) return false;
    if (input_detail::com(dev, input_detail::kUnacquire) != 0) return false;
    at<u8>(d, indev::kAcquired) = 0;
    return true;
}
namespace input_detail {
// 0x4104a0 / 0x4107d0 (flags): slot 0. Unacquired (0x410980, called
// directly), the device and the shared IDirectInputA released, then the base's.
inline void* di_delete(void* d, u32 flags, void* const* vt) {
    set_vtable(d, vt);
    didev_unacquire_0x410980(d);
    release(d, indev::kDevice);
    release_di();
    set_vtable(d, input_vt::base());
    if (flags & 1) ::operator delete(d);
    return d;
}
}  // namespace input_detail
inline void* PUX_THISCALL dikbd_delete_0x4104a0(void* k, u32 flags) { return input_detail::di_delete(k, flags, input_vt::di_keyboard()); }
inline void* PUX_THISCALL dimouse_delete_0x4107d0(void* m, u32 flags) { return input_detail::di_delete(m, flags, input_vt::di_mouse()); }

// 0x410680 (event): slot 4 of the keyboard. Acquired first if it is not;
// one record of GetDeviceData (DI_OK or DI_BUFFEROVERFLOW): type 1 (bit 7 of
// the data: down) or 2, the value the key (dwOfs), the time its time stamp.
// The event's links are not written.
inline bool PUX_THISCALL dikbd_next_0x410680(void* k, void* ev) {
    using namespace input_detail;
    if (!ev) return false;
    if (!at<u32>(k, indev::kDevice)) return false;
    if (!at<u8>(k, indev::kAcquired) && !vcall<bool>(k, 2)) return false;
    u32 rec[4];  // DIDEVICEOBJECTDATA: dwOfs, dwData, dwTimeStamp, dwSequence
    u32 n = 1;
    const int32_t r = com(at<u32>(k, indev::kDevice), kGetDeviceData, 0x10u, static_cast<void*>(rec), &n, 0u);
    if (r != 0 && r != 1) return false;
    if (!n) return false;
    at<u32>(ev, inev::kTime) = rec[2];
    at<u32>(ev, inev::kValue) = rec[0];
    at<u32>(ev, inev::kType) = static_cast<int8_t>(static_cast<u8>(rec[1])) < 0 ? 1u : 2u;
    return true;
}

// 0x410a30: the mouse's buffered records (counted with DIGDD_PEEK, then read
// into a new array) turned into queued events: DIMOFS_BUTTON0..3 type 5
// (down) or 6, the value the button; DIMOFS_X 7, _Y 8, _Z 9, the value the
// data; the time the record's. (Another offset would leave the type as
// allocated: c_dfDIMouse has no other.) A failed second read leaks the array,
// as the original.
inline void PUX_THISCALL dimouse_fill_0x410a30(void* m) {
    using namespace input_detail;
    u32 n = 0xffffffffu;
    int32_t r = com(at<u32>(m, indev::kDevice), kGetDeviceData, 0x10u, static_cast<void*>(nullptr), &n, 1u);  // DIGDD_PEEK
    if (r == 1 || r != 0) return;
    if (!n) return;
    u32* buf = static_cast<u32*>(::operator new(n << 4));
    r = com(at<u32>(m, indev::kDevice), kGetDeviceData, 0x10u, static_cast<void*>(buf), &n, 0u);
    if (r == 1 || r != 0) return;
    if (!n) return;
    for (u32 i = 0; i < n; ++i) {
        const u32* rec = buf + 4 * i;
        u8* e = event_new(m);
        if (!e) continue;
        at<u32>(e, inev::kTime) = rec[2];
        at<u32>(e, inev::kValue) = rec[0];
        const u32 ofs = rec[0];
        if (ofs >= 0xc && ofs <= 0xf) {
            at<u32>(e, inev::kType) = static_cast<int8_t>(static_cast<u8>(rec[1])) < 0 ? 5u : 6u;
            at<u32>(e, inev::kValue) = ofs - 0xc;
        } else if (ofs == 0) {
            at<u32>(e, inev::kType) = 7;
            at<u32>(e, inev::kValue) = rec[1];
        } else if (ofs == 4) {
            at<u32>(e, inev::kType) = 8;
            at<u32>(e, inev::kValue) = rec[1];
        } else if (ofs == 8) {
            at<u32>(e, inev::kType) = 9;
            at<u32>(e, inev::kValue) = rec[1];
        }
    }
    ::operator delete(buf);
}
// 0x4109b0 (event): slot 4 of the mouse. Acquired first if it is not; the
// buffered records queued (0x410a30); then the first queued event.
inline bool PUX_THISCALL dimouse_next_0x4109b0(void* m, void* ev) {
    if (!ev || !at<u32>(m, indev::kDevice)) return false;
    if (!at<u8>(m, indev::kAcquired) && !vcall<bool>(m, 2)) return false;
    dimouse_fill_0x410a30(m);
    return input_detail::event_pop(m, ev);
}

// ---- DIJoystick (0xa0, vtable 0x43c7e4) ---------------------------------------

// 0x411010 (instance, joystick): the EnumDevices callback (stdcall): the
// instance GUID (DIDEVICEINSTANCE +0x04) copied to +0x0c; DIENUM_STOP.
inline int PUX_STDCALL dijoy_enum_0x411010(const void* inst, void* j) {
    for (unsigned i = 0; i < 16; i += 4) at<u32>(j, indev::kGuid + i) = at<u32>(const_cast<void*>(inst), 4 + i);
    return 0;
}

// 0x410ce0 (instance, window): the first attached joystick opened (DirectInput
// 7 only): enumerated (DIDEVTYPE_JOYSTICK, DIEDFL_ATTACHEDONLY), created,
// its IDirectInputDevice2A, c_dfDIJoystick (0x43cd70), DISCL_EXCLUSIVE |
// DISCL_FOREGROUND, absolute axes, no calibration, saturation 10000, dead
// zone 100, range 0..10000; six axes, no button seen. A wheel (DIDEVTYPE
// subtype 6) with force feedback gets a constant force (GUID 0x43cc70) on
// the x axis: infinite, gain 10000, magnitude 0. Then slot 2 (acquire),
// whose result is returned. Any failure: false. (No joystick: the instance
// GUID stays as allocated and CreateDevice fails.)
inline bool PUX_THISCALL dijoy_open_0x410ce0(void* j, void* inst, void* wnd) {
    using namespace input_detail;
    at<u32>(j, indev::kEffect) = 0;
    at<u8>(j, indev::kAcquired) = 0;
    at<u32>(j, indev::kJoyDevice) = 0;
    at<u32>(j, indev::kJoyDevice2) = 0;
    if (!di() && sys::di_create(inst, 0x700, &di()) != 0) return false;
    exe::ref<int32_t>(indev::kDiUsers) = int32_t(exe::ref<u32>(indev::kDiUsers) + 1);
    if (com(di(), kEnumDevices, 4u, static_cast<EnumCb>(&dijoy_enum_0x411010), j, 1u) != 0) return false;
    if (com(di(), kCreateDevice, static_cast<const void*>(&at<u8>(j, indev::kGuid)), &at<u32>(j, indev::kJoyDevice),
            static_cast<void*>(nullptr)) != 0)
        return false;
    if (com(at<u32>(j, indev::kJoyDevice), kQueryInterface, exe::ptr<const void>(0x43cd30), &at<u32>(j, indev::kJoyDevice2)) != 0)
        return false;  // IID_IDirectInputDevice2A
    const auto dev2 = [&] { return at<u32>(j, indev::kJoyDevice2); };
    if (com(dev2(), kSetDataFormat, di_format(0x43cd70)) != 0) return false;
    if (com(dev2(), kSetCooperativeLevel, wnd, 5u) != 0) return false;
    u32 dipdw[5] = {0x14, 0x10, 0, 0, 0};  // DIPROPDWORD
    if (com(dev2(), kSetProperty, di_prop(2), static_cast<const void*>(dipdw)) != 0) return false;  // DIPROP_AXISMODE: absolute
    dipdw[4] = 0;
    if (com(dev2(), kSetProperty, di_prop(10), static_cast<const void*>(dipdw)) != 0) return false;  // DIPROP_CALIBRATIONMODE
    dipdw[4] = 10000;
    if (com(dev2(), kSetProperty, di_prop(6), static_cast<const void*>(dipdw)) != 0) return false;  // DIPROP_SATURATION
    dipdw[4] = 100;
    if (com(dev2(), kSetProperty, di_prop(5), static_cast<const void*>(dipdw)) != 0) return false;  // DIPROP_DEADZONE
    u32 range[6] = {0x18, 0x10, 0, 0, 0, 10000};                                                  // DIPROPRANGE
    if (com(dev2(), kSetProperty, di_prop(4), static_cast<const void*>(range)) != 0) return false;   // DIPROP_RANGE
    at<u32>(j, indev::kAxisNext) = 0;
    at<u32>(j, indev::kAxes) = 6;
    for (unsigned i = 0; i < 0x20; i += 4) at<u32>(j, indev::kButtonsSeen + i) = 0;
    u32 caps[11] = {};  // DIDEVCAPS
    caps[0] = 0x2c;
    if (com(dev2(), kGetCapabilities, static_cast<void*>(caps)) != 0) return false;
    if ((caps[2] & 0xff00) == 0x600 && (caps[1] & 0x100)) {  // DIDEVTYPEJOYSTICK_WHEEL, DIDC_FORCEFEEDBACK
        u32 axis = 0, magnitude = 0, direction = 0;          // DIJOFS_X; DICONSTANTFORCE; the direction
        u32 eff[14] = {};                                    // DIEFFECT
        eff[0] = 0x38;
        eff[1] = 0x12;         // DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS
        eff[2] = 0xffffffffu;  // INFINITE
        eff[4] = 10000;        // gain
        eff[5] = 0xffffffffu;  // DIEB_NOTRIGGER
        eff[7] = 1;            // one axis
        eff[11] = 4;           // sizeof(DICONSTANTFORCE)
        const auto addr = [](u32* p) {  // a pointer field of the 32-bit DIEFFECT
#if defined(PUX_SUBST) || defined(PUX_STANDALONE)  // the real DirectInput
            return reinterpret_cast<u32>(p);
#else
            (void)p;
            return 0u;  // natively never used: the emulation has no force feedback
#endif
        };
        eff[8] = addr(&axis);
        eff[9] = addr(&direction);
        eff[12] = addr(&magnitude);
        com(dev2(), kCreateEffect, exe::ptr<const void>(0x43cc70), static_cast<const void*>(eff), &at<u32>(j, indev::kEffect),
            static_cast<void*>(nullptr));  // the result is not checked
    }
    return vcall<bool>(j, 2);
}

// 0x410ba0 (window): SetActiveWindow, then opened (0x410ce0) with
// GetModuleHandleA(0); on failure slot 3, the effect, both devices and the
// shared IDirectInputA released.
inline void* PUX_THISCALL dijoy_ctor_0x410ba0(void* j, void* wnd) {
    using namespace input_detail;
    at<u32>(j, indev::kEvents) = 0;
    set_vtable(j, input_vt::di_joystick());
    sys::set_active_window(wnd);
    if (!dijoy_open_0x410ce0(j, sys::module_handle(), wnd)) {
        vcall(j, 3);
        release(j, indev::kEffect);
        release(j, indev::kJoyDevice2);
        release(j, indev::kJoyDevice);
        release_di();
    }
    return j;
}
// 0x410c40: slot 1, present: the IDirectInputDevice2 was had.
inline bool PUX_THISCALL dijoy_present_0x410c40(void* j) { return at<u32>(j, indev::kJoyDevice2) != 0; }
// 0x411040: slot 2, Acquire, then the effect started (once, no flags).
inline bool PUX_THISCALL dijoy_acquire_0x411040(void* j) {
    using namespace input_detail;
    const u32 dev = at<u32>(j, indev::kJoyDevice2);
    if (!dev) return false;
    if (com(dev, kAcquire) != 0) return false;
    if (const u32 eff = at<u32>(j, indev::kEffect)) com(eff, kStart, 1u, 0u);
    at<u8>(j, indev::kAcquired) = 1;
    return true;
}
// 0x411080: slot 3, Unacquire.
inline bool PUX_THISCALL dijoy_unacquire_0x411080(void* j) {
    const u32 dev = at<u32>(j, indev::kJoyDevice2);
    if (!dev) return false;
    if (input_detail::com(dev, input_detail::kUnacquire) != 0) return false;
    at<u8>(j, indev::kAcquired) = 0;
    return true;
}
// 0x410c50 (flags): slot 0. Unacquired (0x411080, called directly), the
// effect, both devices and the shared IDirectInputA released, then the base's.
inline void* PUX_THISCALL dijoy_delete_0x410c50(void* j, u32 flags) {
    using namespace input_detail;
    set_vtable(j, input_vt::di_joystick());
    dijoy_unacquire_0x411080(j);
    release(j, indev::kEffect);
    release(j, indev::kJoyDevice2);
    release(j, indev::kJoyDevice);
    release_di();
    set_vtable(j, input_vt::base());
    if (flags & 1) ::operator delete(j);
    return j;
}

// 0x4110b0 (event): slot 4 of the joystick, one event per call. Acquired
// first if it is not. With no axis reported yet, Poll and GetDeviceState (any
// failure: false). Then each axis in turn, every time (the type, the value
// (v - 5000) x 255 / 5000 truncated, y inverted, the time GetTickCount);
// then the first button whose bit 7 differs from what was last reported
// (0xa pressed, 0xb released, the value its index); with none left, the
// next call polls again (false now). The event's links are not written.
inline bool PUX_THISCALL dijoy_next_0x4110b0(void* j, void* ev) {
    using namespace input_detail;
    if (!ev || !at<u32>(j, indev::kJoyDevice2)) return false;
    if (!at<u8>(j, indev::kAcquired) && !vcall<bool>(j, 2)) return false;
    if (at<int32_t>(j, indev::kAxisNext) == 0) {
        if (com(at<u32>(j, indev::kJoyDevice2), kPoll) != 0) return false;
        if (com(at<u32>(j, indev::kJoyDevice2), kGetDeviceState, 0x50u, static_cast<void*>(&at<u8>(j, indev::kState))) != 0)
            return false;
    }
    // case: (type, DIJOYSTATE field, inverted)
    static constexpr u8 kType[6] = {0xc, 0xe, 0x10, 0xd, 0xf, 0x11};
    while (at<int32_t>(j, indev::kAxisNext) < at<int32_t>(j, indev::kAxes)) {
        const int32_t i = at<int32_t>(j, indev::kAxisNext);
        at<int32_t>(j, indev::kAxisNext) = i + 1;
        if (u32(i) > 5) continue;  // past the original's jump table: the next index
        at<u32>(ev, inev::kTime) = sys::tick_count();
        at<u32>(ev, inev::kType) = kType[i];
        const int32_t raw = at<int32_t>(j, indev::kState + 4 * unsigned(i));
        const int32_t d = i == 1 ? int32_t(5000u - u32(raw)) : int32_t(u32(raw) - 5000u);
        at<int32_t>(ev, inev::kValue) = int32_t(u32(d) * 255u) / 5000;
        return true;
    }
    for (unsigned b = 0; b < 0x20; ++b) {
        const u8 now = at<u8>(j, indev::kButtonsNow + b) >> 7;
        if (now == at<u8>(j, indev::kButtonsSeen + b)) continue;
        at<u32>(ev, inev::kTime) = sys::tick_count();
        at<u32>(ev, inev::kValue) = b;
        at<u8>(j, indev::kButtonsSeen + b) = now;
        at<u32>(ev, inev::kType) = now ? 0xau : 0xbu;
        return true;
    }
    at<u32>(j, indev::kAxisNext) = 0;
    return false;
}

// 0x411330 (direction, force, seconds): the wheel's constant force, from the
// render frame (game +0x70). Nothing without the effect. The magnitude is
// force + sin(seconds x 50) x |force| x 0.25 (a shake), kept in -1..1, x
// 10000; the direction direction x 100 (both _ftol); SetParameters with
// DIEP_DIRECTION | DIEP_TYPESPECIFICPARAMS | DIEP_START (0x20000140).
template <class X>
void joystick_force_0x411330(void* j, float direction, float force, float seconds) {
    using namespace input_detail;
    using Fp = pux::cc::Fpu<X>;
    const u32 eff = at<u32>(j, indev::kEffect);
    if (!eff) return;
    X m = Fp::trig_mul(xabs(X(force)), Fp::sin_t(X(seconds) * X(50.0f))) * X(0.25) + X(force);  // 0x43c808, 0x43c800
    if (m > X(1.0f)) m = X(1.0f);                                                                   // 0x43c530
    else if (!(m >= X(-1.0f))) m = X(-1.0f);  // 0x43c778; PUE1: test ah, 1; je: below or NaN (PT-BR: jp)
    int32_t dir = static_cast<int32_t>(static_cast<i64>(X(direction) * X(100.0f)));                // 0x43c6f4
    int32_t mag = static_cast<int32_t>(static_cast<i64>(m * X(10000.0f)));                         // 0x43c520
    u32 p[14] = {};  // DIEFFECT
    p[0] = 0x38;
    p[1] = 0x12;
    p[7] = 1;
    p[11] = 4;
#if defined(PUX_SUBST) || defined(PUX_STANDALONE)  // the real DirectInput
    p[9] = reinterpret_cast<u32>(&dir);
    p[12] = reinterpret_cast<u32>(&mag);
#else
    (void)dir, (void)mag;  // natively never reached: the emulation has no force feedback
#endif
    com(eff, kSetParameters, static_cast<const void*>(p), 0x20000140u);
}

// ---- the input handlers --------------------------------------------------------

namespace input_detail {

// The modifier flags from DirectInput keys (1 down, 2 up), and an arrow's
// press time wanted (+0x161f..+0x1622: the game time +0x10e0 copied to
// +0x1628..+0x1640 when it goes down).
inline void arrow(Game* g, bool down, unsigned want, unsigned when) {
    if (down && at<u8>(g, want)) at<i64>(g, when) = at<i64>(g, 0x10e0);
}
inline void modifiers_dik(Game* g, bool down, int32_t v) {
    const u8 d = down ? 1 : 0;
    switch (v) {
    case 0x1d: at<u8>(g, 0x8a) = d; break;  // DIK_LCONTROL
    case 0x9d: at<u8>(g, 0x8b) = d; break;  // DIK_RCONTROL
    case 0x2a: at<u8>(g, 0x8d) = d; break;  // DIK_LSHIFT
    case 0x36: at<u8>(g, 0x8e) = d; break;  // DIK_RSHIFT
    case 0x38: at<u8>(g, 0x90) = d; break;  // DIK_LMENU
    case 0xb8: at<u8>(g, 0x91) = d; break;  // DIK_RMENU
    case 0xdb: at<u8>(g, 0x93) = d; break;  // DIK_LWIN
    case 0xdc: at<u8>(g, 0x94) = d; break;  // DIK_RWIN
    case 0xc8: arrow(g, down, 0x160f, 0x1618); break;
    case 0xd0: arrow(g, down, 0x1610, 0x1620); break;
    case 0xcb: arrow(g, down, 0x1611, 0x1628); break;
    case 0xcd: arrow(g, down, 0x1612, 0x1630); break;
    default: break;
    }
    at<u8>(g, 0x89) = at<u8>(g, 0x8b) | at<u8>(g, 0x8a);
    at<u8>(g, 0x8c) = at<u8>(g, 0x8e) | at<u8>(g, 0x8d);
    at<u8>(g, 0x8f) = at<u8>(g, 0x91) | at<u8>(g, 0x90);
    at<u8>(g, 0x92) = at<u8>(g, 0x94) | at<u8>(g, 0x93);
    at<u8>(g, 0x88) = at<u8>(g, 0x92) | at<u8>(g, 0x8f) | at<u8>(g, 0x8c) | at<u8>(g, 0x89);
}
// From window keys (3 down, 4 up): Shift and Ctrl set both sides; Alt and the
// Windows keys cleared.
inline void modifiers_vk(Game* g, bool down, int32_t v) {
    const u8 d = down ? 1 : 0;
    switch (v) {
    case 0x10: at<u8>(g, 0x8e) = d, at<u8>(g, 0x8d) = d, at<u8>(g, 0x8c) = d; break;  // VK_SHIFT
    case 0x11: at<u8>(g, 0x8b) = d, at<u8>(g, 0x8a) = d, at<u8>(g, 0x89) = d; break;  // VK_CONTROL
    case 0x26: arrow(g, down, 0x160f, 0x1618); break;
    case 0x28: arrow(g, down, 0x1610, 0x1620); break;
    case 0x25: arrow(g, down, 0x1611, 0x1628); break;
    case 0x27: arrow(g, down, 0x1612, 0x1630); break;
    default: break;
    }
    at<u8>(g, 0x8f) = 0;
    at<u8>(g, 0x88) = at<u8>(g, 0x8c) | at<u8>(g, 0x89);
    at<u8>(g, 0x92) = 0;
}

inline void request(Game* g, u32 sub, u32 req) {  // +0x288, then +0x284
    at<u32>(g, 0x288) = sub;
    at<u32>(g, 0x284) = req;
}
inline void back_to_state(Game* g, u32 sub2) {  // +0x28c, then +0x284 = the state
    at<u32>(g, 0x28c) = sub2;
    at<u32>(g, 0x284) = at<u32>(g, 0x294);
}
// 0x41ed86: the championship's next race (+0x20 < +0x24: sub-state 0xc) or its
// end (8).
inline void championship_next(Game* g) {
    u8* c = ptr<u8>(g, 0x1220);
    back_to_state(g, at<int32_t>(c, 0x20) < at<int32_t>(c, 0x24) ? 0xcu : 8u);
}

// The towns (+0x1240; next +0x110, prev +0x114) the town choice may stop on:
// one of the mode's (+0x145..+0x147 for modes 1..3), unlocked (+0x144) unless
// every town is (+0x12c3), with a picture (+0x178).
inline bool town_choosable(Game* g, u8* t) {
    const u32 mode = at<u32>(g, 0x2a0);
    if (mode == 1 && !at<u8>(t, 0x145)) return false;
    if (mode == 2 && !at<u8>(t, 0x146)) return false;
    if (mode == 3 && !at<u8>(t, 0x147)) return false;
    if (!at<u8>(g, 0x12b3) && at<u8>(t, 0x144)) return false;
    return ptr<GtTextureReference>(t, 0x178)->GetTexture() != nullptr;
}
// The list's first (last) town. With no town at all the original loops for
// ever (here too: the read is volatile, so the loop is defined).
inline u8* towns_first(Game* g) {
    u32 w;
    while (!(w = *reinterpret_cast<volatile u32*>(&at<u32>(g, 0x1238)))) {
    }
    return ptr_from_bits<u8>(w);
}
inline u8* towns_last(Game* g) {
    u8* t = towns_first(g);
    while (u8* n = ptr<u8>(t, 0x110)) t = n;
    return t;
}
// 0x41ee7d / 0x41ef57: the town choice (+0x12cc) moved back / on, wrapping,
// to the next choosable town (or back to itself).
inline void town_prev(Game* g) {
    u8* t = ptr<u8>(g, 0x12c0);
    for (;;) {
        t = t ? ptr<u8>(t, 0x114) : towns_last(g);
        if (!t) t = towns_last(g);
        if (t == ptr<u8>(g, 0x12c0) || town_choosable(g, t)) break;
    }
    set_ptr(g, 0x12c0, t);
}
inline void town_next(Game* g) {
    u8* t = ptr<u8>(g, 0x12c0);
    for (;;) {
        t = t ? ptr<u8>(t, 0x110) : towns_first(g);
        if (!t) t = towns_first(g);
        if (t == ptr<u8>(g, 0x12c0) || town_choosable(g, t)) break;
    }
    set_ptr(g, 0x12c0, t);
}
// 0x41effd / 0x41f041: the two choices +0x12d4 (0..4, wrapping) and +0x12d8
// (1..5, kept) moved together.
inline void choice_up(Game* g) {
    int32_t& a = at<int32_t>(g, 0x12c8);
    a = int32_t(u32(a) - 1);
    if (a < 0) a = 4;
    int32_t& b = at<int32_t>(g, 0x12cc);
    b = int32_t(u32(b) - 1);
    if (b < 1) b = 1;
}
inline void choice_down(Game* g) {
    int32_t& a = at<int32_t>(g, 0x12c8);
    a = int32_t(u32(a) + 1);
    if (a >= 5) a = 0;
    int32_t& b = at<int32_t>(g, 0x12cc);
    b = int32_t(u32(b) + 1);
    if (b > 5) b = 5;
}

// 0x41f565 / 0x41f632: a screenshot (unless +0x20 or no device): the folder
// "ScreenShots" (0x441cc4) made, the first "ScreenShots\image%03d.tga"
// (0x441ca8) that does not open ("rb", 0x440104), the screen read into a TGA
// image (GtDevice slot 42) and saved.
inline void screenshot(Game* g) {
    GtDevice* dev = ptr<GtDevice>(g, 0x12d8);
    if (!dev || at<u8>(g, 0x20)) return;
    sys::create_directory(exe::str(0x441cc4));
    char name[0x104];
    for (u32 i = 0;; ++i) {
        crt::sprintf(name, exe::str(0x441ca8), i);
        crt::File* f = crt::fopen(name, exe::str(0x440104));
        if (!f) break;
        crt::fclose(f);
    }
#ifdef PUX_SUBST
    // GtTga's constructor inlined: GtImage's, then GtTga's vftable (Cc.dll's,
    // whose address the exe's import slot 0x43c198 holds).
    alignas(4) u8 raw[sizeof(GtImage)];
    GtImage* img = new (raw, Place{}) GtImage();
    at<u32>(img, 0) = *reinterpret_cast<const u32*>(0x43c198);
    if (GtImage* r = dev->ReadScreen(img)) r->Save(name);
    img->GtImage::~GtImage();
#else
    GtTga img;
    if (GtImage* r = dev->ReadScreen(&img)) r->Save(name);
#endif
}
inline void toggle_with_ctrl(Game* g, unsigned off) {
    if (at<u8>(g, 0x89)) at<u8>(g, off) = at<u8>(g, off) == 0;
}
// The keys of every state (PUE1's 0x41e040, from its two jump tables 0x41f294.. and
// 0x41f3f0/0x41f4c4; PT-BR 0x41f536): Print Screen a screenshot; Ctrl with § (VK
// 0xdc; DIK_GRAVE 0x29) the console +0x309, F the FPS graph +0x12e8, B boxes
// +0x12e4, P players +0x12e5, S sounds +0x12e6, I bodies +0x12e7. PT-BR has Ctrl+D
// for the console and Ctrl+L for a location display PUE1 lacks (10.4.5).
inline void global_keys(Game* g, u8* ev) {
    const u32 type = at<u32>(ev, inev::kType);
    const int32_t v = at<int32_t>(ev, inev::kValue);
    if (type == 1) {
        switch (v) {
        case 0xb7: screenshot(g); break;  // DIK_SYSRQ
        case 0x29: toggle_with_ctrl(g, 0x309); break;  // DIK_GRAVE (§ on a Swedish keyboard)
        case 0x21: toggle_with_ctrl(g, 0x12e8); break;
        case 0x30: toggle_with_ctrl(g, 0x12e4); break;
        case 0x19: toggle_with_ctrl(g, 0x12e5); break;
        case 0x1f: toggle_with_ctrl(g, 0x12e6); break;
        case 0x17: toggle_with_ctrl(g, 0x12e7); break;
        default: break;
        }
    } else if (type == 3) {
        switch (v) {
        case 0x2c: screenshot(g); break;  // VK_SNAPSHOT
        case 0xdc: toggle_with_ctrl(g, 0x309); break;  // VK_OEM_5 (§)
        case 0x46: toggle_with_ctrl(g, 0x12e8); break;
        case 0x42: toggle_with_ctrl(g, 0x12e4); break;
        case 0x50: toggle_with_ctrl(g, 0x12e5); break;
        case 0x53: toggle_with_ctrl(g, 0x12e6); break;
        case 0x49: toggle_with_ctrl(g, 0x12e7); break;
        default: break;
        }
    }
}

// State 1 (the frontend; 0x41f342). Any key clears the attract-mode timer
// (+0x1288). With the intro AVI on (+0x128c), a key that leaves (ok_or_back)
// ends it (0x4288e0's releases, inlined) and starts CD track 2; else, with no
// modifier held, the key goes to the frontend's menu, and the item reached
// becomes string 0x11's (from another): +0x2a8 = 1. In sub-state 1, Ctrl+D
// (Shift: +0x1168 = 1, else 0) sets the attract-mode timer to 300.
template <class X>
void state1_keys(Game* g, u8* ev) {
    const u32 type = at<u32>(ev, inev::kType);
    const int32_t v = at<int32_t>(ev, inev::kValue);
    if (type >= 1 && type <= 4) at<u32>(g, 0x1278) = 0;
    if (ptr<u8>(g, 0x127c) && ok_or_back(type, v)) {
        game_0x4288e0(g);
        fn_0x424670(g, 2);
    } else if (!at<u8>(g, 0x88)) {
        bool was = false;
        if (u8* it = ptr<u8>(ptr<u8>(g, 0x98), 0x50))
            was = crt::strcmp(ptr<char>(it, 0x1c), lang_get_0x411de0(ptr<u8>(g, 0x12b8), 0x11)) == 0;
        menu_key_0x428e40<X>(ptr<void>(g, 0x98), ev);
        u8* it = ptr<u8>(ptr<u8>(g, 0x98), 0x50);
        if (!was && it && crt::strcmp(ptr<char>(it, 0x1c), lang_get_0x411de0(ptr<u8>(g, 0x12b8), 0x11)) == 0)
            at<u8>(g, 0x2a8) = 1;
    }
    if (at<u32>(g, 0x298) == 1 && ((type == 1 && v == 0x20) || (type == 3 && v == 0x44)) && at<u8>(g, 0x89)) {
        at<u8>(g, 0x1168) = at<u8>(g, 0x8c) ? 1 : 0;
        at<u32>(g, 0x1278) = 0x43960000u;  // 300.0f
    }
}

// State 2 (between races; 0x41e9d7), by sub-state +0x29c.
template <class X>
void state2_keys(Game* g, u8* ev) {
    const u32 type = at<u32>(ev, inev::kType);
    const int32_t v = at<int32_t>(ev, inev::kValue);
    switch (at<u32>(g, 0x29c)) {
    case 0xb: case 0xc: case 0xd: case 0xe: case 0xf:  // menus: the key to the menu, which is shown again
        if (!at<u8>(g, 0x88)) menu_key_0x428e40<X>(ptr<void>(g, 0x98), ev);
        if (!at<u8>(ptr<u8>(g, 0x98), 0x44)) menu_activate_0x428e30(ptr<void>(g, 0x98));
        return;
    case 8: {  // the championship's result: its record
        if (!ok_or_back(type, v)) return;
        u8* p = ptr<u8>(g, 0x12d0);
        at<u32>(p, 0x4c) = at<u32>(p, 0x50);
        void* rec = config_record_0x40efc0(ptr<void>(g, 0x78), ptr<const char>(g, 0x1220), 0xffffffffu);
        if (record_add_points_0x40f960(rec, ptr<void>(g, 0x12d0))) {
            at<u32>(g, 0x28c) = 7;
            at<u32>(g, 0x290) = 0;
            at<u32>(g, 0x284) = 2;
            return;
        }
        at<u32>(g, 0x284) = at<u32>(g, 0x294);
        at<u8>(g, 0x1613) = 0;
        at<u32>(g, 0x28c) = 0xf;
        [[fallthrough]];  // the original's code runs into sub-state 2's
    }
    case 2:  // the town's CD track, then state 3
        if (!ok_or_back(type, v)) return;
        if (const u32 track = at<u32>(ptr<u8>(g, 0x12bc), 0x134)) fn_0x424670(g, track);
        at<u32>(g, 0x284) = 3;
        return;
    case 4:
        if ((type == 1 && v == 1) || (type == 3 && v == 0x1b)) request(g, 1, 1);
        return;
    case 5:
        if (!ok_or_back(type, v)) return;
        if (at<i64>(g, 0x1148) < 600000) at<i64>(g, 0x1148) = 600000;
        else at<u32>(g, 0x284) = 2, at<u32>(g, 0x28c) = 6;
        return;
    case 6: {  // a race's result: a record (modes 1, 2 outside network games), else on
        if (!ok_or_back(type, v)) return;
        const u32 mode = at<u32>(g, 0x2a0);
        void* r = nullptr;
        u8* town = ptr<u8>(g, 0x12bc);
        if (mode == 1 && at<u32>(g, 0x2a4) != 2) {
            const u32 i = at<u32>(g, 0x116c);
            void* rec = config_record_0x40efc0(ptr<void>(g, 0x78), ptr<const char>(town, 0x14c), exe::ref<u32>(0x43c860 + 8 * i));
            r = record_add_points_0x40f960(rec, ptr<void>(g, 0x12d0));
        } else if (mode == 2 && at<u32>(g, 0x2a4) != 2) {
            void* rec = config_record_0x40efc0(ptr<void>(g, 0x78), ptr<const char>(town, 0x14c), at<u32>(g, 0x1178));
            r = record_add_time_0x40fa70(rec, ptr<void>(g, 0x12d0));
        }
        if (r) {
            int32_t n = 0;
            for (u8* d = ptr<u8>(g, 0x1228); d; d = ptr<u8>(d, 4)) ++n;
            at<int32_t>(r, 0x34) = n - 1;
            at<u32>(g, 0x28c) = 7;
            at<u32>(g, 0x284) = at<u32>(g, 0x294);
            at<u32>(g, 0x288) = 3;
            return;
        }
        if (at<u32>(g, 0x2a4) == 3) {
            if (ptr<u8>(g, 0x12d0) != game_rank_0x41bda0(g)) {
                at<u32>(g, 0x284) = at<u32>(g, 0x294);
                at<u32>(g, 0x28c) = 0xb;
            } else {
                u8* c = ptr<u8>(g, 0x1220);
                at<int32_t>(c, 0x20) = int32_t(at<u32>(c, 0x20) + 1);
                championship_next(g);
            }
        } else {
            request(g, 3, 1);
        }
        return;
    }
    case 7: {  // choosing (game kind 0): the town (mode != 0) or a choice (mode 0)
        if (type != 1 && type != 3) return;
        const u32 kind = at<u32>(g, 0x2a4);
        if (kind == 0 && at<u32>(g, 0x2a0) != 0) {
            if (ok_or_back(type, v)) request(g, 1, 1);
            else if (type == 1 ? v == 0xcb : v == 0x25) town_prev(g);
            else if (type == 1 ? v == 0xcd : v == 0x27) town_next(g);
            else if (type == 1 ? v == 0xc8 : v == 0x26) choice_up(g);
            else if (type == 1 ? v == 0xd0 : v == 0x28) choice_down(g);
        } else if (kind == 0) {
            if (ok_or_back(type, v)) {
                request(g, 1, 1);
            } else if (type == 1 ? v == 0xcb : v == 0x25) {
                int32_t& c = at<int32_t>(g, 0x12c4);
                c = int32_t(u32(c) - 1);
                if (c < 0) c = 2;
            } else if (type == 1 ? v == 0xcd : v == 0x27) {
                int32_t& c = at<int32_t>(g, 0x12c4);
                c = int32_t(u32(c) + 1);
                if (c >= 3) c = 0;
            }
        } else {
            if (!ok_or_back(type, v)) return;
            if (kind == 3) {
                if (ptr<u8>(g, 0x12d0) != game_rank_0x41bda0(g)) {
                    at<u32>(g, 0x284) = at<u32>(g, 0x294);
                    at<u32>(g, 0x28c) = 0xb;
                } else {
                    u8* c = ptr<u8>(g, 0x1220);
                    if (at<int32_t>(c, 0x20) >= at<int32_t>(c, 0x24)) {
                        const u32 s = at<u32>(g, 0x294);
                        at<u8>(g, 0x1613) = 0;
                        at<u8>(g, 0x24) = 0;
                        at<u32>(g, 0x284) = s;
                        at<u32>(g, 0x28c) = 0xf;
                    } else {
                        at<int32_t>(c, 0x20) = int32_t(at<u32>(c, 0x20) + 1);
                        championship_next(g);
                    }
                }
            } else {
                request(g, 3, 1);
            }
        }
        return;
    }
    case 9:
        if (!ok_or_back(type, v)) return;
        obj_0x428e20(ptr<void>(g, 0x9c));
        request(g, 1, 1);
        return;
    case 0xa:  // up / down held (+0x64 / +0x65), then as 9
        if (type == 1 || type == 3) {
            if (type == 1 ? v == 0xc8 : v == 0x26) at<u8>(g, 0x64) = 1, at<u8>(g, 0x65) = 0;
            else if (type == 1 ? v == 0xd0 : v == 0x28) at<u8>(g, 0x65) = 1, at<u8>(g, 0x64) = 0;
        } else if (type == 2 || type == 4) {
            at<u8>(g, 0x64) = 0;
            at<u8>(g, 0x65) = 0;
        }
        if (!ok_or_back(type, v)) return;
        obj_0x428e20(ptr<void>(g, 0x9c));
        request(g, 1, 1);
        return;
    default: return;  // 3 and the others: nothing
    }
}

}  // namespace input_detail

// 0x41f590 (event): the driving controls (state 3). With the pause menu up
// (frontend +0x44) the key goes to it (no modifier held) and, outside network
// games, the pause follows the menu. In the attract demo (mode 4) a key or
// the mouse moving ends it. Else, by type (the car: the local player's +0x44):
//   1 / 3 (down): Esc the pause menu (paused unless a network game); Ctrl+Tab
//     the HUD; Up or A throttle, Down or Z brake, Left / Right steering,
//     Space horn, keypad + / - camera zoom out / in (the camera's car
//     +0x12e0), P pause (no modifier, not a network game), C the next camera
//     (+0x12a8, 0-5), Shift the rear-view mirror (+0x12ad, its last +0x12ac)
//   2 / 4 (up): each of these released
//   5 / 6: mouse buttons 0 throttle, 1 brake
//   7: mouse x: the steering +0x78 += x / 255, kept in -1..1
//   0xa: joystick button 0 the mirror, 1 the next camera; then as 0xb
//   0xb: button 0 the mirror released; then buttons 0 / 1 throttle / brake
//     full (pressed or released: the original's fall-through)
//   0xc / 0xe: joystick x / y the analog steering / the throttle-brake axis,
//     x / 255, when the settings' +0x30 is set (else 0)
template <class X>
void driving_keys_0x41f590(Game* g, void* ev) {
    using namespace input_detail;
    void* fe = ptr<void>(g, 0x98);
    if (at<u8>(fe, 0x44)) {
        if (!at<u8>(g, 0x88)) menu_key_0x428e40<X>(fe, ev);
        if (at<u32>(g, 0x2a4) != 2) at<u8>(g, 0x160c) = at<u8>(ptr<u8>(g, 0x98), 0x44);
        return;
    }
    const u32 type = at<u32>(ev, inev::kType);
    const auto leave_demo = [&] {  // 0x41fb9c
        at<u8>(fe, 0x44) = 0;
        at<u8>(g, 0x160c) = 0;
        obj_0x428e20(ptr<void>(g, 0x9c));
        request(g, 1, 1);
    };
    if ((type == 1 || type == 3 || type == 7 || type == 8 || type == 9) && at<u32>(g, 0x2a0) == 4) {
        leave_demo();
        return;
    }
    u8* p = ptr<u8>(g, 0x12d0);
    u8* car = p ? ptr<u8>(p, 0x44) : nullptr;
    const int32_t v = at<int32_t>(ev, inev::kValue);
    const auto pause_menu = [&] {  // 0x41fb2b
        obj_0x428e20(fe);
        menu_activate_0x428e30(ptr<void>(g, 0x98));
        if (at<u32>(g, 0x2a4) != 2) at<u8>(g, 0x160c) = 1;
    };
    const auto hud = [&] {  // 0x41fbc5
        if (at<u8>(g, 0x89)) at<u8>(g, 0x160d) = at<u8>(g, 0x160d) == 0;
    };
    const auto pause = [&] {  // 0x41fc91
        if (at<u8>(g, 0x88) || at<u32>(g, 0x2a4) == 2) return;
        at<u8>(g, 0x160c) = at<u8>(g, 0x160c) == 0;
    };
    const auto camera = [&] {  // 0x41fcc4
        u32& c = at<u32>(g, 0x1298);
        if (c <= 4) c = c + 1;
        else if (c == 5) c = 0;
    };
    const auto mirror = [&](u8 on) {  // 0x41fd4c, 0x41fe21
        const u8 was = at<u8>(g, 0x129d);
        at<u8>(g, 0x129d) = on;
        at<u8>(g, 0x129c) = was;
    };
    u8* cam = ptr<u8>(g, 0x12d4);
    switch (type) {
    case 1:
    case 3: {
        const bool dik = type == 1;
        const float on = 1.0f;
        if (dik ? v == 0x01 : v == 0x1b) {
            if (dik || at<u32>(g, 0x2a0) != 4) pause_menu();
            else leave_demo();
        } else if (dik ? v == 0x0f : v == 0x09) {
            hud();
        } else if (dik ? (v == 0x1e || v == 0xc8) : (v == 0x26 || v == 0x41)) {
            if (car) throttle(car, on);
        } else if (dik ? (v == 0x2c || v == 0xd0) : (v == 0x28 || v == 0x5a)) {
            if (car) brake(car, on);
        } else if (dik ? v == 0xcb : v == 0x25) {
            if (car) left(car, on);
        } else if (dik ? v == 0xcd : v == 0x27) {
            if (car) right(car, on);
        } else if (dik ? v == 0x39 : v == 0x20) {
            if (car) horn(car, true);
        } else if (dik ? v == 0x4e : v == 0x6b) {
            if (cam) zoom_out(cam, on);
        } else if (dik ? v == 0x4a : v == 0x6d) {
            if (cam) zoom_in(cam, on);
        } else if (dik ? v == 0x19 : v == 0x50) {
            pause();
        } else if (dik ? v == 0x2e : v == 0x43) {
            camera();
        } else if (dik ? (v == 0x2a || v == 0x36) : v == 0x10) {
            mirror(1);
        }
        return;
    }
    case 2:
    case 4: {
        const bool dik = type == 2;
        if (dik ? (v == 0x1e || v == 0xc8) : (v == 0x26 || v == 0x41)) {
            if (car) throttle(car, 0.0f);
        } else if (dik ? (v == 0x2c || v == 0xd0) : (v == 0x28 || v == 0x5a)) {
            if (car) brake(car, 0.0f);
        } else if (dik ? v == 0xcb : v == 0x25) {
            if (car) left(car, 0.0f);
        } else if (dik ? v == 0xcd : v == 0x27) {
            if (car) right(car, 0.0f);
        } else if (dik ? v == 0x39 : v == 0x20) {
            if (car) horn(car, false);
        } else if (dik ? v == 0x4e : v == 0x6b) {
            if (cam) zoom_out(cam, 0.0f);
        } else if (dik ? v == 0x4a : v == 0x6d) {
            if (cam) zoom_in(cam, 0.0f);
        } else if (dik ? (v == 0x2a || v == 0x36) : v == 0x10) {
            mirror(0);
        }
        return;
    }
    case 0xa:
        if (v == 0) mirror(1);
        else if (v == 1) camera();
        [[fallthrough]];
    case 0xb:
        if (v == 0) mirror(0);
        [[fallthrough]];
    case 5:
        if (v == 0) {
            if (car) throttle(car, 1.0f);
        } else if (v == 1) {
            if (car) brake(car, 1.0f);
        }
        return;
    case 6:
        if (v == 0) {
            if (car) throttle(car, 0.0f);
        } else if (v == 1) {
            if (car) brake(car, 0.0f);
        }
        return;
    case 7: {
        // fild; fmul 1/255 (0x43c974); fadd +0x78; compared before the store's rounding
        const X s = X(v) * X(exe::ref<float>(0x43c974)) + X(at<float>(g, 0x7c));
        at<float>(g, 0x7c) = F(s);
        if (s < X(-1.0f)) at<float>(g, 0x7c) = -1.0f;  // 0x43c778
        else if (s > X(1.0f)) at<float>(g, 0x7c) = 1.0f;  // 0x43c530
        return;
    }
    case 0xc:
    case 0xe:
        if (!car) return;
        {
            const float a = config_get_30_0x40f390(ptr<u8>(g, 0x78)) ? F(X(v) * X(exe::ref<float>(0x43c974))) : 0.0f;
            if (type == 0xc) analog_steer(car, a);
            else axis(car, a);
        }
        return;
    default: return;  // 8, 9, 0xd: nothing
    }
}

// 0x41e040 (device): the events of one device for the current state. Each
// event: a window key logged ("WMKEY: %02x", 0x441cd0); the modifier flags;
// the mouse's x clears +0x1118; then by state (+0x294): 1 the frontend, 2
// between races (by sub-state), 3 driving (0x41f590); then the keys of every
// state. At the end the last event copied out is unlinked (0x410150: its
// device's list is already empty).
template <class X>
void input_events_0x41e040(Game* g, void* dev) {
    using namespace input_detail;
    alignas(4) u8 ev[inev::kSize];
    event_clear_0x410140(ev);
    if (vcall<bool>(dev, 4, static_cast<void*>(ev))) {
        do {
            const u32 type = at<u32>(ev, inev::kType);
            if (type == 3) sys::log(g, exe::str(0x441cd0), at<u32>(ev, inev::kValue));
            const int32_t v = at<int32_t>(ev, inev::kValue);
            if (type == 1 || type == 2) modifiers_dik(g, type == 1, v);
            if (type == 3 || type == 4) modifiers_vk(g, type == 3, v);
            if (type == 7) at<i64>(g, 0x1118) = 0;
            switch (at<u32>(g, 0x294)) {
            case 1: state1_keys<X>(g, ev); break;
            case 2: state2_keys<X>(g, ev); break;
            case 3: driving_keys_0x41f590<X>(g, ev); break;
            default: break;
            }
            global_keys(g, ev);
        } while (vcall<bool>(dev, 4, static_cast<void*>(ev)));
    }
    event_unlink_0x410150(ev);
}

}  // namespace pux::pue1::game
