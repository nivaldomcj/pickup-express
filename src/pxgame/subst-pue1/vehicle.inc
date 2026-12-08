// PUE1's substitutes of this area (ROADMAP 10.4.5): PT-BR's src/pxgame/subst/vehicle.inc
// by tools/re/pue1_subst.py, with PUE1's addresses and only the functions
// ported for PUE1 (docs/port/pue1.md); 36 of PT-BR's 36.
// The vehicle (src/game/vehicle.h over src/vehicle): the substitutes, with
// the originals' conventions (thiscall; the x87 values in long double). With
// these the car's whole update, collisions, wheels, construction and slots
// run as ours inside the original game.
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/vehicle.h"
namespace {

using X87 = long double;
namespace pv = pux::pue1::vehicle;

// GameEnv<X87> around a car of the game, for the functions the slots do not cover.
struct VehicleIn {
    pv::Car& car;
    GameEnv<X87> env;
    explicit VehicleIn(void* o) : car(*static_cast<pv::Car*>(o)), env(car) {}
};

void* PUX_THISCALL s_0x431900(void* o, void* type, Game* g, u32 id, const Spawn* sp) { return vehicle_ctor_0x431900<X87>(o, type, g, id, sp); }
void* PUX_THISCALL s_0x432300(void* o, u32 flags) { return vehicle_vdelete_0x432300(o, flags); }
void PUX_THISCALL s_0x432320(void* o) { vehicle_dtor_0x432320(o); }
void PUX_THISCALL s_0x436ff0(void* o, void* msg) { vehicle_message_0x436ff0<X87>(o, msg); }
void PUX_THISCALL s_0x4324a0(void* o, const void* msg) { vehicle_apply_state_0x4324a0<X87>(o, msg); }
void PUX_THISCALL s_0x433f20(void* o) { vehicle_update_0x433f20<X87>(o); }
void PUX_THISCALL s_0x4331d0(void* o) { vehicle_visual_0x4331d0<X87>(o); }
void PUX_THISCALL s_0x434b40(void* o) { vehicle_frame_0x434b40<X87>(o); }
void PUX_THISCALL s_0x433020(void* o, const Spawn* sp) { vehicle_spawn_0x433020<X87>(o, sp); }
CcPosition* PUX_THISCALL s_0x432a50(void* o, CcPosition* out) { return vehicle_position_0x432a50<X87>(o, out); }
CcMatrixRot* PUX_THISCALL s_0x4322a0(void* o, CcMatrixRot* out) { return vehicle_rotation_0x4322a0(o, out); }
PhOBB* PUX_THISCALL s_0x432b60(void* o, PhOBB* out) { return vehicle_obb_0x432b60<X87>(o, out); }
PhSphere* PUX_THISCALL s_0x432e90(void* o, PhSphere* out) { return vehicle_sphere_0x432e90<X87>(o, out); }
CcCoord3d* PUX_THISCALL s_0x4322d0(void* o, CcCoord3d* out) { return vehicle_velocity_0x4322d0(o, out); }
void PUX_THISCALL s_0x437670(void* o, PhCollidedPolyList* polys) { vehicle_contact_0x437670<X87>(o, polys); }
void PUX_THISCALL s_0x437b40(void* o, void* other) { vehicle_on_collide_0x437b40<X87>(o, other); }
void PUX_THISCALL s_0x4370b0(void* o, const CcCoord3d* v) { vehicle_move_0x4370b0<X87>(o, v); }
void PUX_THISCALL s_0x437150(void* o, CcCoord3d* p, CcCoord3d* j) { vehicle_impulse_0x437150<X87>(o, p, j); }
PhOBB* PUX_THISCALL s_0x432d70(void* o, PhOBB* out) { return vehicle_mass_obb_0x432d70(o, out); }
// 0x4371b0 (collisions) and 0x437e20 (wheels; its bool result is ignored by
// its one caller, 0x437670), called directly by the update and the contact.
void PUX_THISCALL s_0x4371b0(void* o) {
    VehicleIn v(o);
    pv::vehicle_collide<X87>(v.car, v.env);
}
void PUX_THISCALL s_0x437e20(void* o, PhCollidedPolyList* polys) {
    VehicleIn v(o);
    pv::vehicle_wheels<X87>(v.car, v.env, polys);
}
bool PUX_THISCALL s_0x432a30(void* o) { return vehicle_is_player_0x432a30(o); }
int32_t PUX_THISCALL s_0x437070(void* o) { return vehicle_package_count_0x437070(o); }
void* PUX_THISCALL s_0x437090(void* o, void* prev) { return vehicle_next_package_0x437090(o, prev); }
void* PUX_THISCALL s_0x43a080(void* o, void* prev) { return vehicle_next_wheel_0x43a080(o, prev); }
int32_t PUX_THISCALL s_0x433e00(const float* c) { return colour_pack_0x433e00<X87>(c); }
void PUX_THISCALL s_0x432710(void* o, float v) { vehicle_set_throttle_0x432710(o, v); }
void PUX_THISCALL s_0x432760(void* o, float v) { vehicle_set_brake_0x432760(o, v); }
void PUX_THISCALL s_0x4327b0(void* o, float v) { vehicle_set_left_0x4327b0(o, v); }
void PUX_THISCALL s_0x432800(void* o, float v) { vehicle_set_right_0x432800(o, v); }
void PUX_THISCALL s_0x432850(void* o, float v) { vehicle_set_steer_0x432850(o, v); }
void PUX_THISCALL s_0x4328a0(void* o, float v) { vehicle_set_axis_0x4328a0(o, v); }
void PUX_THISCALL s_0x4328f0(void* o) { vehicle_clear_controls_0x4328f0(o); }
void PUX_THISCALL s_0x432920(void* o, float v) { vehicle_set_zoom_in_0x432920(o, v); }
void PUX_THISCALL s_0x432970(void* o, float v) { vehicle_set_zoom_out_0x432970(o, v); }
void PUX_THISCALL s_0x4329c0(void* o, u32 on) { vehicle_horn_0x4329c0(o, (on & 0xff) != 0); }  // a byte argument

#define VEH(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_vehicle[] = {
    VEH(0x431900, "Vehicle ctor"),
    VEH(0x432300, "Vehicle vdelete"),
    VEH(0x432320, "Vehicle dtor"),
    VEH(0x436ff0, "Vehicle message"),
    VEH(0x4324a0, "Vehicle network state"),
    VEH(0x433f20, "Vehicle update"),
    VEH(0x4331d0, "Vehicle visual"),
    VEH(0x434b40, "Vehicle frame pass"),
    VEH(0x433020, "Vehicle spawn"),
    VEH(0x432a50, "Vehicle position"),
    VEH(0x4322a0, "Vehicle rotation"),
    VEH(0x432b60, "Vehicle OBB"),
    VEH(0x432e90, "Vehicle sphere"),
    VEH(0x4322d0, "Vehicle velocity"),
    VEH(0x437670, "Vehicle world contact"),
    VEH(0x437b40, "Vehicle on collide"),
    VEH(0x4370b0, "Vehicle move"),
    VEH(0x437150, "Vehicle impulse"),
    VEH(0x432d70, "Vehicle mass OBB"),
    VEH(0x4371b0, "Vehicle collisions"),
    VEH(0x437e20, "Vehicle wheels"),
    VEH(0x432a30, "Vehicle is the camera's"),
    VEH(0x437070, "Vehicle package count"),
    VEH(0x437090, "Vehicle next package"),
    VEH(0x43a080, "Vehicle next wheel"),
    VEH(0x433e00, "colour pack"),
    VEH(0x432710, "Vehicle throttle"),
    VEH(0x432760, "Vehicle brake"),
    VEH(0x4327b0, "Vehicle left"),
    VEH(0x432800, "Vehicle right"),
    VEH(0x432850, "Vehicle analog steering"),
    VEH(0x4328a0, "Vehicle axis"),
    VEH(0x4328f0, "Vehicle clear controls"),
    VEH(0x432920, "Vehicle zoom in"),
    VEH(0x432970, "Vehicle zoom out"),
    VEH(0x4329c0, "Vehicle horn"),
};
#undef VEH
