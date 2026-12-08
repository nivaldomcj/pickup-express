// The vehicle as a game object (Vehicle, 0x1250 bytes, vtable 0x43cb84, a
// PhysicsBody): its constructor, destructor, vtable slots and helpers, over
// the vehicle port of src/vehicle (docs/game/vehicle.md), which the slots call
// with an Env made of the ported game code (GameEnv below).
//
// The car is reached by the rest of the game as a raw object, as every game
// object (docs/port/game-port.md, "Object model"):
//
// - Substitution build: a pux::pue1::vehicle::Car *is* the original object, used
//   in place (src/vehicle/vehicle.h): Cc.dll's CcRigidBody at +0x1150, the
//   pointers as 32-bit words, the wheels the original's list nodes.
// - Native build: pux::pue1::vehicle::Car keeps the layout the verified port uses
//   (the raw 0x1250 bytes first, then the native CcRigidBody, room, record,
//   driver and wheels as members), so a Car* is also the raw object: its
//   vtable word at +0 points to kVehicle (vehicle.cpp, the original's slot
//   order) and the Entity / Task / PhysicsBody fields are at their offsets
//   in the raw block. The members are kept in step with the raw words the
//   game reads and writes (CarScope): on entry the record (+0xf0) and the
//   driver (+0xf4, which the game sets after creating the car) are read from
//   the raw words; on exit the rigid body's fields are copied into the raw
//   block's body range in their 32-bit layout (+0x1154..+0x123b: the game
//   reads +0x1190 position, +0x119c quaternion, +0x11ac momentum... by
//   offset), and the room (+0x123c), record, driver and wheel list words
//   (+0x100; each wheel's +0x00 next, +0x04 prev, +0x08 car, +0x0c node,
//   +0x48 skid mark) are written as arena words. A native Car is larger than
//   0x1250 bytes: it is allocated with kVehicleAlloc bytes.
//
// Slots (vtable 0x43cb84, 21 slots):
//    0 0x432300 vehicle_vdelete      11 0x4322d0 vehicle_velocity
//    1 0x436ff0 vehicle_message      12 0x4116a0 body_mass (entity.h)
//    2 0x433f20 vehicle_update       13 0x42acf0 ret_this (a car)
//    3 0x4331d0 vehicle_visual       14 0x4116b0 ret0 (a package)
//    4 0x434b40 vehicle_frame        15 0x4116b0 ret0 (a boost)
//    5 0x433020 vehicle_spawn        16 0x437670 vehicle_contact
//    6 0x432a50 vehicle_position     17 0x437b40 vehicle_on_collide
//    7 0x4115a0 body_position_ref    18 0x4370b0 vehicle_move
//    8 0x4322a0 vehicle_rotation     19 0x437150 vehicle_impulse
//    9 0x432b60 vehicle_obb          20 0x432d70 vehicle_mass_obb
//   10 0x432e90 vehicle_sphere
//
// Sound: the calls into the game's sound layer (0x4093e0, 0x4097d0,
// 0x409e40..0x409fd0, 0x409410, 0x409500) are pending (milestone 4 is
// silent: natively they become stubs with the sound layer).
#pragma once

#include "cc/camera.h"
#include "cc/ccmath_impl.h"
#include "cc/gtdevice.h"
#include "cc/gttexture.h"
#include "cc/light.h"
#include "cc/loaded.h"
#include "cc/mesh.h"
#include "cc/objpoly.h"
#include "cc/object.h"
#include "cc/polypaint.h"
#include "cc/ph.h"
#include "cc/room.h"
#include "cc/srtnode.h"
#include "game/camera.h"
#include "game/content.h"
#include "game/entity.h"
#include "game/exe.h"
#include "game/fpu.h"
#include "game/leaf.h"
#include "game/messages.h"
#include "game/modes.h"
#include "game/pending.h"
#include "game/player.h"
#include "game/skid.h"
#include "game/town.h"
#include "vehicle/build.h"
#include "vehicle/controls.h"
#include "vehicle/env_base.h"
#include "vehicle/vehicle_impl.h"

namespace pux::pue1::game {

// Defined by other areas (src/game/game.h includes them all):
void package_collect_0x42ab00(void* self, void* car);  // package.h
void prop_take_0x42af80(void* self);                   // package.h
inline void deliveryai_retarget_0x40cac0(void* d);     // ai.h

namespace pv = pux::pue1::vehicle;

namespace vehicle {
constexpr unsigned kSize = 0x1250, kWheelSize = 0x4c, kSkidSize = 0x54;
constexpr unsigned kRecord = 0xf0, kDriver = 0xf4, kCarried = 0xf8, kPackages = 0xfc, kWheels = 0x100, kLevelNext = 0xe8,
                   kLevelPrev = 0xec, kShadow = 0x1104, kEngineSound = 0x1108, kRoom = 0x123c, kFrontCam = 0x1240,
                   kBackCam = 0x1244, kModel = 0x1248;
constexpr unsigned kTownVehicles = 0x184, kTownWorld = 0x15c;  // town fields
constexpr unsigned kGamePlayerCar = 0x12d4, kGameLocal = 0x12d0;  // PUE1 (PT-BR 0x12e0, 0x12dc)
}  // namespace vehicle

// A field of a const object (at<> takes non-const ones).
template <class T>
inline T rd(const void* o, unsigned off) {
    return *reinterpret_cast<const T*>(static_cast<const u8*>(o) + off);
}

// The bytes to allocate for a Vehicle (VehicleType slot 2, 0x4318c0: operator
// new(0x1250)): natively the Car with its native members.
#ifdef PUX_SUBST
constexpr unsigned kVehicleAlloc = vehicle::kSize;
#else
constexpr unsigned kVehicleAlloc = sizeof(pux::pue1::vehicle::Car);
#endif

namespace vt {
#ifdef PUX_SUBST
inline void* const* vehicle() { return at_addr(0x43cb84); }
#else
extern void* const kVehicle[21];
inline void* const* vehicle() { return kVehicle; }
#endif
}  // namespace vt

// ---- the raw object and the native Car -----------------------------------------

#ifndef PUX_SUBST
// The members of the native Car from the raw words the game sets.
inline void car_sync_from_raw(pv::Car& c) {
    c.record = ptr<const u8>(&c, vehicle::kRecord);
    c.driver = ptr<pv::Driver>(&c, vehicle::kDriver);
    c.player = ptr<u8>(ptr<u8>(&c, entity::kGame), vehicle::kGamePlayerCar) == c.raw;
    c.user = &c;
}
// The raw words the game reads, from the native Car: the body's fields in
// their 32-bit layout, the room, record, driver and wheel list.
inline void car_sync_to_raw(pv::Car& c) {
    const u8* b = reinterpret_cast<const u8*>(&c.body) + pux::cc::kVptrExtra;
    for (unsigned off = 4; off < pux::pue1::vehicle::kBodyEnd - pux::pue1::vehicle::kBody; ++off) c.raw[pux::pue1::vehicle::kBody + off] = b[off];
    set_ptr(&c, vehicle::kRoom, c.room);
    set_ptr(&c, vehicle::kRecord, c.record);
    set_ptr(&c, vehicle::kDriver, c.driver);
    set_ptr(&c, vehicle::kWheels, c.nwheels > 0 ? &c.wheels[0] : nullptr);
    for (int i = 0; i < c.nwheels; ++i) {
        pv::Wheel& w = c.wheels[i];
        set_ptr(&w, 0x00, i + 1 < c.nwheels ? &c.wheels[i + 1] : nullptr);
        set_ptr(&w, 0x04, i > 0 ? &c.wheels[i - 1] : nullptr);
        set_ptr(&w, 0x08, &c);
        set_ptr(&w, 0x0c, w.node);
        set_ptr(&w, 0x48, w.skid);
    }
}
#endif

// A car reached from game code (a slot, a helper): natively its members are
// read from the raw words on entry and written back on exit.
struct CarScope {
    pv::Car& car;
#ifdef PUX_SUBST
    explicit CarScope(void* o) : car(*static_cast<pv::Car*>(o)) {}
#else
    explicit CarScope(void* o) : car(*static_cast<pv::Car*>(o)) { car_sync_from_raw(car); }
    ~CarScope() { car_sync_to_raw(car); }
#endif
    CarScope(const CarScope&) = delete;
    CarScope& operator=(const CarScope&) = delete;
};

// ---- the Env of the vehicle port, on the ported game ---------------------------

// src/vehicle's Env contract (update.h, collide.h, wheels.h) with the game's
// functions. The game is the car's +0x10, the town its +0x60.
template <class X>
struct GameEnv : pux::pue1::vehicle::EnvBase {
    using Body = pux::pue1::vehicle::Body;
    Game* g;
    explicit GameEnv(pv::Car& car) : g(ptr<Game>(&car, entity::kGame)) {}
    static u8* town(pv::Car& car) { return ptr<u8>(&car, body::kTown); }
    static u8* drv(pv::Car& car) { return reinterpret_cast<u8*>(pux::pue1::vehicle::driver(car)); }
    // the driver's AI (its slot 1: itself for a computer driver, else 0)
    static void* ai(pv::Car& car) { return vcall<void*>(drv(car), 1); }

    void restart(pv::Car& car, float mode) { driver_restart<X>(drv(car), mode); }

    int update_game_mode() { return at<int32_t>(g, 0x2a0); }
    float& update_camera_zoom() { return at<float>(g, 0x12a0); }
    int update_gear_count() { return exe::ref<int32_t>(0x442568); }
    float update_gear_ratio(int i) { return exe::ref<float>(0x442560 + 4u * u32(i)); }
    // 0x435cdf..0x435d5a: the wheel's node, spin angle and steering.
    template <class Y>
    void update_wheel_node(pv::Car&, pv::Wheel& w, Y spin_step, bool steered, float steer) {
        CcSrtNode* n = static_cast<CcSrtNode*>(pux::pue1::vehicle::wheel_node(w));
        float& spin = pux::cc::field<float>(n, 0xd0);
        spin = F(X(spin) - X(spin_step));
        if (steered) pux::cc::field<float>(n, 0xd4) = steer;
        n->NotifyChange();
    }
    void* update_next_pump(pv::Car& car, void* pump) { return town_next_fuel_0x42d1e0(town(car), pump); }
    bool update_pump_position(void* pump, CcPosition& out) {
        alignas(4) u8 place[sizeof(Spawn)];  // 0x430140 fills 0x48 bytes
        if (!marker_place_0x430140(pump, place)) return false;
        for (unsigned i = 0; i < 0x10; i += 4) at<u32>(&out, i) = at<u32>(place, i);
        return true;
    }
    float update_fuel_price(pv::Car& car) { return at<float>(town(car), 0x140); }
    void update_money_message(pv::Car& car) { player_money_message(drv(car)); }
    void update_camera(pv::Car& car) { car_camera_0x4390a0<X>(&car, false); }

    // The town's bodies (+0x188, next +0x58), each through its own slots 13,
    // 14, 15 (a car, a package, a boost). A car handed out is a Car, its
    // members in step with its raw words while the collision code uses it.
    template <class Fn>
    void collide_bodies(pv::Car& car, Fn fn) {
        for (u8* o = town_next_body_0x42d120(town(car), nullptr); o; o = town_next_body_0x42d120(town(car), o)) {
            Body b;
            b.car = static_cast<pv::Car*>(vcall<void*>(o, 13));
            b.package = vcall<void*>(o, 14);
            b.boost = vcall<void*>(o, 15);
            b.object = o;
            b.collidable = at<u8>(o, body::kCollide) != 0;
            if (b.car && b.car != &car) {
                CarScope other(b.car);
                fn(static_cast<const Body&>(b));
            } else {
                fn(static_cast<const Body&>(b));
            }
        }
    }
    void collide_body_sphere(const Body& b, PhSphere& out) { vcall<PhSphere*>(b.object, 10, &out); }
    void collide_body_on_collide(const Body& b, pv::Car& by) { vcall<void>(b.object, 17, static_cast<void*>(&by)); }
    void collide_ai_hit_car(pv::Car& car, pv::Car& other) {
        if (void* x = ai(car)) vcall<void>(x, 6, static_cast<void*>(&other));
    }
    void collide_ai_hit_wall(pv::Car& car, PhCollidedPoly* poly) {
        if (void* x = ai(car)) vcall<void>(x, 5, static_cast<void*>(poly));
    }
    bool collide_can_collect(pv::Car& car) { return player_is_here_0x42b450(drv(car)); }
    bool collide_package_special(void* pkg) { return at<u8>(ptr<u8>(pkg, 0x114), 0x11) != 0; }
    void collide_ai_replan(pv::Car& car) {
        if (ai(car)) deliveryai_retarget_0x40cac0(drv(car));
    }
    void collide_collect_package(void* pkg, pv::Car& car) { package_collect_0x42ab00(pkg, &car); }
    bool collide_is_local_player(pv::Car& car) { return player_is_local_0x42b430(drv(car)); }
    void collide_sound(pv::Car&, const CcPosition* at_pos) {
        if (!at_pos)
            fn_0x409410(ptr<void>(g, 0x1658), 0, 0);
        else
            fn_0x409500(ptr<void>(g, 0x1658), const_cast<CcPosition*>(at_pos), 0);
    }
    // message 0x15 for the item (its id +0x0c), with the car's id: broadcast,
    // then to the host
    void collide_pickup_messages(pv::Car& car, void* item) {
        u8 msg[0x18];
        msg_init(msg, at<u32>(item, entity::kId), 0x15);
        at<u32>(msg, 0x0c) = 0x18;
        at<u32>(msg, 0x10) = at<u32>(&car, entity::kId);
        msg_broadcast_0x40fc90(msg, g, 1);
        msg_send_host_0x40fdd0(msg, g, 1);
    }
    void collide_ai_replan_all(pv::Car&) {
        for (u8* d = game_next_driver_0x41c160(g, nullptr); d; d = game_next_driver_0x41c160(g, d))
            if (vcall<void*>(d, 1)) deliveryai_retarget_0x40cac0(d);
    }
    bool collide_boost_available(void* boost) { return at<u8>(boost, 0xf4) != 0; }
    void collide_take_boost(void* boost) { prop_take_0x42af80(boost); }
    // 0x439029..0x4390de: Thunder Race's bomb passes to the car hit.
    void collide_bump(pv::Car& car, const Body& other) {
        const u32 mode = at<u32>(g, 0x2a4);
        if (mode == 2 && !at<u8>(g, 0x10ac)) return;  // a network client (the original's `cmp ecx, ecx; je`)
        u8* d = drv(car);
        if (at<int32_t>(d, 0x48) <= 0) return;
        if (at<int32_t>(d, 0x58) <= 500000) return;
        pv::Car* oc = static_cast<pv::Car*>(vcall<void*>(other.object, 13));
        if (!oc) return;
        u8* od = ptr<u8>(oc, vehicle::kDriver);
        at<u32>(od, 0x58) = 0;
        at<u32>(od, 0x48) = at<u32>(d, 0x48);
        at<u32>(drv(car), 0x48) = 0;
        u8 msg[0x18];
        msg_init(msg, 0, 0x1d);
        at<u32>(msg, 0x0c) = 0x18;
        at<u32>(msg, 0x10) = at<u32>(oc, entity::kId);
        at<u32>(msg, 0x14) = at<u32>(od, 0x48);
        msg_broadcast_0x40fc90(msg, g, 1);
        if (!at<u32>(ptr<u8>(g, vehicle::kGameLocal), 0x44)) game_follow_car_0x423e40<X>(g, oc);
    }

    void wheels_suspension(pv::Car&, pv::Wheel& w, float y) {
        CcSrtNode* n = static_cast<CcSrtNode*>(pux::pue1::vehicle::wheel_node(w));
        pux::cc::field<float>(n, 0x98) = y;
        n->NotifyChange();
    }
    // 0x43a140..0x43a185 / 0x43a1bf..0x43a211: a skid-mark point under the wheel.
    void wheels_skid(pv::Car& car, pv::Wheel& w, float intensity) {
        CcPosition p;
        vcall<CcPosition*>(&car, 6, &p);
        CcSrtNode* n = static_cast<CcSrtNode*>(pux::pue1::vehicle::wheel_node(w));
        n->GetWorldRelation();
        p.SetPosAndTracePortals(pux::cc::field<CcCoord3d>(n, 0x84), 0.0f);
        if (void* s = pux::pue1::vehicle::wheel_skid(w)) skid_paint_0x4309c0<X>(s, &p, intensity);
    }
    void wheels_skid_end(pv::Car&, pv::Wheel& w) { skid_end_0x430eb0<X>(pux::pue1::vehicle::wheel_skid(w)); }
};

// ---- small helpers ----------------------------------------------------------------

// 0x432a30: the car the camera follows (game +0x12e0 == this).
inline bool vehicle_is_player_0x432a30(void* car) {
    return ptr<u8>(ptr<u8>(car, entity::kGame), vehicle::kGamePlayerCar) == static_cast<u8*>(car);
}
// 0x437070: the packages on the car's list (+0xfc, next at the package's +0xf0).
inline int32_t vehicle_package_count_0x437070(void* car) {
    int32_t n = 0;
    for (u8* p = ptr<u8>(car, vehicle::kPackages); p; p = ptr<u8>(p, 0xf0)) ++n;
    return n;
}
// 0x437090 (prev): the car's next package after prev (the first for 0).
inline void* vehicle_next_package_0x437090(void* car, void* prev) {
    return prev ? ptr<void>(prev, 0xf0) : ptr<void>(car, vehicle::kPackages);
}
// 0x43a080 (prev): the car's next wheel node after prev (the first for 0).
inline void* vehicle_next_wheel_0x43a080(void* car, void* prev) {
    return prev ? ptr<void>(prev, 0x00) : ptr<void>(car, vehicle::kWheels);
}
// 0x433e00: a colour's three floats packed as 0x00RRGGBB, the way the
// compiler wrote it: r = _ftol(c0 x -255.0), g = _ftol(c1 x -255.0) (f64
// 0x43c918), b = _ftol(c2 x 255.0) (f64 0x43c560), then b - ((r << 8) + g) << 8.
template <class X>
inline int32_t colour_pack_0x433e00(const float* c) {
    const int32_t r = int32_t(msg_detail::ftol<X>(X(c[0]) * X(-255.0)));
    u32 e = u32(r) << 8;
    const int32_t gg = int32_t(msg_detail::ftol<X>(X(c[1]) * X(-255.0)));
    e = (e + u32(gg)) << 8;
    const int32_t b = int32_t(msg_detail::ftol<X>(X(c[2]) * X(255.0)));
    return int32_t(u32(b) - e);
}

// The control setters (0x432710..0x432970, controls.h) as the game calls them.
inline void PUX_THISCALL vehicle_set_throttle_0x432710(void* c, float v) { pux::pue1::vehicle::set_throttle(*static_cast<pv::Car*>(c), v); }
inline void PUX_THISCALL vehicle_set_brake_0x432760(void* c, float v) { pux::pue1::vehicle::set_brake(*static_cast<pv::Car*>(c), v); }
inline void PUX_THISCALL vehicle_set_left_0x4327b0(void* c, float v) { pux::pue1::vehicle::set_left(*static_cast<pv::Car*>(c), v); }
inline void PUX_THISCALL vehicle_set_right_0x432800(void* c, float v) { pux::pue1::vehicle::set_right(*static_cast<pv::Car*>(c), v); }
inline void PUX_THISCALL vehicle_set_steer_0x432850(void* c, float v) { pux::pue1::vehicle::set_analog_steer(*static_cast<pv::Car*>(c), v); }
inline void PUX_THISCALL vehicle_set_axis_0x4328a0(void* c, float v) { pux::pue1::vehicle::set_axis(*static_cast<pv::Car*>(c), v); }
inline void PUX_THISCALL vehicle_clear_controls_0x4328f0(void* c) { pux::pue1::vehicle::clear_controls(*static_cast<pv::Car*>(c)); }
inline void PUX_THISCALL vehicle_set_zoom_in_0x432920(void* c, float v) { pux::pue1::vehicle::set_zoom_in(*static_cast<pv::Car*>(c), v); }
inline void PUX_THISCALL vehicle_set_zoom_out_0x432970(void* c, float v) { pux::pue1::vehicle::set_zoom_out(*static_cast<pv::Car*>(c), v); }

// 0x4329c0 (on): the horn. On: unless the horn's sound buffer (game +0x1664,
// the car's +0x1118) is already found, message 3 for the car (its id) to the
// host and to everyone, and +0x15b = 1. Off: +0x15b = 0.
inline void vehicle_horn_0x4329c0(void* car, bool on) {
    if (!on) {
        at<u8>(car, 0x15b) = 0;
        return;
    }
    if (fn_0x4097d0(ptr<void>(ptr<u8>(car, entity::kGame), 0x1654), at<u32>(car, 0x1118))) return;
    u8 msg[0x10];
    msg_init(msg, at<u32>(car, entity::kId), 3);
    msg_send_host_0x40fdd0(msg, ptr<Game>(car, entity::kGame), 1);
    msg_broadcast_0x40fc90(msg, ptr<Game>(car, entity::kGame), 1);
    at<u8>(car, 0x15b) = 1;
}

// ---- construction and destruction -----------------------------------------------

// 0x431900 (type, game, id, spawn or 0): the Vehicle. defined in vehicle.cpp
template <class X>
void* vehicle_ctor_0x431900(void* o, void* type, Game* g, u32 id, const Spawn* spawn);
// 0x432320: the destructor body; 0x432300 (slot 0): scalar deleting destructor.
void vehicle_dtor_0x432320(void* o);
void* PUX_THISCALL vehicle_vdelete_0x432300(void* o, u32 flags);

// ---- the slots ----------------------------------------------------------------------

// 0x436ff0 (slot 1, message): 3 the horn (to everyone, +0x15b = 1); 0x12 a
// state from the network (rebroadcast; applied by 0x4324a0 when newer than
// the last, +0x1120 / +0x1124 as a signed i64), then the camera snapped to
// the player's car when its flag bit 0 is set.
template <class X>
void PUX_THISCALL vehicle_message_0x436ff0(void* o, void* msg);
// 0x4324a0 (message): the network state (msg_body_state_0x40ff20's layout)
// into the car: time, flags, fuel, odometers, engine force, steering, the
// room by id; unless flag bit 0, +0x113c = 1 and +0x1140 = the old position
// minus the new; position, quaternion, momenta, force and torque 0,
// CalcAuxiliary; the controls from the signed bytes.
template <class X>
void vehicle_apply_state_0x4324a0(void* o, const void* msg);

template <class X>
void PUX_THISCALL vehicle_update_0x433f20(void* o) {
    CarScope s(o);
    GameEnv<X> env(s.car);
    pux::pue1::vehicle::vehicle_update<X>(s.car, env);
}
// 0x4331d0 (slot 3): the per-frame visuals; vehicle.cpp.
template <class X>
void PUX_THISCALL vehicle_visual_0x4331d0(void* o);
// 0x434b40 (slot 4): the per-frame pass after the render (sounds, overlays).
template <class X>
void PUX_THISCALL vehicle_frame_0x434b40(void* o);

// 0x433020 (slot 5, spawn point or null): the body placed (src/vehicle
// car_spawn), then (0x434510) the chase camera snapped if this is the followed
// car (game +0x12e0), and the car's state (message 0x12, 0x60 bytes,
// 0x40ff20) with bit 0 of +0x18 set (receivers snap their camera to it)
// broadcast, unreliable (0x40fc90, flag 0). Every spawn sends it: a race's
// cars as they are created, before their 0x11 (found in 7.4: net4's host).
template <class X>
void PUX_THISCALL vehicle_spawn_0x433020(void* o, const Spawn* s) {
    {
        CarScope sc(o);  // natively synced back to the raw fields the camera and the message read
#ifdef PUX_SUBST
        pux::pue1::vehicle::car_spawn<X>(sc.car, reinterpret_cast<const pux::pue1::vehicle::SpawnPoint*>(s));
#else
        if (!s) {
            pux::pue1::vehicle::car_spawn<X>(sc.car, static_cast<const pux::pue1::vehicle::SpawnPoint*>(nullptr));
        } else {
            pux::pue1::vehicle::SpawnPoint sp;
            sp.pos = s->pos.pos;
            sp.room = s->pos.room;
            for (unsigned i = 0; i < 11; ++i) at<u32>(&sp.rot, 4 * i) = rd<u32>(&s->rot, 4 * i);
            sp.vel = s->vel;
            pux::pue1::vehicle::car_spawn<X>(sc.car, &sp);
        }
#endif
    }
    Game* g = ptr<Game>(o, entity::kGame);
    if (o == ptr<void>(g, player::kGameFollowed)) car_camera_0x4390a0<X>(o, true);
    u8 msg[0x60];
    msg_init(msg, at<u32>(o, entity::kId), 0x12);
    at<u32>(msg, 0x0c) = 0x60;
    msg_body_state_0x40ff20<X>(msg, o);
    at<u8>(msg, 0x18) |= 1;
    msg_broadcast_0x40fc90(msg, g, 0);
}
template <class X>
CcPosition* PUX_THISCALL vehicle_position_0x432a50(void* o, CcPosition* out) {
    CarScope s(o);
    return &pux::pue1::vehicle::car_position<X>(s.car, *out);
}
inline CcMatrixRot* PUX_THISCALL vehicle_rotation_0x4322a0(void* o, CcMatrixRot* out) {
    CarScope s(o);
    return &pux::pue1::vehicle::car_rotation(s.car, *out);
}
// Slots 9, 10 and 20 fill uninitialised storage: the original copies a
// local's fields and sets the vftable word (PhOBB 0x43c1d4, PhSphere 0x43c0d0);
// natively the object is constructed there first.
template <class X>
PhOBB* PUX_THISCALL vehicle_obb_0x432b60(void* o, PhOBB* out) {
    CarScope s(o);
#ifdef PUX_SUBST
    at<u32>(out, 0) = *reinterpret_cast<const u32*>(0x43c1d4);
#else
    ::new (static_cast<void*>(out), Place{}) PhOBB;
#endif
    return &pux::pue1::vehicle::car_obb<X>(s.car, *out);
}
template <class X>
PhSphere* PUX_THISCALL vehicle_sphere_0x432e90(void* o, PhSphere* out) {
    CarScope s(o);
#ifdef PUX_SUBST
    at<u32>(out, 0) = *reinterpret_cast<const u32*>(0x43c0d0);
#else
    ::new (static_cast<void*>(out), Place{}) PhSphere;
#endif
    return &pux::pue1::vehicle::car_sphere<X>(s.car, *out);
}
inline CcCoord3d* PUX_THISCALL vehicle_velocity_0x4322d0(void* o, CcCoord3d* out) {
    CarScope s(o);
    return &pux::pue1::vehicle::car_velocity(s.car, *out);
}
template <class X>
void PUX_THISCALL vehicle_contact_0x437670(void* o, PhCollidedPolyList* polys) {
    CarScope s(o);
    GameEnv<X> env(s.car);
    pux::pue1::vehicle::vehicle_contact<X>(s.car, env, polys);
}
// 0x437b40 (slot 17, other): `other` (a game object) touched this car.
template <class X>
void PUX_THISCALL vehicle_on_collide_0x437b40(void* o, void* other) {
    CarScope s(o);
    GameEnv<X> env(s.car);
    pux::pue1::vehicle::Body b;
    b.car = static_cast<pv::Car*>(vcall<void*>(other, 13));
    b.package = vcall<void*>(other, 14);
    b.boost = vcall<void*>(other, 15);
    b.object = other;
    b.collidable = at<u8>(other, body::kCollide) != 0;
    pux::pue1::vehicle::vehicle_on_collide<X>(s.car, env, b);
}
template <class X>
void PUX_THISCALL vehicle_move_0x4370b0(void* o, const CcCoord3d* v) {
    CarScope s(o);
    pux::pue1::vehicle::car_move<X>(s.car, *v);
}
template <class X>
void PUX_THISCALL vehicle_impulse_0x437150(void* o, CcCoord3d* point, CcCoord3d* j) {
    CarScope s(o);
    pux::pue1::vehicle::car_impulse<X>(s.car, *point, *j);
}
// 0x432d70 (slot 20): the box of the car's mass block: the rotation (slot
// 8), centre the body's position (+0x1190) and room, half extents the
// record's +0x90 (the mass block's size), copied out of a local PhOBB as its
// copy constructor would (the lists too; the original first stores one byte
// of the poly-list word, then the word).
PhOBB* PUX_THISCALL vehicle_mass_obb_0x432d70(void* o, PhOBB* out);


// ---- definitions -------------------------------------------------------------------

template <class X>
void* vehicle_ctor_0x431900(void* o, void* type, Game* g, u32 id, const Spawn* spawn) {
#ifdef PUX_SUBST
    body_ctor(o, g, id, spawn);
    pv::Car& car = *static_cast<pv::Car*>(o);
    ::new (static_cast<void*>(&car.body), Place{}) CcRigidBody;  // Cc.dll's, through the import
#else
    // The native Car's members first (the raw block cleared: the original's
    // heap block is not, and every field read is written below or by the bases).
    pv::Car& car = *::new (o, Place{}) pv::Car;
    body_ctor(o, g, id, spawn);
#endif
    set_vtable(o, vt::vehicle());
    // the town's vehicle list (+0x184; links +0xe8 / +0xec)
    u8* town = ptr<u8>(o, body::kTown);
    at<u32>(o, vehicle::kLevelNext) = at<u32>(town, vehicle::kTownVehicles);
    if (u8* n = ptr<u8>(o, vehicle::kLevelNext)) set_ptr(n, vehicle::kLevelPrev, o);
    set_ptr(ptr<u8>(o, body::kTown), vehicle::kTownVehicles, o);
#ifdef PUX_SUBST
    at<u32>(o, vehicle::kDriver) = 0;
    at<u32>(o, vehicle::kWheels) = 0;
    const pux::pue1::vehicle::SpawnPoint* sp = reinterpret_cast<const pux::pue1::vehicle::SpawnPoint*>(spawn);
#else
    car.user = &car;
    pux::pue1::vehicle::SpawnPoint spn;
    const pux::pue1::vehicle::SpawnPoint* sp = nullptr;
    if (spawn) {
        spn.pos = spawn->pos.pos;
        spn.room = spawn->pos.room;
        for (unsigned i = 0; i < 11; ++i) at<u32>(&spn.rot, 4 * i) = rd<u32>(&spawn->rot, 4 * i);
        spn.vel = spawn->vel;
        sp = &spn;
    }
#endif
    pux::pue1::vehicle::build_detail::car_fields<X>(car, static_cast<const u8*>(type), sp, ptr<CcRoom>(town, vehicle::kTownWorld));
#ifndef PUX_SUBST
    // The record word (+0xf0), which the rest of the constructor reads (the
    // shadow texture, the engine sound): car_fields sets the native member;
    // the raw block gets it only at the end (car_sync_to_raw), so set it now.
    set_ptr(o, vehicle::kRecord, car.record);
#endif

    // the model: the type's blueprint instanced in the town's world room
    if (CcBlueprint* bp = ptr<CcBlueprint>(type, vtype::kBlueprint))
        set_ptr(o, vehicle::kModel, bp->MakeInstance(ptr<CcRoom>(ptr<u8>(o, body::kTown), vehicle::kTownWorld), true));
    if (ptr<CcNamedSrtNode>(o, vehicle::kModel)) {
        set_ptr(o, vehicle::kFrontCam, ptr<CcNamedSrtNode>(o, vehicle::kModel)->GetByName(xstr(0x44262c)));  // "frontcam"
        set_ptr(o, vehicle::kBackCam, ptr<CcNamedSrtNode>(o, vehicle::kModel)->GetByName(xstr(0x442624)));   // "backcam"
    }
    // wheel0..wheel3 (0x44261c, 0x442614, 0x44260c, 0x442604): a wheel node
    // each at the head of the list, its skid mark (0x4308f0(town, 0.3f,
    // 1.7e38f)); a missing node crashes the original (GetNodeRelation on 0)
    static constexpr u32 kNames[4] = {0x44261c, 0x442614, 0x44260c, 0x442604};
    for (int i = 0; i < 4; ++i) {
        CcNamedSrtNode* n = ptr<CcNamedSrtNode>(o, vehicle::kModel)->GetByName(xstr(kNames[i]));
        n->GetNodeRelation(ptr<CcNamedSrtNode>(o, vehicle::kModel));
        const CcCoord3d rel = n->relative.t;  // node +0x4c
        const int type_i = i < 2 ? 0 : 1;
#ifdef PUX_SUBST
        pv::Wheel* w = static_cast<pv::Wheel*>(::operator new(vehicle::kWheelSize));
        if (w) {
            // 0x43a0a0: the car, at the head of its list
            set_ptr(w, 0x08, o);
            at<u32>(w, 0x00) = at<u32>(o, vehicle::kWheels);
            if (u8* nx = ptr<u8>(w, 0x00)) set_ptr(nx, 0x04, w);
            at<u32>(w, 0x04) = 0;
            set_ptr(ptr<u8>(w, 0x08), vehicle::kWheels, w);
            pux::pue1::vehicle::build_detail::init_wheel<X>(car, *w, rel, n, type_i);
        }
#else
        pux::pue1::vehicle::build_detail::make_wheel<X>(car, i, rel, n, type_i);
        pv::Wheel* w = &car.wheels[3 - i];
#endif
        void* skid = ::operator new(vehicle::kSkidSize);
        skid = skid ? skid_ctor_0x4308f0<X>(skid, ptr<u8>(o, body::kTown), 0.3f, 0x7f000000u) : nullptr;
        pux::pue1::vehicle::wheel_skid(*w) = skid;  // a failed wheel allocation crashes the original here
    }
    // the shadow: a darkening projector with the type's shadow texture, 5 deep
    if (ptr<void>(type, 0x38)) {
        CcProjector p;
        p.depth = 5.0f;
        p.SetDarken();
        p.SetTexture(ptr<GtTextureReference>(ptr<u8>(o, vehicle::kRecord), 0x38)->GetTexture());
        p.use_axis = 1;
        p.enabled = 1;
        set_ptr(o, vehicle::kShadow, p.AddToRoom(ptr<CcRoom>(ptr<u8>(o, body::kTown), vehicle::kTownWorld)));
    }  // ~CcProjector
#ifndef PUX_SUBST
    car_sync_to_raw(car);  // the chase camera reads the raw position (+0x1190) and room (+0x123c)
#endif
    if (vehicle_is_player_0x432a30(o)) car_camera_0x4390a0<X>(o, true);
    // the engine sound: a buffer of the type's sound at the car's centre of
    // mass, with its velocity, pitch 0.3 (0x409f00: +0x30), distances 50..200, looping
    u8* rec = ptr<u8>(o, vehicle::kRecord);
    at<u32>(o, vehicle::kEngineSound) = fn_0x4093e0(ptr<void>(rec, vtype::kSound), 1);
    if (void* buf = fn_0x4097d0(ptr<void>(ptr<u8>(o, vehicle::kRecord), vtype::kSound), at<u32>(o, vehicle::kEngineSound))) {
        CcPosition at_pos;
        pux::pue1::vehicle::car_position<X>(car, at_pos);
        fn_0x409f70(buf, &at_pos);
        CcCoord3d v;
        for (unsigned i = 0; i < 12; i += 4) at<u32>(&v, i) = at<u32>(o, 0x120c + i);
        fn_0x409fd0(buf, &v);
        fn_0x409f00(buf, 0.3f);
        fn_0x409f30(buf, 50.0f, 200.0f);
        fn_0x409e40(buf, 1);
    }
#ifndef PUX_SUBST
    car_sync_to_raw(car);
#endif
    return o;
}

template <class X>
void vehicle_apply_state_0x4324a0(void* o, const void* msg) {
    CarScope s(o);
    pv::Car& car = s.car;
    auto f = [&car](unsigned off) -> float& { return pux::pue1::vehicle::field<float>(car, off); };
    auto u = [&car](unsigned off) -> u32& { return pux::pue1::vehicle::field<u32>(car, off); };
    const u8* m = static_cast<const u8*>(msg);
    u(0x1120) = rd<u32>(m, 0x10);
    u(0x1124) = rd<u32>(m, 0x14);
    at<u8>(o, 0x158) = (m[0x18] & 2) == 2;
    at<u8>(o, 0x159) = (m[0x18] & 4) == 4;
    f(0x1128) = F(X(int32_t(m[0x19])) * X(exe::ref<float>(0x43c50c)));  // fild; fmul 0.5
    f(0x112c) = F(X(int32_t(rd<uint16_t>(m, 0x1a))));
    f(0x1130) = F(X(int32_t(rd<uint16_t>(m, 0x1c))));
    f(0x144) = F(X(int32_t(rd<int16_t>(m, 0x20))) * X(exe::ref<float>(0x43cbe0)));  // 1/4096
    f(0x150) = F(X(int32_t(int8_t(m[0x22]))) * X(exe::ref<float>(0x43cbdc)));      // 1/127
    f(0x154) = F(X(int32_t(int8_t(m[0x23]))) * X(exe::ref<float>(0x43cbdc)));
    pux::pue1::vehicle::room(car) = ptr<CcWorld>(ptr<u8>(o, body::kTown), vehicle::kTownWorld)->GetRoomById(rd<int32_t>(m, 0x24));
    if (!(m[0x18] & 1)) {
        // a correction to show: +0x113c = 1, +0x1140 = old position - new
        u(0x113c) = 0x3f800000;
        float d[3];
        d[0] = F(X(f(0x1190)) - X(rd<float>(m, 0x28)));
        d[1] = F(X(f(0x1194)) - X(rd<float>(m, 0x2c)));
        d[2] = F(X(f(0x1198)) - X(rd<float>(m, 0x30)));
        for (unsigned i = 0; i < 3; ++i) u(0x1140 + 4 * i) = at<u32>(d, 4 * i);
    }
    for (unsigned i = 0; i < 3; ++i) u(0x1190 + 4 * i) = rd<u32>(m, 0x28 + 4 * i);
    for (unsigned i = 0; i < 4; ++i) u(0x119c + 4 * i) = rd<u32>(m, 0x34 + 4 * i);
    for (unsigned i = 0; i < 3; ++i) u(0x11ac + 4 * i) = rd<u32>(m, 0x44 + 4 * i);
    for (unsigned i = 0; i < 3; ++i) u(0x11b8 + 4 * i) = rd<u32>(m, 0x50 + 4 * i);
    for (unsigned off = 0x1224; off < 0x123c; off += 4) u(off) = 0;  // force, torque
    car.body.CalcAuxiliary();
    // the controls: +0x1e throttle (> 0) or brake (x -1/127), +0x1f right or left
    const int8_t a = int8_t(m[0x1e]);
    if (a > 0) {
        u(0x108) = 0;
        f(0x104) = F(X(int32_t(a)) * X(exe::ref<float>(0x43cbdc)));
    } else {
        u(0x104) = 0;
        f(0x108) = F(X(int32_t(a)) * X(exe::ref<float>(0x43cbd8)));
    }
    const int8_t st = int8_t(m[0x1f]);
    if (st > 0) {
        u(0x10c) = 0;
        f(0x110) = F(X(int32_t(st)) * X(exe::ref<float>(0x43cbdc)));
    } else {
        u(0x110) = 0;
        f(0x10c) = F(X(int32_t(st)) * X(exe::ref<float>(0x43cbd8)));
    }
}

template <class X>
void PUX_THISCALL vehicle_message_0x436ff0(void* o, void* msg) {
    const u32 type = at<u32>(msg, 0x8);
    if (type == 3) {
        msg_broadcast_0x40fc90(msg, ptr<Game>(o, entity::kGame), 1);
        at<u8>(o, 0x15b) = 1;
        return;
    }
    if (type != 0x12) return;
    msg_broadcast_0x40fc90(msg, ptr<Game>(o, entity::kGame), 0);
    // newer than the last state: (+0x14, +0x10) > (+0x1124, +0x1120), signed high word
    const int32_t hi = at<int32_t>(msg, 0x14), mine = at<int32_t>(o, 0x1124);
    if (hi > mine || (hi == mine && at<u32>(msg, 0x10) > at<u32>(o, 0x1120))) vehicle_apply_state_0x4324a0<X>(o, msg);
    if ((at<u8>(msg, 0x18) & 1) && vehicle_is_player_0x432a30(o)) car_camera_0x4390a0<X>(o, true);
}

template <class X>
void PUX_THISCALL vehicle_visual_0x4331d0(void* o) {
    using Fp = pux::cc::Fpu<X>;
    CarScope s(o);
    pv::Car& car = s.car;
    auto f = [&car](unsigned off) -> float& { return pv::field<float>(car, off); };
    const u8* rec = pv::record(car);
    auto r = [rec](unsigned off) { return rd<float>(rec, off); };
    u8* town = ptr<u8>(o, body::kTown);

    // 1. the car's state (message 0x12, 0x60 bytes) to the host and to
    // everyone, when its driver is run on this machine
    if (player_is_here_0x42b450(ptr<u8>(o, vehicle::kDriver))) {
        u8 msg[0x60];
        msg_init(msg, at<u32>(o, entity::kId), 0x12);
        at<u32>(msg, 0x0c) = 0x60;
        msg_body_state_0x40ff20<X>(msg, o);
        msg_send_host_0x40fdd0(msg, ptr<Game>(o, entity::kGame), 0);
        msg_broadcast_0x40fc90(msg, ptr<Game>(o, entity::kGame), 0);
    }

    // 2. the model follows the body: its translation R^T (-com) + position,
    // plus the network correction +0x1140 x +0x113c; the town's world as its
    // room (its slot 1), its rotation R
    if (CcSrtNode* m = ptr<CcSrtNode>(o, vehicle::kModel)) {
        const X sh = X(f(0x113c));
        float t[3];
        t[0] = F(sh * X(f(0x1140)));
        t[1] = F(sh * X(f(0x1144)));
        t[2] = F(sh * X(f(0x1148)));
        CcCoord3d& p = m->pos;  // +0x94
        float c[3];
        c[0] = F(Fp::neg(X(r(0x9c))));
        c[1] = F(Fp::neg(X(r(0xa0))));
        c[2] = F(Fp::neg(X(r(0xa4))));
        for (unsigned i = 0; i < 3; ++i) at<u32>(&p, 4 * i) = at<u32>(c, 4 * i);
        alignas(4) u8 rb[sizeof(CcMatrixRot)];
        const float* M = vcall<CcMatrixRot*>(o, 8, reinterpret_cast<CcMatrixRot*>(rb))->m;
        // PUE1's order (0x433235): y and z summed as (y, x) + z, x as (y + z) + x
        const X s1 = (X(M[4]) * X(p.y) + X(M[1]) * X(p.x)) + X(M[7]) * X(p.z);
        const X s2 = (X(M[5]) * X(p.y) + X(M[2]) * X(p.x)) + X(M[8]) * X(p.z);
        const X s3 = (X(M[3]) * X(p.y) + X(M[6]) * X(p.z)) + X(p.x) * X(M[0]);
        p.x = F(s3);
        p.y = F(s1);
        p.z = F(s2);
        p.x = F(X(f(0x1190)) + X(p.x));
        p.y = F(X(f(0x1194)) + X(p.y));
        p.z = F(X(f(0x1198)) + X(p.z));
        p.x = F(X(t[0]) + X(p.x));
        p.y = F(X(t[1]) + X(p.y));
        p.z = F(X(t[2]) + X(p.z));
        m->SetRoom(ptr<CcRoom>(town, vehicle::kTownWorld), true);
        m->rot = pv::field<Cc3Matrix>(car, 0x11c4);  // CcMatrixRot::operator=(Cc3Matrix&)
        m->NotifyChange();
        m->GetWorldRelation();
    }

    // 3. the model's ambient light: the colour of the ground 5 m under the
    // body's origin (the polygon's paint at the hit point, by its corners'
    // barycentric weights)
    {
        PhLine line;
        line.follow = false;
        line.dynamic = false;
        for (unsigned i = 0; i < 12; i += 4) at<u32>(&line.start, i) = at<u32>(&f(0x1190), i);
        line.room = pv::room(car);
        at<u32>(&line.end.x, 0) = at<u32>(&f(0x1190), 0);
        at<u32>(&line.end.z, 0) = at<u32>(&f(0x1198), 0);
        line.end.y = F(X(f(0x1194)) - X(5.0f));  // 0x43c568
        if (line.GetBspCollision() && line.poly) {
            float H[3];  // the hit point
            at<u32>(H, 0) = at<u32>(&line.start.x, 0);
            H[1] = F(X(line.start.y) - X(line.t) * X(5.0f));
            at<u32>(H, 8) = at<u32>(&line.start.z, 0);
            CcObjPolygon* op = line.poly;
            CcObject* ob = op->GetOwnerObject();
            CcPolygon* mp = line.poly->GetMeshPoly();
            if (mp && ob) {
                CcSrtNode* on = ob;
                on->GetWorldRelation();
                float A[3], B[3], C[3];  // the corners' colours: [esp+0x2c], [esp+0x44], [esp+0x38]
                const X k255 = X(exe::ref<float>(0x43c974));  // 1/255
                CcPolyPaint* pp = pux::cc::ptr_as<CcPolyPaint>(mp->paint);
                auto byte = [pp](unsigned i) { return X(int32_t(pux::cc::field<u8>(pp, 4 + i))); };
                if (pp && pp->GetPaintType() == 1) {
                    A[0] = F(byte(2) * k255), A[1] = F(byte(1) * k255), A[2] = F(byte(0) * k255);
                    for (int i = 0; i < 3; ++i) C[i] = A[i], B[i] = A[i];
                } else if (pp && pp->GetPaintType() == 3) {
                    A[0] = F(byte(2) * k255), A[1] = F(byte(1) * k255), A[2] = F(byte(0) * k255);
                    B[0] = F(byte(6) * k255), B[1] = F(byte(5) * k255), B[2] = F(byte(4) * k255);
                    C[0] = F(byte(10) * k255), C[1] = F(byte(9) * k255), C[2] = F(byte(8) * k255);
                } else if (pp && pp->GetPaintType() == 4) {
                    for (unsigned i = 0; i < 3; ++i) {
                        at<u32>(A, 4 * i) = pux::cc::field<u32>(pp, 0x04 + 4 * i);
                        at<u32>(B, 4 * i) = pux::cc::field<u32>(pp, 0x14 + 4 * i);
                        at<u32>(C, 4 * i) = pux::cc::field<u32>(pp, 0x24 + 4 * i);
                    }
                } else {
                    A[0] = A[1] = A[2] = 1.0f;
                    for (int i = 0; i < 3; ++i) C[i] = A[i], B[i] = A[i];
                }
                // the corners in the world: the object's world matrix (+0x58)
                // and translation (+0x84)
                auto W = [on](unsigned off) { return X(pux::cc::field<float>(on, off)); };
                auto wx = [&](const CcVertex* v) { return ((W(0x64) * X(v->y) + W(0x70) * X(v->z)) + W(0x58) * X(v->x)) + W(0x84); };
                auto wy = [&](const CcVertex* v) { return ((W(0x68) * X(v->y) + W(0x74) * X(v->z)) + W(0x5c) * X(v->x)) + W(0x88); };
                auto wz = [&](const CcVertex* v) { return ((W(0x6c) * X(v->y) + W(0x78) * X(v->z)) + W(0x60) * X(v->x)) + W(0x8c); };
                const CcVertex* v0 = ob->GetMesh()->GetVertex(mp->a);
                const float P0[3] = {F(wx(v0)), F(wy(v0)), F(wz(v0))};
                const CcVertex* v1 = ob->GetMesh()->GetVertex(mp->b);
                const float P1[3] = {F(wx(v1)), F(wy(v1)), F(wz(v1))};
                const CcVertex* v2 = ob->GetMesh()->GetVertex(mp->c);
                const X x2 = wx(v2), y2 = wy(v2);
                const float z2 = F(wz(v2));
                float e0[3], e1[3];
                for (int i = 0; i < 3; ++i) e0[i] = F(X(P0[i]) - X(H[i]));
                for (int i = 0; i < 3; ++i) e1[i] = F(X(P1[i]) - X(H[i]));
                const float e2x = F(x2 - X(H[0]));
                const X E2y = y2 - X(H[1]);
                const X E2z = X(z2) - X(H[2]);
                // the unit normal N = e1 x e2 / |e1 x e2| (L kept)
                float n[3];
                n[0] = F(X(e1[1]) * E2z - E2y * X(e1[2]));
                n[1] = F(X(e2x) * X(e1[2]) - E2z * X(e1[0]));
                n[2] = F(E2y * X(e1[0]) - X(e2x) * X(e1[1]));
                const float L = F(Fp::sqrt((X(n[2]) * X(n[2]) + X(n[1]) * X(n[1])) + X(n[0]) * X(n[0])));
                const X inv = X(1.0f) / X(L);
                const float N[3] = {F(X(n[0]) * inv), F(X(n[1]) * inv), F(X(n[2]) * inv)};
                // the weights: N . (e2 x e0) and N . (e1 x e0)
                const float ax = F(E2y * X(e0[2]) - E2z * X(e0[1]));
                const X Ay = E2z * X(e0[0]) - X(e2x) * X(e0[2]);
                const X Az = X(e2x) * X(e0[1]) - E2y * X(e0[0]);
                const X w0 = (X(N[2]) * Az + X(N[1]) * Ay) + X(ax) * X(N[0]);
                const X Bx = X(e1[2]) * X(e0[1]) - X(e1[1]) * X(e0[2]);
                const X By = X(e1[0]) * X(e0[2]) - X(e1[2]) * X(e0[0]);
                const X Bz = X(e1[1]) * X(e0[0]) - X(e1[0]) * X(e0[1]);
                const X w1 = (X(N[2]) * Bz + X(N[1]) * By) + Bx * X(N[0]);
                const float cbw1 = F(X(C[2]) * w1);
                const float bbw0 = F(X(B[2]) * w0);
                const float agl = F(X(A[1]) * X(L));
                const float abl = F(X(A[2]) * X(L));
                const float r1 = F(X(A[0]) * X(L) + X(B[0]) * w0);
                const X g1 = X(agl) + X(B[1]) * w0;
                const float b1 = F(X(abl) + X(bbw0));
                const float r2 = F(X(r1) + X(C[0]) * w1);
                const float g2 = F(g1 + X(C[1]) * w1);
                const float b2 = F(X(b1) + X(cbw1));
                const X kk = X(1.0f) / ((w0 + w1) + X(L));
                float col[3];
                col[0] = F(X(r2) * kk);
                col[1] = F(X(g2) * kk);
                col[2] = F(X(b2) * kk);
                if (CcSrtNode* m = ptr<CcSrtNode>(o, vehicle::kModel)) {
                    CcColorInt ci;
                    ci.value = u32(colour_pack_0x433e00<X>(col)) | 0xff000000u;  // 0x416cb0
                    m->SetAmbience(ci, true);
                }
            }
        }
    }

    // 4. the in-car camera (game camera mode 3, not overhead): at the front
    // camera node (the back one when looking back), its field of view
    // 70 + speed^2 / 100 degrees, at most 100
    {
        u8* g = ptr<u8>(o, entity::kGame);
        if (ptr<u8>(g, vehicle::kGamePlayerCar) == static_cast<u8*>(o) && at<u32>(g, 0x1298) == 3 && !at<u8>(g, 0x129e)) {
            CcCamera* cam = ptr<CcCamera>(g, 0x12dc);
            CcNamedSrtNode* node = ptr<CcNamedSrtNode>(o, at<u8>(g, 0x129d) ? vehicle::kBackCam : vehicle::kFrontCam);
            if (node) {
                node->GetWorldRelation();
                cam->SetMatrixRotation();
                cam->SetPosAndTracePortals(pux::cc::field<CcCoord3d>(node, 0x84), 0.0f);
                for (unsigned i = 0; i < 44; i += 4) pux::cc::field<u32>(cam, 0xa0 + i) = pux::cc::field<u32>(node, 0x58 + i);
                cam->NotifyChange();
                const X sp = X(f(0x148));
                float fov = F(sp * sp * X(0.01f) + X(70.0f));  // 0x43c504, 0x43cbe8
                if (!(X(fov) >= X(70.0f)))  // PUE1: below or NaN
                    fov = 70.0f;
                else if (X(fov) > X(100.0f))  // 0x43c6f4 (a NaN stays)
                    fov = 100.0f;
                cam->SetFov(fov);
            }
        }
    }

    // 5. the shadow projector: straight down (axis angles -pi/2, the car's
    // heading, 0) over the box centre, sized by the box's extents projected
    // on it, x 1.1, 3 deep
    if (CcProjector* pj = ptr<CcProjector>(o, vehicle::kShadow)) {
        alignas(4) u8 rb[sizeof(CcMatrixRot)];
        const float* M = vcall<CcMatrixRot*>(o, 8, reinterpret_cast<CcMatrixRot*>(rb))->m;
        float* axis = reinterpret_cast<float*>(pj->axis_raw);
        at<u32>(axis, 0) = 0xbfc90fdbu;  // -pi/2
        axis[1] = F(Fp::atan2(X(M[6]), X(M[8])));
        at<u32>(axis, 8) = 0;
        CcPosition at_pos;
        const CcPosition* q = vcall<CcPosition*>(o, 6, &at_pos);
        for (unsigned i = 0; i < 12; i += 4) at<u32>(&pj->origin, i) = rd<u32>(q, i);
        pj->origin.x = F(X(r(0x84)) + X(pj->origin.x));
        pj->origin.y = F(X(r(0x88)) + X(pj->origin.y));
        pj->origin.z = F(X(r(0x8c)) + X(pj->origin.z));
        pj->origin.y = F(X(pj->origin.y) - X(r(0x7c)));
        pj->rot.FromAxisRot(pj->axis());
        const float* P = pj->rot.m;
        const X a1 = pv::update_detail::absx(((X(M[5]) * X(P[2]) + X(M[4]) * X(P[1])) + X(M[3]) * X(P[0]))) * X(r(0x7c));
        const X a0 = pv::update_detail::absx(((X(M[2]) * X(P[2]) + X(M[1]) * X(P[1])) + X(M[0]) * X(P[0]))) * X(r(0x78));
        pj->sx = F((a1 + a0) * X(1.1f));  // 0x43cbe4
        const X b1 = pv::update_detail::absx(((X(M[5]) * X(P[5]) + X(M[4]) * X(P[4])) + X(M[3]) * X(P[3]))) * X(r(0x7c));
        const X b2 = pv::update_detail::absx(((X(M[8]) * X(P[5]) + X(M[7]) * X(P[4])) + X(M[6]) * X(P[3]))) * X(r(0x80));
        pj->sy = F((b1 + b2) * X(1.1f));
        pj->depth = 3.0f;
    }

    // 6. each wheel's skid mark follows it
    for (pv::Wheel* w = pv::first_wheel(car); w; w = pv::next_wheel(car, *w)) {
        CcPosition p;
        vcall<CcPosition*>(o, 6, &p);
        CcSrtNode* n = static_cast<CcSrtNode*>(pv::wheel_node(*w));
        n->GetWorldRelation();
        p.SetPosAndTracePortals(pux::cc::field<CcCoord3d>(n, 0x84), 0.0f);
        if (void* sk = pv::wheel_skid(*w)) skid_add_0x4309a0<X>(sk, &p);
    }
}
// ---- slot 4 (0x434b40): the pass after the render -------------------------------

// Defined by other areas (src/game/game.h includes them all):
template <class X>
inline X package_since_pickup_0x42a320(void* self);  // package.h
template <class X>
inline X package_since_delivery_0x42a350(void* self);  // package.h
template <class X>
inline float* town_map_point_0x42eab0(void* t, float* out, const float* p);  // hud.h

namespace vehicle_frame_detail {

inline float fbits(u32 v) { return __builtin_bit_cast(float, v); }
inline CcColorInt colour(u32 v) {
    CcColorInt c;
    c.value = v;
    return c;
}
// ftol(v) << 24 | 0xffffff: white at that opacity (v already x 255).
template <class X>
inline u32 white(X v) {
    return (u32(msg_detail::ftol<X>(v)) << 24) | 0xffffffu;
}
inline GtDevice* device(void* car) { return ptr<GtDevice>(ptr<u8>(car, entity::kGame), 0x12d8); }
// The car's package list as the loops step it inline (p ? p +0xf0 : car +0xfc).
inline u8* next_package(void* car, u8* p) { return p ? ptr<u8>(p, 0xf0) : ptr<u8>(car, vehicle::kPackages); }
// The settings' 0x40f330 below 1: the small layout.
inline bool small_layout(void* car) {
    return int32_t(at<u32>(ptr<u8>(car, entity::kGame), 0x54)) < 1;
}
// 64 or 32 / the icon's larger side: height, width, then the larger one read again.
inline int32_t larger_side(GtTexture* t) {
    const int32_t h = t->GetOriginalHeight(0);
    const int32_t w = t->GetOriginalWidth(0);
    return w > h ? t->GetOriginalWidth(0) : t->GetOriginalHeight(0);
}
// A needle corner as the original sets it after GtVertex(): not projected,
// z 0, rhw 1, colour (r, g, 0) given as float bits. Its alpha (+0x20) is
// never written: the original's stack word (the material does not blend).
inline void needle_vertex(GtVertex& v, u32 r, u32 g) {
    v.projected = 0;
    v.z = 0.0f;
    v.r = fbits(r);
    v.g = fbits(g);
    v.b = 0.0f;
    v.rhw = 1.0f;
}
constexpr u32 kOne = 0x3f800000u, k46 = 0x3e38b8b9u, k109 = 0x3edadadbu, k1 = 0x3b808081u;  // 1, 46/255, 109/255, 1/255

// 0x435f25..0x435ff3 (the same in each mode's case): the debug lines' start,
// the car's box (slot 9) bottom + 0.5 (0x43c50c), moved along the rotation's
// third row (slot 8) by the box's half length (+0x54): the car's front.
template <class X>
void ai_line_start(void* o, CcPosition* at_pos, PhOBB* ob, void* rot) {
    vcall<PhOBB*>(o, 9, ob);
    const float* R = vcall<CcMatrixRot*>(o, 8, rot)->m;
    float row[3];
    for (unsigned i = 0; i < 3; ++i) at<u32>(row, 4 * i) = rd<u32>(R + 6, 4 * i);
    vcall<CcPosition*>(o, 6, at_pos);
    CcCoord3d& p = at_pos->pos;
    p.y = F(X(p.y) - X(ob->ext.y) + X(0.5f));
    const X vx = X(row[0]) * X(ob->ext.z);
    const X vy = X(row[1]) * X(ob->ext.z);
    const float vz = F(X(row[2]) * X(ob->ext.z));
    CcCoord3d c;
    c.x = F(X(p.x) + vx);
    c.y = F(vy + X(p.y));
    c.z = F(X(p.z) + X(vz));
    *at_pos = c;  // CcPosition::operator=(CcCoord3d&)
}

// 0x43643d..0x436482 / 0x436517..0x43655c: the engine sound's pitch,
// |speed (+0x148)| / +0x13c x (+0x140 x 1e-5 (0x43c528, a double)) x 0.05
// (0x43cc44, 0x3d4ccccc) when +0x140 is set, else / +0x138 x 0.02
// (0x43cc40); plus 0.3 (0x43c620).
template <class X>
float engine_pitch(pv::Car& car) {
    auto f = [&car](unsigned off) { return pv::field<float>(car, off); };
    X v = pv::update_detail::absx(X(f(0x148)));
    const int32_t n = pv::field<int32_t>(car, 0x140);
    if (n != 0)
        v = (v / X(f(0x13c))) * (X(n) * X(1e-5)) * X(exe::ref<float>(0x43cc44));
    else
        v = v / X(f(0x138)) * X(0.02f);
    return F(v + X(0.3f));
}

}  // namespace vehicle_frame_detail

// 0x434b40 (slot 4): the car's pass after the render.
//  1. 0x434b40..0x436420: with the game's debug flag (+0x12c1) and the
//     driver's +0x18, the AI's path as lines from the car's front (by game
//     mode, +0x2a0, the jump table 0x4382a8): 1 Delivery Express the
//     driver's AI graph nodes +0xa8 (green), +0xac (red), +0xa4 (blue); 2 the
//     point +0xa0 (green); 3 and 4 the nodes +0xa4 (green), +0xa8 (red).
//  2. 0x436420..0x43657d: the engine sound (the type's sound +0x44, buffer
//     id +0x1108; started looping, pitch 0.3 (ctor), 50..200, when it is
//     not found): pitch by the speed, position and velocity.
//  3. 0x43657d..0x436616: the horn (game +0x1664, id +0x1118): moved with
//     the car while it plays; started (10..50) on +0x15b; +0x15b cleared.
//  4. 0x436616..0x4366ca: the refuelling sound (game +0x1678, Refuling.wav,
//     id +0x110c) while +0x15e, else stopped.
//  5. 0x4366ca..0x436800: the tyre skid (game +0x167c, skidhard.wav, id +0x1110)
//     while +0x14c > 0: volume +0x14c / 2 (at most 1), pitch (+0x14c - 2) x
//     0.02 + 1; else stopped.
//  6. 0x436800..0x4369c2: a crash sound unless one plays (game +0x12f0's
//     0x4088e0 on id +0x1114): by the hit +0x1134 (> 20: +0x1688, > 7.5:
//     +0x1684) or else +0x1138 (> 20000: +0x1690, > 10000: +0x168c), volume
//     0..1, pitch 1 +- (rand - 0x3fff) x 1e-5 within 0.9..1.1; +0x1134 and
//     +0x1138 cleared.
//  7. 0x4369c2..0x436c6a: with the HUD shown (game +0x161d): the name tag
//     over the car (not the local player's own), and in Thunder Race the
//     bomb (game +0x11ec) over the car that has it (driver +0x48 > 0),
//     pulsing in its first 5 s (driver +0x58 x 1e-5), faded beyond 25.
//  8. 0x436c6a..0x437930: the camera's car only. Delivery Express: its
//     packages' icons in a row at the bottom centre, each moving in from
//     (and out to) the screen's centre or its map point around the pickup
//     and the delivery.
//  9. 0x437930..0x43829d: the speedometer with its needle and the
//     odometer ("%04.0f", +0x1130 / 1000); Delivery Express also the
//     average gauge (+0x164, 1000 samples) and the fuel gauge (+0x1128),
//     with the blinking low-fuel icon (record +0x34) and its beep.
template <class X>
void PUX_THISCALL vehicle_frame_0x434b40(void* o) {
    using namespace vehicle_frame_detail;
    using Fp = pux::cc::Fpu<X>;
    using pv::update_detail::absx;
    CarScope s(o);
    pv::Car& car = s.car;
    auto f = [&car](unsigned off) -> float& { return pv::field<float>(car, off); };
    auto game = [o] { return ptr<u8>(o, entity::kGame); };
    auto drv = [o] { return ptr<u8>(o, vehicle::kDriver); };
    auto town = [o] { return ptr<u8>(o, body::kTown); };
    auto rec = [o] { return ptr<u8>(o, vehicle::kRecord); };
    auto position = [o](void* buf) { return vcall<CcPosition*>(o, 6, buf); };
    auto velocity = [o](void* buf) { return vcall<CcCoord3d*>(o, 11, buf); };

    // 1. 0x434b40..0x436420: the AI's path (debug)
    if (at<u8>(game(), 0x12b1) && at<u8>(drv(), 0x18)) {
        const u32 mode = at<u32>(game(), 0x2a0) - 1u;
        if (mode <= 3) {
            alignas(8) u8 ob[sizeof(PhOBB)];  // filled by slot 9 in place
            alignas(4) u8 rot[sizeof(CcMatrixRot)];
            alignas(4) u32 pb[4];
            CcPosition* at_pos = reinterpret_cast<CcPosition*>(pb);
            ai_line_start<X>(o, at_pos, reinterpret_cast<PhOBB*>(ob), rot);
            auto node = [&](unsigned off) {
                return aigraph_pos_0x40de40(ptr<u8>(ptr<u8>(game(), 0x12bc), 0x11c), at<int32_t>(drv(), off));
            };
            auto cam = [&] { return ptr<CcCamera>(game(), 0x12dc); };
            if (mode == 0) {  // 0x435f25: Delivery Express
                CcCoord3d* a = node(0xa8);
                CcCoord3d* b = node(0xac);
                CcCoord3d* c = node(0xa4);
                cam()->RenderLine(at_pos->pos, *a, 0xff00, 0xff00, true, true);
                cam()->RenderLine(*a, *b, 0xff0000, 0xff0000, true, true);
                cam()->RenderLine(*b, *c, 0xff, 0xff, true, true);
            } else if (mode == 1) {  // 0x43618a: a copy of the driver's +0xa0
                CcCoord3d t;
                for (unsigned i = 0; i < 12; i += 4) at<u32>(&t, i) = at<u32>(drv(), 0xa0 + i);
                cam()->RenderLine(at_pos->pos, t, 0xff00, 0xff00, true, true);
            } else {  // 0x4360c2 (3), 0x4362bf (4): the same code
                CcCoord3d* a = node(0xa4);
                CcCoord3d* b = node(0xa8);
                cam()->RenderLine(at_pos->pos, *a, 0xff00, 0xff00, true, true);
                cam()->RenderLine(*a, *b, 0xff0000, 0xff0000, true, true);
            }
            reinterpret_cast<PhOBB*>(ob)->PhOBB::~PhOBB();  // 0x436413: called directly
        }
    }

    // 2. 0x436420..0x43657d: the engine sound
    {
        alignas(4) u32 tb[4];
        if (void* b = fn_0x4097d0(ptr<void>(rec(), vtype::kSound), at<u32>(o, vehicle::kEngineSound))) {
            fn_0x409f00(b, engine_pitch<X>(car));
            fn_0x409f70(b, position(tb));
            fn_0x409fd0(b, velocity(tb));
        } else {
            at<u32>(o, vehicle::kEngineSound) = fn_0x4093e0(ptr<void>(rec(), vtype::kSound), 1);
            if ((b = fn_0x4097d0(ptr<void>(rec(), vtype::kSound), at<u32>(o, vehicle::kEngineSound)))) {
                fn_0x409f70(b, position(tb));
                fn_0x409fd0(b, velocity(tb));
                fn_0x409f00(b, engine_pitch<X>(car));
                fn_0x409f30(b, 50.0f, 200.0f);
                fn_0x409e40(b, 1);
            }
        }
    }

    // The two buffers the sounds below are started with (the original's
    // [esp+0x38] and [esp+0x4c]): the velocity is asked first, the
    // arguments being pushed right to left.
    u32 pb[4], vb[4];

    // 3. 0x43657d..0x436616: the horn
    if (void* b = fn_0x4097d0(ptr<void>(game(), 0x1654), at<u32>(o, 0x1118))) {
        fn_0x409f70(b, position(vb));
        fn_0x409fd0(b, velocity(vb));
        at<u8>(o, 0x15b) = 0;
    } else if (at<u8>(o, 0x15b)) {
        CcCoord3d* v = velocity(vb);
        CcPosition* p = position(pb);
        at<u32>(o, 0x1118) = fn_0x409650(ptr<void>(game(), 0x1654), p, v, 10.0f, 50.0f, 1.0f, 1.0f, 0);
        at<u8>(o, 0x15b) = 0;
    }

    // 4. 0x436616..0x4366ca: the refuelling sound; started (looping) when missing,
    // then looked up again with the result unused (as the original)
    if (at<u8>(o, 0x15e)) {
        if (void* b = fn_0x4097d0(ptr<void>(game(), 0x1668), at<u32>(o, 0x110c))) {
            fn_0x409f70(b, position(vb));
            fn_0x409fd0(b, velocity(vb));
        } else {
            CcCoord3d* v = velocity(vb);
            CcPosition* p = position(pb);
            at<u32>(o, 0x110c) = fn_0x409580(ptr<void>(game(), 0x1668), p, v, 1);
            fn_0x4097d0(ptr<void>(game(), 0x1668), at<u32>(o, 0x110c));
        }
    } else if (void* b = fn_0x4097d0(ptr<void>(game(), 0x1668), at<u32>(o, 0x110c))) {
        fn_0x409e70(b, 0);
    }

    // 5. 0x4366ca..0x436800: the tyre skid (fcomp 0x43c500; and 0x4100)
    if (X(f(0x14c)) > X(0.0f)) {
        void* b = fn_0x4097d0(ptr<void>(game(), 0x166c), at<u32>(o, 0x1110));
        if (!b) {
            CcCoord3d* v = velocity(vb);
            CcPosition* p = position(pb);
            at<u32>(o, 0x1110) = fn_0x409650(ptr<void>(game(), 0x166c), p, v, 50.0f, 200.0f, 1.0f, 1.0f, 1);
            b = fn_0x4097d0(ptr<void>(game(), 0x166c), at<u32>(o, 0x1110));
        }
        if (b) {
            const X half = X(f(0x14c)) * X(0.5f);  // fst: compared unrounded below
            float vol = F(half);
            const float pitch = F((X(f(0x14c)) - X(2.0f)) * X(0.02f) + X(1.0f));  // 0x43c740, 0x43cc40, 0x43c530
            if (half > X(1.0f)) vol = 1.0f;
            fn_0x409ea0(b, vol);
            fn_0x409f00(b, pitch);
            fn_0x409f70(b, position(vb));
            fn_0x409fd0(b, velocity(vb));
        }
    } else if (void* b = fn_0x4097d0(ptr<void>(game(), 0x166c), at<u32>(o, 0x1110))) {
        fn_0x409e70(b, 0);
    }

    // 6. 0x436800..0x4369c2: a crash sound
    if (!fn_0x4088e0(ptr<void>(game(), 0x12e0), at<u32>(o, 0x1114))) {
        const int32_t r = crt::rand() - 0x3fff;
        float pitch = F(X(r) * X(1e-5f) + X(1.0f));  // 0x43c748, 0x43c530
        void* smp = nullptr;
        float vol = 0.0f;
        if (X(f(0x1134)) > X(20.0f)) {  // 0x43c6f8
            smp = ptr<void>(game(), 0x1678);
            vol = F((X(f(0x1134)) - X(15.0f)) * X(0.1f));  // 0x43c6a4, 0x43c5b0
        } else if (X(f(0x1134)) > X(7.5f)) {  // 0x43cc3c
            smp = ptr<void>(game(), 0x1674);
            vol = F((X(f(0x1134)) - X(6.0f)) * X(0.1f));  // 0x43c6d0
        }
        if (!smp) {
            if (X(f(0x1138)) > X(20000.0f)) {  // 0x43cc38
                smp = ptr<void>(game(), 0x1680);
                vol = F((X(f(0x1138)) - X(10000.0f)) * X(5e-5f));  // 0x43c520, 0x43c8fc
            } else if (X(f(0x1138)) > X(10000.0f)) {
                smp = ptr<void>(game(), 0x167c);
                vol = F((X(f(0x1138)) - X(5000.0f)) * X(1e-4f));  // 0x43cc34, 0x43ca90
            }
        }
        if (smp) {
            if (X(vol) > X(1.0f))
                vol = 1.0f;
            else if (!(X(vol) >= X(0.0f)))  // PUE1: below or NaN
                vol = 0.0f;
            if (X(pitch) > X(1.1f))  // 0x43cbe4
                pitch = 1.1f;
            else if (!(X(pitch) >= X(0.9f)))  // 0x43cc2c; PUE1: below or NaN
                pitch = 0.9f;
            u32 zero[3] = {0, 0, 0};  // [esp+0x38]: no velocity
            CcPosition* p = position(vb);
            at<u32>(o, 0x1114) = fn_0x409650(smp, p, zero, 25.0f, 50.0f, vol, pitch, 0);
        }
    }
    at<u32>(o, 0x1138) = 0;
    at<u32>(o, 0x1134) = 0;

    // 7. 0x4369c2..0x436c6a: the name tag and Thunder Race's bomb
    if (!at<u8>(game(), 0x160d)) return;
    CcCoord3d P;  // [esp+0x38]: the point over the car, then on the screen
    {
        const CcPosition* q = position(vb);
        for (unsigned i = 0; i < 12; i += 4) at<u32>(&P, i) = rd<u32>(q, i);
    }
    float depth = 1.0f;  // [esp+0x28]
    P.y = F(((X(rd<float>(rec(), 0x7c)) * X(0.5f) + X(rd<float>(rec(), 0x88))) + X(P.y)) + X(1.0f));
    if (ptr<CcCamera>(game(), 0x12dc)->ScalePoint(P, &depth)) {
        if (!(ptr<u8>(game(), vehicle::kGamePlayerCar) == static_cast<u8*>(o) && player_is_local_0x42b430(drv()))) {
            GtFont* font = ptr<GtFont>(game(), 0x1640);
            font->halign = GTFONTALIGN_CENTRE;  // the fields written, not Align
            font->valign = GTFONTALIGN_CENTRE;
            char* name = player_name_0x42b4f0(drv());
            ptr<GtFont>(game(), 0x1640)->PrintDepth(P.x, P.y, P.z, depth, name);
        }
        if (at<u32>(game(), 0x2a0) == 3 && at<int32_t>(drv(), 0x48) > 0) {
            if (GtTexture* bomb = ptr<GtTextureReference>(game(), 0x11e4)->GetTexture()) {
                float scale = 1.0f;  // [esp+0x2c]
                const X n = X(at<int32_t>(drv(), 0x58));
                if (!(X(1e-5f) * n >= X(5.0f)))  // 0x43c748, 0x43c568; PUE1: test ah, 1: below or NaN
                    scale = F(absx(Fp::sin(n * X(5e-5f))) + X(1.0f));  // 0x43c8fc
                const int32_t w = bomb->GetOriginalWidth(0);
                const float W = F(X(w) * X(scale));
                const int32_t h = bomb->GetOriginalHeight(0);
                float alpha = 1.0f;  // [esp+0x18]
                const float H = F(X(h) * X(scale));
                if (X(P.z) > X(25.0f)) {  // 0x43c558; and 0x4100
                    const X a = (X(100.0f) - (X(P.z) - X(25.0f))) * X(0.01f);  // 0x43c6f4, 0x43c504
                    alpha = F(a);
                    if (!(a >= X(0.0f))) alpha = 0.0f;  // PUE1: below or NaN
                }
                device(o)->EnableBlitDepth(P.z, depth);
                const u32 c = white<X>(X(alpha) * X(255.0f));  // 0x43c554
                if (fpu::eq_or_unordered(X(scale), X(1.0f))) {  // fcomp 0x43c530; PUE1: test ah, 0x40: equal or NaN
                    const float y = F(X(P.y) - (X(H) + X(10.0f)));  // 0x43c544
                    const float x = F(X(P.x) - X(W) * X(0.5f));
                    device(o)->Blit(bomb, x, y, colour(c), false);
                } else {
                    const float y = F(X(P.y) - (X(H) + X(10.0f)));
                    const float x = F(X(P.x) - X(W) * X(0.5f));
                    device(o)->BlitStretch(bomb, x, y, W, H, colour(c), false);
                }
                device(o)->DisableBlitDepth();
            }
        }
    }

    // 8. 0x436c6a..0x437930: the camera's car only; Delivery Express: its
    // packages' icons
    if (ptr<u8>(game(), vehicle::kGamePlayerCar) != static_cast<u8*>(o)) return;
    float x = 0.0f;  // [esp+0x1c]: the row's next slot, then the gauges' left
    if (at<u32>(game(), 0x2a0) == 1) {
        const bool small = small_layout(o);  // [esp+0x17]
        auto since_pickup = [](u8* p) { return package_since_pickup_0x42a320<X>(p); };
        auto since_delivery = [](u8* p) { return package_since_delivery_0x42a350<X>(p); };
        auto icon_of = [](u8* p, unsigned off) { return ptr<GtTextureReference>(ptr<u8>(p, 0x114), off)->GetTexture(); };
        auto points = [&] { return ptr<GtTextureReference>(town(), 0x16c)->GetTexture(); };
        // 0x436c85..0x436dcf: the row's width: a slot (32 / 70) for each
        // package not a pickup target, picked up 2 s ago or more and delivered
        // at most 0.5 s ago, growing over 2..2.5 s and shrinking over the
        // delivery's 0.5 s; 2 between slots
        int32_t n = 0;
        for (u8* p = nullptr; (p = next_package(o, p));) {
            if (at<u8>(ptr<u8>(p, 0x114), 0x11)) continue;
            if (!(since_pickup(p) >= X(2.0f))) continue;  // 0x43c740; PUE1: test ah, 1: below or NaN
            if (since_delivery(p) > X(0.5f)) continue;  // 0x43c50c; and 0x4100; je
            if (!(since_pickup(p) >= X(2.5f))) {  // 0x43ca98; PUE1: below or NaN
                const float k = small ? 32.0f : 70.0f;
                ++n;
                const X d = (since_pickup(p) - X(2.0f)) * X(k);
                x = F((d + d) + X(x));
            } else if (since_delivery(p) > X(0.0f)) {
                const float k = small ? 32.0f : 70.0f;
                ++n;
                const X d = (X(0.5f) - since_delivery(p)) * X(k);
                x = F((d + d) + X(x));
            } else {
                ++n;
                x = F(X(x) + X(small ? 32.0f : 70.0f));  // 0x43c534, 0x43cbe8
            }
        }
        if (n) {
            const X m = X(n - 1);
            x = F((m + m) + X(x));
        }
        GtDevice* d = device(o);
        x = F(X(d->screen_w) * X(0.5f) - X(x) * X(0.5f));
        const float y = F(X(d->screen_h) - X(small ? 34.0f : 72.0f));  // 0x43c540, 0x43cc28 ([esp+0x2c])

        // 0x436e14..0x43792b: each package (no filter), by its times
        for (u8* p = nullptr; (p = next_package(o, p));) {
            if (since_delivery(p) > X(1.5f)) {  // 0x43cb2c: delivered, fading at the centre
                GtTexture* icon = icon_of(p, 0x24);
                if (!icon) continue;
                const X e = since_delivery(p) - X(1.5f);
                const float sc = F(X(1.0f) - (e + e));
                const int32_t w = icon->GetOriginalWidth(0);
                const float W = F(X(w) * X(sc));
                const int32_t h = icon->GetOriginalHeight(0);
                const float H = F(X(h) * X(sc));
                const u32 c = white<X>(X(sc) * X(255.0f));
                GtDevice* dv = device(o);
                const float by = F(X(dv->screen_h) * X(0.5f) - X(H) * X(0.5f));
                const float bx = F(X(dv->screen_w) * X(0.5f) - X(W) * X(0.5f));
                dv->BlitStretch(icon, bx, by, W, H, colour(c), false);
            } else if (since_delivery(p) > X(0.5f)) {  // delivered: at the centre
                GtTexture* icon = icon_of(p, 0x24);
                if (!icon) continue;
                const float cx = F(X(device(o)->screen_w) * X(0.5f));
                const int32_t w = icon->GetOriginalWidth(0);
                const float bx = F(X(cx) - X(w) * X(0.5f));
                const float cy = F(X(device(o)->screen_h) * X(0.5f));
                const int32_t h = icon->GetOriginalHeight(0);
                const float by = F(X(cy) - X(h) * X(0.5f));
                device(o)->Blit(icon, bx, by, false);
            } else if (since_delivery(p) > X(0.0f)) {  // being delivered: its slot to the centre
                const X dd = since_delivery(p);
                const float t = F(dd + dd);  // [esp+0x28]
                if (!small) {
                    if (GtTexture* pts = points()) {
                        const u32 c = white<X>((X(1.0f) - X(t)) * X(255.0f));
                        device(o)->Blit(pts, F(X(x) + X(1.0f)), F(X(y) + X(1.0f)), 5.0f, 52.0f, 75.0f, 122.0f, colour(c), false);
                    }
                }
                GtTexture* icon = icon_of(p, 0x24);
                if (!icon) continue;
                const float K = small ? 32.0f : 64.0f;
                const float kk = F(X(K) / X(larger_side(icon)));
                const float K2 = small ? 32.0f : 64.0f;
                const float Wf = F(X(icon->GetOriginalWidth(0)));
                const int32_t w2 = icon->GetOriginalWidth(0);
                const float K3 = small ? 32.0f : 64.0f;
                const float A = F((X(Wf) - X(w2) * X(kk)) * X(t) + X(K2));
                const float Hf = F(X(icon->GetOriginalHeight(0)));
                const int32_t h2 = icon->GetOriginalHeight(0);
                const float B = F((X(Hf) - X(h2) * X(kk)) * X(t) + X(K3));
                const X cx = X(small ? 17.0f : 36.0f) + X(x);  // 0x43c938, 0x43cc24
                const X cy = X(small ? 17.0f : 36.0f) + X(y);
                GtDevice* dv = device(o);
                const float sw2 = F(X(dv->screen_w) * X(0.5f));
                const float sh2 = F(X(dv->screen_h) * X(0.5f));
                const float qx0 = F((X(sw2) - cx) * X(t));
                const float qx = F(X(qx0) + cx);
                const X v = (X(sh2) - cy) * X(t) + cy;
                const float by = F(v - X(B) * X(0.5f));
                const float bx = F(X(qx) - X(A) * X(0.5f));
                dv->BlitStretch(icon, bx, by, A, B, false);
                // the slot's advance: here 70 in the small layout and 32 in
                // the normal one, the other way round from everywhere else
                // (the original's test is inverted: je instead of jne)
                x = F((X(t) * X(small ? 70.0f : 32.0f) + X(x)) + X(2.0f));  // 0x43cbe8, 0x43c534, 0x43c740
            } else if (since_pickup(p) > X(2.5f)) {  // 0x43ca98: in its slot
                if (!small) {
                    if (GtTexture* pts = points())
                        device(o)->Blit(pts, F(X(x) + X(1.0f)), F(X(y) + X(1.0f)), 5.0f, 52.0f, 75.0f, 122.0f, false);
                }
                if (GtTexture* sm = icon_of(p, 0x20)) {
                    if (!small) {
                        device(o)->Blit(sm, F(X(x) + X(5.0f)), F(X(y) + X(5.0f)), false);  // 0x43c568
                        x = F(X(x) + X(72.0f));  // 0x43cc28
                        continue;
                    }
                    device(o)->BlitStretch(sm, F(X(x) + X(1.0f)), F(X(y) + X(1.0f)), 32.0f, 32.0f, false);
                }
                x = F(X(x) + X(small ? 34.0f : 72.0f));  // 0x43c540, 0x43cc28
            } else if (since_pickup(p) > X(2.0f)) {  // 0x43c740: going to its slot
                const X e = since_pickup(p) - X(2.0f);
                const float t = F(e + e);  // [esp+0x28]
                if (at<u8>(ptr<u8>(p, 0x114), 0x11)) {  // a pickup target: fading at the centre
                    GtTexture* icon = icon_of(p, 0x24);
                    if (!icon) continue;
                    const float sc = F(X(1.0f) - X(t));
                    const int32_t w = icon->GetOriginalWidth(0);
                    const float W = F(X(w) * X(sc));
                    const int32_t h = icon->GetOriginalHeight(0);
                    const float H = F(X(h) * X(sc));
                    const u32 c = white<X>(X(sc) * X(255.0f));
                    GtDevice* dv = device(o);
                    const float by = F(X(dv->screen_h) * X(0.5f) - X(H) * X(0.5f));
                    const float bx = F(X(dv->screen_w) * X(0.5f) - X(W) * X(0.5f));
                    dv->BlitStretch(icon, bx, by, W, H, colour(c), false);
                    continue;
                }
                if (!small) {
                    if (GtTexture* pts = points()) {
                        const u32 c = white<X>(X(t) * X(255.0f));
                        device(o)->Blit(pts, F(X(x) + X(1.0f)), F(X(y) + X(1.0f)), 5.0f, 52.0f, 75.0f, 122.0f, colour(c), false);
                    }
                }
                GtTexture* icon = icon_of(p, 0x24);
                if (!icon) continue;
                const float K = small ? 32.0f : 64.0f;
                const float kk = F(X(K) / X(larger_side(icon)));
                const float K2 = small ? 32.0f : 64.0f;
                const float sc = F(X(1.0f) - X(t));
                const float Wf = F(X(icon->GetOriginalWidth(0)));
                const int32_t w2 = icon->GetOriginalWidth(0);
                const float K3 = small ? 32.0f : 64.0f;
                const float A = F((X(Wf) - X(w2) * X(kk)) * X(sc) + X(K2));
                const float Hf = F(X(icon->GetOriginalHeight(0)));
                const int32_t h2 = icon->GetOriginalHeight(0);
                GtDevice* dv = device(o);
                const float B = F((X(Hf) - X(h2) * X(kk)) * X(sc) + X(K3));
                const float sw2 = F(X(dv->screen_w) * X(0.5f));
                const float sh2 = F(X(dv->screen_h) * X(0.5f));
                const float cx = F(X(small ? 17.0f : 36.0f) + X(x));
                const float cy = F(X(small ? 17.0f : 36.0f) + X(y));
                const float qx = F((X(cx) - X(sw2)) * X(t));
                const X v = (X(cy) - X(sh2)) * X(t) + X(sh2);
                const float by = F(v - X(B) * X(0.5f));
                const float bx = F((X(qx) + X(sw2)) - X(A) * X(0.5f));
                dv->BlitStretch(icon, bx, by, A, B, false);
                x = F((X(t) * X(small ? 32.0f : 70.0f) + X(x)) + X(2.0f));  // 0x43c534, 0x43cbe8, 0x43c740
            } else if (since_pickup(p) > X(0.5f)) {  // picked up: at the centre
                GtTexture* icon = icon_of(p, 0x24);
                if (!icon) continue;
                const float cx = F(X(device(o)->screen_w) * X(0.5f));
                const int32_t w = icon->GetOriginalWidth(0);
                const float bx = F(X(cx) - X(w) * X(0.5f));
                const float cy = F(X(device(o)->screen_h) * X(0.5f));
                const int32_t h = icon->GetOriginalHeight(0);
                const float by = F(X(cy) - X(h) * X(0.5f));
                device(o)->Blit(icon, bx, by, false);
            } else {  // being picked up: from its map point to the centre, growing
                GtTexture* icon = icon_of(p, 0x24);
                if (!icon) continue;
                const X sp = since_pickup(p);
                const float sc = F(sp + sp);
                const int32_t w = icon->GetOriginalWidth(0);
                const float W = F(X(w) * X(sc));
                const int32_t h = icon->GetOriginalHeight(0);
                const float H = F(X(h) * X(sc));
                alignas(4) u32 kb[4];
                const float* kp = vcall<float*>(p, 6, static_cast<void*>(kb));
                float pos[3];  // [esp+0x4c]
                for (unsigned i = 0; i < 12; i += 4) at<u32>(pos, i) = rd<u32>(kp, i);
                float m[2];  // [esp+0x38]
                town_map_point_0x42eab0<X>(town(), m, pos);
                GtDevice* dv = device(o);
                const float sw2 = F(X(dv->screen_w) * X(0.5f));
                const float sh2 = F(X(dv->screen_h) * X(0.5f));
                const float qx = F((X(sw2) - X(m[0])) * X(sc));
                const X v = (X(sh2) - X(m[1])) * X(sc) + X(m[1]);
                const float by = F(v - X(H) * X(0.5f));
                const float bx = F((X(qx) + X(m[0])) - X(W) * X(0.5f));
                dv->BlitStretch(icon, bx, by, W, H, false);
            }
        }
    }

    // 9. 0x437930..0x43829d: the gauges, from the town's points texture
    GtTexture* pts = ptr<GtTextureReference>(town(), 0x16c)->GetTexture();
    if (!pts) return;
    GtFont* font = ptr<GtFont>(game(), 0x1640);
    auto scale_of = [o] { return int32_t(at<u32>(ptr<u8>(o, entity::kGame), 0x54)) >= 1 ? 1.0f : 0.5f; };
    // Each needle's batch: gouraud, no blending, no texture (the material
    // [esp+0x4c], alive until End), triangles.
    auto begin = [o](GtBatchMaterial& mat) {
        mat.gouraud = 1;
        mat.alpha = GT_ALPHA_NONE;
        mat.texture = nullptr;
        mat.unknown_c = 0;
        device(o)->Begin(&mat, 2, 3);
    };
    // 0x43794b..0x437c2d: the speedometer (rectangle +0xd0) at the bottom
    // left, the odometer, the needle (speed x 0.00625, 15.12 per unit less
    // 0.8 rad; 35 long, 3 wide at the hub)
    const float kmh = F(absx(X(f(0x148)) * X(0.00625f)));  // 0x43cc20
    const bool mode1 = at<u32>(game(), 0x2a0) == 1;          // [esp+0x17]
    {
        u8* t = town();
        const float w = at<float>(t, 0xd8), h = at<float>(t, 0xdc);
        const float y0 = F(X(device(o)->screen_h) - X(h));
        const float u0 = at<float>(t, 0xd0), v0 = at<float>(t, 0xd4);
        const float u1 = F(X(u0) + X(w));
        const float v1 = F(X(v0) + X(h));
        const float sc = scale_of();
        device(o)->Blit(pts, 0.0f, y0, u0, v0, u1, v1, false);
        const double km = double(X(f(0x1130)) * X(0.001f));  // 0x43dabc; fstp qword
        font->Printf(F(X(w) * X(0.45f)), F(X(h) * X(0.6f) + X(y0)), exe::ptr<char>(0x442638), km);  // "%04.0f"; 0x43cc18, 0x43c8f8
        GtBatchMaterial mat;
        begin(mat);
        GtVertex a, b, c;
        needle_vertex(a, kOne, k46);
        needle_vertex(b, k109, k1);
        needle_vertex(c, k109, k1);
        const X cx = X(w) * X(0.5f);
        const X cy = X(h) * X(0.5f) + X(y0);
        const X ang = X(kmh) * X(exe::ref<float>(0x43cc14)) - X(0.8f);  // 0x4171eb84, 0x43c6a0
        const X cs = Fp::trig_mul(X(sc), Fp::cos_t(ang));
        a.sx = F(cx - X(35.0f) * cs);  // 0x43dc54
        const X sn = Fp::trig_mul(X(sc), Fp::sin_t(ang));
        a.sy = F(cy - X(35.0f) * sn);
        const float hw = F(sn * X(3.0f));  // 0x43c55c
        b.sx = F(cx + X(hw));
        const X hv = cs * X(3.0f);
        b.sy = F(cy - hv);
        c.sx = F(cx - X(hw));
        c.sy = F(cy + hv);
        device(o)->DrawTriangle(&a, &b, &c);
        device(o)->End();
        x = w;
    }
    if (!mode1) return;

    // 0x437c41..0x437f7d: the average gauge (rectangle +0xe0) beside it:
    // the mean of the 1000 samples at +0x164 (summed on the x87 stack)
    // x 4.7 less from 5.5 rad, 25 long; then the rectangle +0xf0 over its
    // hub
    {
        X sum = X(0.0f);
        for (unsigned i = 0; i < 1000; ++i) sum = sum + X(at<float>(o, 0x164 + 4 * i));
        const float avg = F(sum * X(0.001f));  // 0x43dabc
        u8* t = town();
        const float w = at<float>(t, 0xe8), h = at<float>(t, 0xec);
        const float x_old = x;  // [esp+0x70]
        const float y0 = F(X(device(o)->screen_h) - X(h));
        const float u0 = at<float>(t, 0xe0), v0 = at<float>(t, 0xe4);
        const float u1 = F(X(u0) + X(w));
        const float v1 = F(X(v0) + X(h));
        const float sc = scale_of();
        device(o)->Blit(pts, x, y0, u0, v0, u1, v1, false);
        GtBatchMaterial mat;
        begin(mat);
        GtVertex a, b, c;
        needle_vertex(a, k109, k1);
        needle_vertex(b, kOne, k46);
        needle_vertex(c, kOne, k46);
        const float hw2 = F(X(w) * X(0.5f));  // [esp+0x48]
        const X cx = X(x) + X(hw2);
        const X cy = X(h) * X(0.5f) + X(y0);
        const float cyf = F(cy);  // fst [esp+0x34], read below
        const X ang = X(5.5f) - X(avg) * X(4.7f);  // 0x43cc08, 0x43cc0c
        const X cs = Fp::trig_mul(X(sc), Fp::cos_t(ang));
        a.sx = F(cx - X(25.0f) * cs);  // 0x43c558
        const X sn = Fp::trig_mul(X(sc), Fp::sin_t(ang));
        a.sy = F(cy - X(25.0f) * sn);
        const X hw = sn * X(3.0f);
        const float hwf = F(hw);  // fst [esp+0x24]
        b.sx = F(hw + cx);
        const X hv = cs * X(3.0f);
        b.sy = F(cy - hv);
        c.sx = F(cx - X(hwf));
        c.sy = F(hv + cy);
        device(o)->DrawTriangle(&a, &b, &c);
        device(o)->End();
        x = F(X(x) + X(w));
        const float f0 = at<float>(t, 0xf0), f4 = at<float>(t, 0xf4), f8 = at<float>(t, 0xf8), fc = at<float>(t, 0xfc);
        const float hv1 = F(X(f4) + X(fc));
        const float hu1 = F(X(f0) + X(f8));
        const float hy = F(X(cyf) - X(fc) * X(0.5f));
        const float hx = F((X(hw2) + X(x_old)) - X(f8) * X(0.75f));  // 0x43cc04
        device(o)->Blit(pts, hx, hy, f0, f4, hu1, hv1, false);
    }
    if (!mode1) return;  // tested again, as the original

    // 0x437f89..0x43829d: the fuel gauge (rectangle +0x100): below 10 the
    // record's icon (+0x34) blinks with the game time's (car +0x4c) whole
    // seconds, a beep (game +0x1674) as it appears (+0x15f); the needle
    // fuel / 100 x 2.9 less from 4.8 rad, 25 long
    {
        const float fr = F(X(f(0x1128)) * X(0.01f));  // 0x43c504
        u8* t = town();
        const float w = at<float>(t, 0x108), h = at<float>(t, 0x10c);
        const float y0 = F(X(device(o)->screen_h) - X(h));
        const float u0 = at<float>(t, 0x100), v0 = at<float>(t, 0x104);
        const float u1 = F(X(u0) + X(w));
        const float v1 = F(X(v0) + X(h));
        const float sc = scale_of();
        device(o)->Blit(pts, x, y0, u0, v0, u1, v1, false);
        GtTexture* warn = ptr<GtTextureReference>(rec(), 0x34)->GetTexture();
        if (!(X(f(0x1128)) >= X(10.0f)) &&  /* PUE1: below or NaN */ (msg_detail::ftol<X>(X(at<float>(o, 0x4c))) & 1) && warn) {  // 0x43c544
            if (!at<u8>(o, 0x15f)) fn_0x409410(ptr<void>(game(), 0x1664), 0, 0);
            const float wy = F(X(device(o)->screen_h) - X(17.0f));  // 0x43c938
            const float wx = F(X(x) + X(25.0f));                    // 0x43c558
            device(o)->Blit(warn, wx, wy, false);
            at<u8>(o, 0x15f) = 1;
        } else {
            at<u8>(o, 0x15f) = 0;
        }
        GtBatchMaterial mat;
        begin(mat);
        GtVertex a, b, c;
        needle_vertex(a, kOne, k46);
        needle_vertex(b, k109, k1);
        needle_vertex(c, k109, k1);
        const X cx = X(w) * X(0.5f) + X(x);
        const X cy = X(h) * X(0.5f) + X(y0);
        const X ang = X(4.8f) - X(fr) * X(2.9f);  // 0x43cbfc, 0x43cc00
        const X cs = Fp::trig_mul(X(sc), Fp::cos_t(ang));
        a.sx = F(cx - X(25.0f) * cs);
        const X sn = Fp::trig_mul(X(sc), Fp::sin_t(ang));
        a.sy = F(cy - X(25.0f) * sn);
        const X hw = sn * X(3.0f);
        const float hwf = F(hw);
        b.sx = F(hw + cx);
        const X hv = cs * X(3.0f);
        b.sy = F(cy - hv);
        c.sx = F(cx - X(hwf));
        c.sy = F(hv + cy);
        device(o)->DrawTriangle(&a, &b, &c);
        device(o)->End();
    }
}
}  // namespace pux::pue1::game
