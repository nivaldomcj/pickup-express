// The car of Pickup.exe (docs/game/vehicle.md): its state, as the port of the
// vehicle code (vehicle_impl.h) sees it.
//
// The game's own fields keep the original's 32-bit layout in byte blocks
// (the car's 0x1250 bytes, a wheel's 0x4c, the vehicle record's 0xe8, the
// driver's 0x50), so the offsets in the original's assembly carry over as
// they are, and a snapshot of the original (pxrec PXSNAP) loads by copying.
//
// Two representations of the same object, one API:
//
// - Native (64-bit, the checks and the native game): the raw block comes
//   first, so a Car* is also the game's raw object (src/game reaches it by
//   offset and through the vtable word at +0). What is not plain data lives
//   beside it: the embedded CcRigidBody (+0x1150) is a real src/cc object (its
//   layout differs on 64-bit: an 8-byte vtable pointer), and the pointers
//   (+0xf0 record, +0xf4 driver, the wheel list +0x100, the wheels' nodes,
//   the room +0x123c) are native members. field<T>(car, off) maps an original
//   offset onto either. The game's raw words for those (and the body's range
//   of the raw block, which game code reads by offset) are kept in step by
//   src/game/vehicle.h (car_sync_from_raw / car_sync_to_raw).
// - Substitution (PUX_SUBST, 32-bit, inside the original Pickup.exe): a Car
//   is the original's object at its own address: the body is Cc.dll's
//   CcRigidBody at +0x1150 (the same 32-bit layout), the pointers are the
//   raw words, the wheels the original's list nodes.
//
// The vehicle code uses the accessors below (room, record, driver,
// first_wheel / next_wheel, wheel_node, wheel_skid, is_player, user) for
// what the two representations keep differently.
#pragma once

#include <stdint.h>  // C headers only: the substitution build is freestanding

#include "cc/ccphys.h"

class CcRoom;

namespace pux::pue2::vehicle {

constexpr unsigned kCarSize = 0x1250, kWheelSize = 0x4c, kRecordSize = 0xe8, kDriverSize = 0x90;
constexpr unsigned kBody = 0x1150, kBodyEnd = 0x1240;  // the CcRigidBody's range in the original

namespace detail {
inline void copy(void* d, const void* s, unsigned n) { __builtin_memcpy(d, s, n); }
inline void fill0(void* d, unsigned n) { __builtin_memset(d, 0, n); }
}  // namespace detail

#ifdef PUX_SUBST

struct Wheel {
    uint8_t raw[kWheelSize];  // the original's node: +0x00 next, +0x0c CcSrtNode, +0x48 skid mark
};
struct Driver {
    uint8_t raw[kDriverSize];
};
// The original's object, used in place (never constructed here).
struct Car {
    uint8_t raw[kBody];
    CcRigidBody body;                     // +0x1150 (Cc.dll's; its +0xec is the room +0x123c)
    uint8_t tail[kCarSize - kBodyEnd];    // +0x1240 front camera, +0x1244 back camera, +0x1248 model root
};
static_assert(sizeof(CcRigidBody) == kBodyEnd - kBody);
static_assert(__builtin_offsetof(Car, body) == kBody && sizeof(Car) == kCarSize);

template <class T>
inline T& field(Car& c, unsigned off) {
    return *reinterpret_cast<T*>(reinterpret_cast<uint8_t*>(&c) + off);
}
template <class T>
inline T* word_ptr(const void* o, unsigned off) {  // a 32-bit pointer field
    return *reinterpret_cast<T* const*>(static_cast<const uint8_t*>(o) + off);
}

inline CcRoom*& room(Car& c) { return field<CcRoom*>(c, 0x123c); }
inline const uint8_t* record(const Car& c) { return word_ptr<const uint8_t>(&c, 0xf0); }
inline void set_record(Car& c, const uint8_t* r) { field<const uint8_t*>(c, 0xf0) = r; }
inline Driver* driver(Car& c) { return word_ptr<Driver>(&c, 0xf4); }
inline Wheel* first_wheel(Car& c) { return word_ptr<Wheel>(&c, 0x100); }
inline Wheel* next_wheel(Car&, Wheel& w) { return word_ptr<Wheel>(&w, 0x00); }
inline void*& wheel_node(Wheel& w) { return *reinterpret_cast<void**>(w.raw + 0x0c); }
inline void*& wheel_skid(Wheel& w) { return *reinterpret_cast<void**>(w.raw + 0x48); }
// 0x4328d0: game (+0x10) +0x12e0 == this.
inline bool is_player(Car& c) { return word_ptr<uint8_t>(word_ptr<uint8_t>(&c, 0x10), 0x12e0) == reinterpret_cast<uint8_t*>(&c); }
inline void* user(Car& c) { return &c; }

#else

struct Wheel {
    uint8_t raw[kWheelSize] = {};  // the original's node (docs/game/vehicle.md, "Wheel node")
    void* node = nullptr;          // +0x0c the wheel's CcSrtNode (visual), or 0
    void* skid = nullptr;          // +0x48 skid-mark object (visual), or 0
};

struct Driver {
    uint8_t raw[kDriverSize] = {};  // +0x2c restart pending, +0x30 restart countdown, +0x4c money, ...
};

struct Car {
    uint8_t raw[kCarSize] = {};  // the original's object; the body's range is unused
    CcRigidBody body;            // +0x1150
    CcRoom* room = nullptr;      // +0x123c
    const uint8_t* record = nullptr;  // +0xf0 the vehicle record (kRecordSize bytes, constant)
    Driver* driver = nullptr;    // +0xf4
    Wheel wheels[4];             // +0x100, in list order
    int nwheels = 0;
    bool player = false;         // game +0x12e0 == this (the camera follows it)
    void* user = nullptr;        // the environment's
};

// A field at one of the original's offsets in the car: the raw block, or the
// rigid body's field at that offset (past its vtable pointer: kVptrExtra
// later on 64-bit).
template <class T>
inline T& field(Car& c, unsigned off) {
    if (off >= kBody && off < kBodyEnd) {
        const unsigned b = off - kBody;
        return *reinterpret_cast<T*>(reinterpret_cast<char*>(&c.body) + b + (b >= 4 ? pux::cc::kVptrExtra : 0));
    }
    return *reinterpret_cast<T*>(c.raw + off);
}

inline CcRoom*& room(Car& c) { return c.room; }
inline const uint8_t* record(const Car& c) { return c.record; }
inline void set_record(Car& c, const uint8_t* r) { c.record = r; }
inline Driver* driver(Car& c) { return c.driver; }
inline Wheel* first_wheel(Car& c) { return c.nwheels > 0 ? &c.wheels[0] : nullptr; }
inline Wheel* next_wheel(Car& c, Wheel& w) {
    const long i = &w - c.wheels + 1;
    return i < c.nwheels ? &c.wheels[i] : nullptr;
}
inline void*& wheel_node(Wheel& w) { return w.node; }
inline void*& wheel_skid(Wheel& w) { return w.skid; }
inline bool is_player(Car& c) { return c.player; }
inline void* user(Car& c) { return c.user; }

#endif

template <class T>
inline T& field(Wheel& w, unsigned off) {
    return *reinterpret_cast<T*>(w.raw + off);
}
template <class T>
inline T& field(Driver& d, unsigned off) {
    return *reinterpret_cast<T*>(d.raw + off);
}
template <class T>
inline T rec(const Car& c, unsigned off) {  // the vehicle record: constants
    T v;
    detail::copy(&v, record(c) + off, sizeof v);
    return v;
}

}  // namespace pux::pue2::vehicle
