// Building a car (Pickup.exe, PT-BR): the vehicle record and its .vcfg, the
// car's construction and its spawn/teleport, ported from the assembly
// (analysis/pickup-exe/vehicle/asm/432660.raw, 432930.raw, 432cd0.raw,
// 432d10.raw, 4111c0.raw, 42cd90.raw, 432580.raw, 43b110.raw, 4343c0.raw)
// operation by operation; conventions in vehicle_impl.h. Ghidra's pseudocode
// of these is right in substance; the assembly was followed for the order of
// the x87 sums.
//
//   0x432660  vehicle record constructor (folder, stem): defaults
//   0x432930  its vftable slot 1, the loader: the .vcfg field by field, the
//             .avi check, the model .ccf (LoadScene flags 0x2000, blueprints
//             only) and its blueprint "root" (record +0x3c)     -> build.cpp
//   0x432cd0  the record's "create a car": loader, operator new(0x1250),
//             0x432d10(record, game, id, spawn)
//   0x432d10  the car's constructor, over the bases 0x432580 (game object),
//             0x42cd90 (task) and 0x4111c0 (physics body)       -> build_car
//   0x43b110  a wheel node's constructor (0x4c bytes)
//   0x4343c0  the car's vftable slot +0x14: spawn/teleport      -> car_spawn
//
// What is left out (visual, sound, or the game's lists), and who has to do it:
//   - the record's textures (+0x28..+0x38: picture, logo, folder picture,
//     General\Blink16, General\Shadow), its engine sound (+0x40 from game
//     +0x12f0 slot 0x24, +0x44 the .wav) and the GtTextureGroup search paths;
//   - in the car: the CcProjector shadow (+0x1104, only when the record has
//     the shadow texture +0x38), the skid-mark objects (each wheel's +0x48:
//     0x431ce0(level, 0.3f, 1.7e38f), 0x54 bytes: Wheel::skid stays nullptr),
//     the camera call (0x43a2b0(this, 1) when game +0x12e0 == this) and the
//     engine sound source (+0x1108 = 0x409320(rec+0x44, 1), then 0x409710 /
//     0x409ec0 / 0x409f20 / 0x409e50(0.3) / 0x409e80(50, 200) / 0x409d90(1));
//   - the lists the bases link the object into (native in the port, the
//     caller's): game objects (game +0x123c, links +0x04/+0x08), tasks (game
//     +0x122c, +0x14/+0x18), physics bodies (level +0x188, +0x58/+0x5c: the
//     collision walks it), vehicles (level +0x184, +0xe8/+0xec);
//   - in car_spawn, after the physics: the camera (player car) and the game
//     message 0x40f970(msg, id +0x0c, 0x12) / +0x0c = 0x60 / 0x40fcc0(msg,
//     this) / flag |= 1 / 0x40fa70(msg, game, 0).
// Pointer fields of the original's raw blocks stay 0 (the native members of
// Car / Wheel hold them), except +0x1240 / +0x1244 / +0x1248, which get the
// nodes' 32-bit words (pux::cc::ptr_bits; arena offsets on 64-bit) because
// the update tests +0x1248 != 0 for "the model exists".
#pragma once

#include <stdint.h>

#include "cc/ccmath_impl.h"
#include "cc/ccphys.h"
#include "cc/loaded.h"
#include "cc/srtnode.h"
#include "vehicle/vehicle.h"

class CcRoom;
class CcWorld;
class GtTextureGroup;

// A placement new of our own (the 32-bit build has no <new>).
namespace pux::pue2::vehicle {
struct Place {};
}  // namespace pux::pue2::vehicle
inline void* operator new(decltype(sizeof 0), void* p, pux::pue2::vehicle::Place) noexcept { return p; }

namespace pux::pue2::vehicle {

// ---- the vehicle record (0xe8 bytes) ---------------------------------------
//
// raw holds the original's layout (docs/formats/vcfg.md): +0x10 loaded,
// +0x11 flag (bus), +0x12 video exists, +0x48..+0x58 capacity and ratings,
// +0x5c mass, +0x60 gravity, +0x64 initial fuel (constructor only: 100),
// +0x68..+0xe4 the handling constants. The strings and Cc objects are native.
struct VehicleRecord {
    uint8_t raw[kRecordSize] = {};
    char folder[64] = {};  // +0x18 (_strdup of the constructor's folder)
    char stem[64] = {};    // +0x14 (_strdup of the file stem)
    char model[33] = {};   // +0x1c the stem, then the .vcfg's model name (32 bytes)
    CcWorld* world = nullptr;            // +0x20 the model's own world (CcWorld, 0x7c)
    GtTextureGroup* textures = nullptr;  // +0x24 (device: none natively)
    CcBlueprint* blueprint = nullptr;    // +0x3c the model's blueprint "root", or 0

    VehicleRecord() = default;
    VehicleRecord(const VehicleRecord&) = delete;
    VehicleRecord& operator=(const VehicleRecord&) = delete;
    ~VehicleRecord();  // 0x432870: the world and the texture group (build.cpp)

    template <class T>
    T get(unsigned off) const {
        T v;
        detail::copy(&v, raw + off, sizeof v);
        return v;
    }
    template <class T>
    void set(unsigned off, T v) {
        detail::copy(raw + off, &v, sizeof v);
    }
};

// 0x432660, the data part: names and defaults (no CcWorld, texture group or
// sound object; load_vehicle_model makes the first two).
void init_vehicle_record(VehicleRecord& r, const char* folder, const char* stem);

// 0x432660 + 0x432930: the defaults, then disc/Vehicles/<folder>/<stem>.vcfg
// field by field (magic PEV7), +0x12 = the .avi exists, and, with `model`,
// the .ccf (load_vehicle_model). False as the original: no file, bad magic,
// no scene or no blueprint "root". Names are matched case-insensitively on
// the disc (formats/files.h). Defined in build.cpp.
bool load_vehicle_record(const char* disc, const char* folder, const char* stem, VehicleRecord& out, bool model = true);

// 0x432c47..0x432cbf: a CcWorld (+0x20) and a GtTextureGroup(nullptr) (+0x24)
// if missing, CcRoom::LoadScene(disc/Vehicles/<folder>/<stem>.ccf, textures,
// 0x2000, nullptr) on the world, blueprint = GetBlueprintByName("root"), the
// CcLoadedScene deleted; +0x10 = 1 on success. Defined in build.cpp.
bool load_vehicle_model(const char* disc, VehicleRecord& r);

// ---- construction ----------------------------------------------------------

// The spawn transform the constructor (its 4th argument) and slot +0x14 take:
// 0x48 bytes in the original, a CcOrientation and a velocity.
struct SpawnPoint {
    CcCoord3d pos;            // +0x00 where the model's origin goes
    CcRoom* room = nullptr;   // +0x0c
    CcMatrixRot rot;          // +0x10 (11 dwords)
    CcCoord3d vel{0, 0, 0};   // +0x3c copied to the body base's +0xd4
};

struct CarBuildParams {
    int32_t id = 0;                  // +0x0c (0x432580: the original takes game +0x1268-- when 0; the caller's)
    int64_t now = 0;                 // game +0x10e0, game time in 10 us ticks
    float now_seconds = 0;           // game +0x10f0
    CcRoom* level_room = nullptr;    // level +0x15c: the room without a spawn point; the model is instanced in it
    const SpawnPoint* spawn = nullptr;  // or nullptr: position 0, level_room, identity
};

// A wheel's geometry from the model, for building without a model: relation =
// the node's translation relative to the model root (node +0x4c after
// GetNodeRelation(root)), rest = its local translation (node +0x94).
struct WheelGeometry {
    CcCoord3d relation{0, 0, 0};
    CcCoord3d rest{0, 0, 0};
    CcSrtNode* node = nullptr;
};

struct CarNodes {
    CcNamedSrtNode* root = nullptr;      // +0x1248 MakeInstance's result
    CcNamedSrtNode* frontcam = nullptr;  // +0x1240
    CcNamedSrtNode* backcam = nullptr;   // +0x1244
};

namespace build_detail {

inline int64_t align_ticks(int64_t t) { return t - t % 1000; }  // _allrem (signed), 1000 ticks

inline void mov32(void* dst, const void* src) {  // mov, not fld/fstp
    detail::copy(dst, src, 4);
}

// The spawn offset (record +0x9c, the centre of mass in the model) rotated by
// the spawn matrix, plus the spawn position: the two copies differ in the
// order of their sums. 0x432f4c (constructor) / 0x43441f (slot +0x14).
template <class X>
void place_body(Car& car, const SpawnPoint& sp, bool ctor_order) {
    using pux::cc::F;
    float* p = &field<float>(car, 0x1190);
    mov32(p + 0, record(car) + 0x9c);
    mov32(p + 1, record(car) + 0xa0);
    mov32(p + 2, record(car) + 0xa4);
    const float* M = sp.rot.m;
    const X ox = p[0], oy = p[1], oz = p[2];
    float x, y, z;
    if (ctor_order) {
        y = F((X(M[4]) * oy + X(M[7]) * oz) + X(M[1]) * ox);
        z = F((X(M[5]) * oy + X(M[8]) * oz) + X(M[2]) * ox);
        x = F((X(M[3]) * oy + X(M[6]) * oz) + ox * X(M[0]));
    } else {
        y = F((X(M[7]) * oz + X(M[1]) * ox) + X(M[4]) * oy);
        z = F((X(M[8]) * oz + X(M[2]) * ox) + X(M[5]) * oy);
        x = F((X(M[6]) * oz + X(M[3]) * oy) + X(M[0]) * ox);
    }
    p[0] = x, p[1] = y, p[2] = z;
    p[0] = F(X(p[0]) + sp.pos.x);
    p[1] = F(X(sp.pos.y) + p[1]);
    p[2] = F(X(sp.pos.z) + p[2]);
    room(car) = sp.room;  // +0x123c
    car.body.rot.FromMatrix(const_cast<CcMatrixRot&>(sp.rot));
}

// 0x43b110's fields (operator new(0x4c) + constructor; the list links +0x00
// / +0x04 / +0x08 are the caller's), called with the attach point (node
// +0x4c + (0, rec+0xcc, 0)), the suspension vector (0, rec+0xd0, 0), the
// radius rec+0xd4 and the type (wheel0/1: 0, wheel2/3: 1).
template <class X>
void init_wheel(Car& car, Wheel& w, const CcCoord3d& relation, CcSrtNode* node, int type) {
    using pux::cc::F;
    // the caller's locals: x, z moved; y = F(rel.y + rec+0xcc); (0, rec+0xd0, 0)
    float attach[3];
    mov32(attach + 0, &relation.x);
    attach[1] = F(X(relation.y) + rec<float>(car, 0xcc));
    mov32(attach + 2, &relation.z);
    // 0x43b110
    wheel_node(w) = node;  // +0x0c
    if (node) {
        node->SetAxisRotation();
        mov32(w.raw + 0x20, &node->pos.x);  // rest translation, read after SetAxisRotation
        mov32(w.raw + 0x24, &node->pos.y);
        mov32(w.raw + 0x28, &node->pos.z);
    }
    field<int32_t>(w, 0x10) = type;
    field<uint8_t>(w, 0x14) = 0;
    detail::copy(w.raw + 0x2c, attach, 12);
    field<uint32_t>(w, 0x1c) = 0;
    field<uint32_t>(w, 0x18) = 0;
    wheel_skid(w) = nullptr;  // +0x48 skid object (made by the caller)
    field<uint32_t>(w, 0x3c) = 0;
    mov32(w.raw + 0x40, record(car) + 0xd0);  // fld / fstp dword in the caller
    field<uint32_t>(w, 0x44) = 0;
    mov32(w.raw + 0x38, record(car) + 0xd4);
}

#ifndef PUX_SUBST
// The native harness's wheels: car.wheels[] in list order. The list is built
// at the head (+0x100), so car.wheels[] gets wheel3 first.
template <class X>
void make_wheel(Car& car, int index, const CcCoord3d& relation, CcSrtNode* node, int type) {
    Wheel& w = car.wheels[3 - index];
    w = Wheel{};
    init_wheel<X>(car, w, relation, node, type);
    field<uint32_t>(w, 0x48) = 0;  // the raw word (w.skid: not made here)
    if (car.nwheels < index + 1) car.nwheels = index + 1;
}
#endif

// 0x432d10 from its CcRigidBody's constructor to ResetForceAndTorque
// (0x432d38..0x43305f), but the vtable word, the town's vehicle list
// (+0xe8 / +0xec, town +0x184) and the pointer words the native Car keeps as
// members (+0xf4 driver, +0x100 wheels): the car's fields, the record, the
// body placed at the spawn (or at 0 in level_room) with its mass and inertia.
// The body is constructed by the caller (it is a member natively).
template <class X>
void car_fields(Car& car, const uint8_t* record_raw, const SpawnPoint* spawn, CcRoom* level_room) {
    auto u32 = [&car](unsigned off) -> uint32_t& { return field<uint32_t>(car, off); };
    auto u8 = [&car](unsigned off) -> uint8_t& { return field<uint8_t>(car, off); };
    auto set64 = [&car](unsigned off, int64_t v) { detail::copy(car.raw + off, &v, 8); };
    auto get64 = [&car](unsigned off) {
        int64_t v;
        detail::copy(&v, car.raw + off, 8);
        return v;
    };
    set_record(car, record_raw);  // +0xf0
    u32(0x1c) = 1;
    set64(0x28, 1000);
    set64(0x38, align_ticks(get64(0x38)));
    u32(0x1248) = 0, u32(0xfc) = 0, u32(0xf8) = 0, u32(0xec) = 0;
    for (unsigned o = 0x104; o <= 0x12c; o += 4) u32(o) = 0;  // controls, timers
    u8(0x130) = 0;
    field<int32_t>(car, 0x134) = 1;           // gear index
    field<float>(car, 0x138) = 1.0f;          // ratio = .data 0x443a24 (gear table[1], 1.0)
    field<float>(car, 0x13c) = 1.0f;          // previous ratio, same
    u32(0x140) = 0, u32(0x144) = 0, u32(0x148) = 0, u32(0x150) = 0, u32(0x154) = 0;
    u8(0x159) = 1;
    u8(0x15a) = 0, u8(0x15b) = 0, u8(0x15c) = 0, u8(0x15d) = 0, u8(0x15e) = 0, u8(0x15f) = 0;
    u8(0x160) = 1;
    for (unsigned o = 0x164; o < 0x1104; o += 4) u32(o) = 0;  // rep stosd, 1000 dwords
    u32(0x1104) = 0;                       // shadow projector
    mov32(car.raw + 0xe0, record_raw + 0x5c);   // mass (game's float)
    for (unsigned o = 0x1108; o <= 0x1118; o += 4) u32(o) = 0;  // +0x1108 engine sound
    u32(0x1120) = 0, u32(0x1124) = 0;
    u32(0x112c) = 0;
    mov32(car.raw + 0x1128, record_raw + 0x64);  // fuel = record +0x64 (100)
    for (unsigned o = 0x1130; o <= 0x1148; o += 4) u32(o) = 0;
    car.body.mass = field<float>(car, 0xe0);  // +0x1160 fld dword / fstp qword (exact)

    if (spawn) {
        place_body<X>(car, *spawn, true);
    } else {
        car.body.pos.x = 0, car.body.pos.y = 0, car.body.pos.z = 0;
        room(car) = level_room;
        car.body.rot.Reset();
    }
    car.body.angular_damping = 5.0f;  // +0x118c
    CcCoord3d box;
    detail::copy(&box, record_raw + 0x90, 12);
    car.body.AddMassiveBlock(box, field<float>(car, 0xe0));  // body mass: += mass (twice the record's)
    car.body.inertia.Invert();                               // +0x1168: now the inverse
    car.body.ang_momentum.x = 0, car.body.ang_momentum.y = 0, car.body.ang_momentum.z = 0;
    car.body.momentum.x = 0, car.body.momentum.y = 0, car.body.momentum.z = 0;
    car.body.vel.x = 0, car.body.vel.y = 0, car.body.vel.z = 0;
    car.body.ResetForceAndTorque();
}

#ifndef PUX_SUBST
// Everything of 0x432d10 up to the model (0x432d10..0x43305f), with the bases
// (the harness's own: no game lists).
template <class X>
void build_body(Car& car, const VehicleRecord& r, const CarBuildParams& p) {
    auto u32 = [&car](unsigned off) -> uint32_t& { return field<uint32_t>(car, off); };
    auto u8 = [&car](unsigned off) -> uint8_t& { return field<uint8_t>(car, off); };
    auto set64 = [&car](unsigned off, int64_t v) { detail::copy(car.raw + off, &v, 8); };
    auto get64 = [&car](unsigned off) {
        int64_t v;
        detail::copy(&v, car.raw + off, 8);
        return v;
    };

    // A fresh object: the original's heap block is not cleared (fields it never
    // writes, e.g. +0x14c, +0x158, +0x111c, +0x114c, hold whatever was there);
    // here they are 0.
    detail::fill0(car.raw, sizeof car.raw);
    for (Wheel& w : car.wheels) w = Wheel{};
    car.nwheels = 0;
    car.driver = nullptr;  // +0xf4
    car.record = r.raw;    // +0xf0
    // CcRigidBody's constructor (0x100253f0) on cleared storage (it leaves the
    // quaternion, R*I*R^T, v, w and +0xec unset).
    detail::fill0(static_cast<void*>(&car.body), sizeof car.body);
    ::new (static_cast<void*>(&car.body), Place{}) CcRigidBody;

    // 0x432580 game object: +0x0c id, +0x10 game (native: the env's)
    field<int32_t>(car, 0x0c) = p.id;
    // 0x42cd90 task
    u32(0x1c) = 0;
    u8(0x20) = 0;
    set64(0x28, 100000);
    set64(0x30, p.now);
    set64(0x38, p.now);
    set64(0x40, 0);
    u32(0x48) = 0;
    field<float>(car, 0x4c) = p.now_seconds;
    u32(0x50) = 0;
    // 0x4111c0 physics body: fixed step, 1000 ticks, aligned last-run time
    u32(0x5c) = 0;
    u32(0x1c) = 1;
    set64(0x28, 1000);
    set64(0x38, align_ticks(get64(0x38)));
    u8(0x64) = 1;  // collidable
    // +0x68 PhOBB (Cc.dll's constructor: polys, rooms, room 0, follow, dynamic 1);
    // the base then writes the box's rows (+0x88, CcMatrixRot::Reset), extents
    // (+0xb4) and centre + room (+0xc0, +0xcc). Not read by the vehicle code
    // (slot +0x24 builds its own box); kept as data, room words 0.
    u32(0x6c) = 0, u32(0x70) = 0, u8(0xd0) = 1, u8(0xd1) = 1;
    CcMatrixRot ident;
    ident.Reset();
    detail::copy(car.raw + 0x88, &ident, 44);
    field<float>(car, 0xb4) = 1.0f, field<float>(car, 0xb8) = 1.0f, field<float>(car, 0xbc) = 1.0f;
    u32(0xd4) = 0, u32(0xd8) = 0, u32(0xdc) = 0, u32(0xe0) = 0;
    if (p.spawn) {
        detail::copy(car.raw + 0xc0, &p.spawn->pos, 12);
        detail::copy(car.raw + 0x88, &p.spawn->rot, 44);  // rep movsd, 11 dwords
        detail::copy(car.raw + 0xd4, &p.spawn->vel, 12);  // the spawn's velocity (car_spawn's impulse)
    }

    // 0x432d10
    u32(0x100) = 0;
    car_fields<X>(car, r.raw, p.spawn, p.level_room);
}
#endif

}  // namespace build_detail

#ifndef PUX_SUBST
// 0x432d10, the model path, as the original: the record's blueprint instanced
// in p.level_room (MakeInstance(room, true)), frontcam / backcam, then
// wheel0..wheel3 found by name, GetNodeRelation(root), a wheel node each.
// Without a blueprint the car has no model (+0x1248 = 0) and no wheels; a
// missing wheel node (the original crashes there) ends the wheels, nwheels
// counting the ones made.
// The returned nodes are the visual side's.
template <class X>
CarNodes build_car(Car& car, const VehicleRecord& r, const CarBuildParams& p) {
    build_detail::build_body<X>(car, r, p);
    CarNodes n;
    if (r.blueprint) n.root = r.blueprint->MakeInstance(p.level_room, true);
    if (!n.root) return n;
    field<uint32_t>(car, 0x1248) = pux::cc::ptr_bits(n.root);
    char frontcam[] = "frontcam", backcam[] = "backcam";
    n.frontcam = n.root->GetByName(frontcam);
    field<uint32_t>(car, 0x1240) = pux::cc::ptr_bits(n.frontcam);
    n.backcam = n.root->GetByName(backcam);
    field<uint32_t>(car, 0x1244) = pux::cc::ptr_bits(n.backcam);
    for (int i = 0; i < 4; ++i) {
        char name[] = "wheel0";
        name[5] = char('0' + i);
        CcNamedSrtNode* w = n.root->GetByName(name);
        if (!w) break;
        w->GetNodeRelation(n.root);
        const CcCoord3d rel = w->relative.t;  // node +0x4c
        build_detail::make_wheel<X>(car, i, rel, w, i < 2 ? 0 : 1);
    }
    if (car.nwheels < 4)  // list order of the wheels made: the last one first
        for (int j = 0; j < 4; ++j) car.wheels[j] = j < car.nwheels ? car.wheels[4 - car.nwheels + j] : Wheel{};
    return n;
}

// 0x432d10 without a model (e.g. the snapshot harness): the four wheels'
// geometry given (index = wheel0..wheel3); +0x1248 stays 0, so the update
// skips the wheel visuals. A WheelGeometry with a node gets SetAxisRotation
// and its rest translation from the node, as in the model path.
template <class X>
void build_car(Car& car, const VehicleRecord& r, const CarBuildParams& p, const WheelGeometry (&wheels)[4]) {
    build_detail::build_body<X>(car, r, p);
    for (int i = 0; i < 4; ++i) {
        build_detail::make_wheel<X>(car, i, wheels[i].relation, wheels[i].node, i < 2 ? 0 : 1);
        if (!wheels[i].node) detail::copy(car.wheels[3 - i].raw + 0x20, &wheels[i].rest, 12);
    }
}
#endif

// 0x4343c0, the car's slot +0x14: spawn / teleport (restart, race start). With
// a spawn point: L and P zeroed, the body at the rotated centre-of-mass offset
// + the point (place_body, the slot's order of sums), the room, the quaternion
// FromMatrix, ResetForceAndTorque, then ApplyImpulse(+0xd4.., (0, 0, 0), local
// = 1) (with `local`, Cc.dll replaces j by R * force, just zeroed: no effect,
// kept as the original), timers +0x124 / +0x128 = 0, every wheel's contact
// +0x14 = 0. Always: driver +0x2d = 0. v, w and R are not touched (the next
// update's EulerODE / CalcAuxiliary recompute them). The camera and the game
// message after it are the caller's (see the top of this file).
template <class X>
void car_spawn(Car& car, const SpawnPoint* sp) {
    if (sp) {
        car.body.ang_momentum.x = 0, car.body.ang_momentum.y = 0, car.body.ang_momentum.z = 0;
        car.body.momentum.x = 0, car.body.momentum.y = 0, car.body.momentum.z = 0;
        build_detail::place_body<X>(car, *sp, false);
        car.body.ResetForceAndTorque();
        CcCoord3d j, at = {0, 0, 0};
        detail::copy(&j, car.raw + 0xd4, 12);
        car.body.ApplyImpulse(j, at, 1);
        field<uint32_t>(car, 0x124) = 0;
        field<uint32_t>(car, 0x128) = 0;
        for (Wheel* w = first_wheel(car); w; w = next_wheel(car, *w)) field<uint8_t>(*w, 0x14) = 0;
    }
#ifdef PUX_SUBST
    field<uint8_t>(*driver(car), 0x2d) = 0;  // no null check, as the original
#else
    if (driver(car)) field<uint8_t>(*driver(car), 0x2d) = 0;  // the original has no null check
#endif
}

template <class X>
void car_spawn(Car& car, const CcCoord3d& pos, const CcMatrixRot& rot, CcRoom* room) {
    SpawnPoint sp;
    sp.pos = pos;
    sp.room = room;
    sp.rot = rot;
    car_spawn<X>(car, &sp);
}

}  // namespace pux::pue2::vehicle
