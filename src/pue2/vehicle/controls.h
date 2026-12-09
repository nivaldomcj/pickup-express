// The car's controls (Pickup.exe 0x4325b0..0x432860) and the driving keys of
// the game's input handler (0x41efa0; DirectInput key codes). docs/game/vehicle.md.
#pragma once

#include "vehicle/vehicle.h"

namespace pux::pue2::vehicle {

namespace detail {
// The setters: above 1 (the constant 0x43c548) stores 1, below the minimum
// (0 at 0x43c518, or -1 at 0x43c790 for the two axes) stores it, else the value.
inline void set_clamped(Car& car, unsigned off, float v, float lo) {
    float& f = field<float>(car, off);
    if (1.0f < v) f = 1.0f;
    else if (v < lo) f = lo;
    else f = v;
}
}  // namespace detail

inline void set_throttle(Car& c, float v) { detail::set_clamped(c, 0x104, v, 0.0f); }      // 0x4325b0
inline void set_brake(Car& c, float v) { detail::set_clamped(c, 0x108, v, 0.0f); }         // 0x432600
inline void set_left(Car& c, float v) { detail::set_clamped(c, 0x10c, v, 0.0f); }          // 0x432650
inline void set_right(Car& c, float v) { detail::set_clamped(c, 0x110, v, 0.0f); }         // 0x4326a0
inline void set_analog_steer(Car& c, float v) { detail::set_clamped(c, 0x114, v, -1.0f); }  // 0x4326f0
inline void set_axis(Car& c, float v) { detail::set_clamped(c, 0x118, v, -1.0f); }         // 0x432740
inline void set_zoom_in(Car& c, float v) { detail::set_clamped(c, 0x11c, v, 0.0f); }       // 0x4327c0
inline void set_zoom_out(Car& c, float v) { detail::set_clamped(c, 0x120, v, 0.0f); }      // 0x432810
inline void clear_controls(Car& c) {                                                        // 0x432790
    for (unsigned off = 0x104; off <= 0x118; off += 4) field<float>(c, off) = 0;
}
// 0x432860: the horn flag +0x15b (pressing it also plays the horn: a sound).
inline void set_horn(Car& c, bool on) { field<uint8_t>(c, 0x15b) = on; }

// DirectInput key codes the driving keys use.
enum Dik : int {
    DIK_A = 0x1e, DIK_Z = 0x2c, DIK_SPACE = 0x39, DIK_SUBTRACT = 0x4a, DIK_ADD = 0x4e,
    DIK_UP = 0xc8, DIK_LEFT = 0xcb, DIK_RIGHT = 0xcd, DIK_DOWN = 0xd0,
};

// 0x41efa0, the keys that drive the player's car (key events 1 = down, 2 = up):
// Up or A throttle, Down or Z brake, Left / Right steering, Space horn, keypad
// - / + camera zoom. True if the key is one of them. (Shift (mirror), C
// (camera mode) and P (pause) belong to the game, not the car.)
inline bool apply_key(Car& c, int dik, bool down) {
    const float v = down ? 1.0f : 0.0f;
    switch (dik) {
    case DIK_UP: case DIK_A: set_throttle(c, v); return true;
    case DIK_DOWN: case DIK_Z: set_brake(c, v); return true;
    case DIK_LEFT: set_left(c, v); return true;
    case DIK_RIGHT: set_right(c, v); return true;
    case DIK_SPACE: set_horn(c, down); return true;
    case DIK_SUBTRACT: set_zoom_in(c, v); return true;
    case DIK_ADD: set_zoom_out(c, v); return true;
    default: return false;
    }
}

}  // namespace pux::pue2::vehicle
