// Neutral defaults for every Env member the vehicle code calls (the contracts
// at the top of update.h, collide.h and wheels.h). An environment derives from
// it and overrides what it supplies: the templates call the members on the
// derived type, so its own members hide these.
#pragma once

#include "vehicle/vehicle_impl.h"

namespace pux::pue2::vehicle {

struct EnvBase {
    float zoom = 20;  // game +0x12b0

    // shared
    void restart(Car&, float) {}  // 0x42b4d0(driver, mode)

    // update.h
    int update_game_mode() { return 1; }
    float& update_camera_zoom() { return zoom; }
    int update_gear_count() { return 2; }                         // 0x4427fc
    float update_gear_ratio(int i) { return i ? 1.0f : 0.5f; }    // 0x4427f4
    template <class X>
    void update_wheel_node(Car&, Wheel&, X, bool, float) {}
    void* update_next_pump(Car&, void*) { return nullptr; }
    bool update_pump_position(void*, CcPosition&) { return false; }
    float update_fuel_price(Car&) { return 1; }
    void update_money_message(Car&) {}
    void update_camera(Car&) {}

    // collide.h: no other bodies by default
    template <class Fn>
    void collide_bodies(Car&, Fn) {}
    void collide_body_sphere(const Body&, PhSphere&) {}
    void collide_body_on_collide(const Body&, Car&) {}
    void collide_ai_hit_car(Car&, Car&) {}
    void collide_ai_hit_wall(Car&, PhCollidedPoly*) {}
    bool collide_can_collect(Car&) { return false; }
    bool collide_package_special(void*) { return false; }
    void collide_ai_replan(Car&) {}
    void collide_collect_package(void*, Car&) {}
    bool collide_is_local_player(Car&) { return false; }
    void collide_sound(Car&, const CcPosition*) {}
    void collide_pickup_messages(Car&, void*) {}
    void collide_ai_replan_all(Car&) {}
    bool collide_boost_available(void*) { return false; }
    void collide_take_boost(void*) {}
    void collide_bump(Car&, const Body&) {}

    // wheels.h
    void wheels_suspension(Car&, Wheel&, float) {}
    void wheels_skid(Car&, Wheel&, float) {}
    void wheels_skid_end(Car&, Wheel&) {}
};

}  // namespace pux::pue2::vehicle
