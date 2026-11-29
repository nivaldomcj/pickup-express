// The car of Pickup.exe (docs/vehicle.md): its state, as the port of the
// vehicle code (vehicle_impl.h) sees it.
//
// The game's own fields keep the original's 32-bit layout in byte blocks
// (the car's 0x1250 bytes, a wheel's 0x4c, the vehicle record's 0xe8, the
// driver's 0x50), so the offsets in the original's assembly carry over as
// they are, and a snapshot of the original (pxrec PXSNAP) loads by copying.
// What is not plain data lives beside them: the embedded CcRigidBody (+0x1150)
// is a real src/cc object (its layout differs on 64-bit), and pointers are
// native members. field<T>(car, off) maps an original offset onto either.
#pragma once

#include <cstdint>
#include <cstring>

#include "cc/ccphys.h"

class CcRoom;

namespace pux::vehicle {

constexpr unsigned kCarSize = 0x1250, kWheelSize = 0x4c, kRecordSize = 0xe8, kDriverSize = 0x90;
constexpr unsigned kBody = 0x1150, kBodyEnd = 0x1240;  // the CcRigidBody's range in the original

struct Wheel {
    uint8_t raw[kWheelSize] = {};  // the original's node (docs/vehicle.md, "Wheel node")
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
    std::memcpy(&v, c.record + off, sizeof v);
    return v;
}

}  // namespace pux::vehicle
