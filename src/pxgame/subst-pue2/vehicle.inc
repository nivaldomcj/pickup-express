// PUE2's substitutes of this area: PT-BR's src/pxgame/subst/vehicle.inc
// by tools/re/pue1_subst.py --release pue2, with PUE2's addresses and only the
// functions ported for PUE2; 36 of PT-BR's 36.
// The vehicle (src/game/vehicle.h over src/vehicle): the substitutes, with
// the originals' conventions (thiscall; the x87 values in long double). With
// these the car's whole update, collisions, wheels, construction and slots
// run as ours inside the original game.
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/vehicle.h"
namespace {

using X87 = long double;
namespace pv = pux::pue2::vehicle;

// GameEnv<X87> around a car of the game, for the functions the slots do not cover.
struct VehicleIn {
    pv::Car& car;
    GameEnv<X87> env;
    explicit VehicleIn(void* o) : car(*static_cast<pv::Car*>(o)), env(car) {}
};

void* PUX_THISCALL s_0x4317c0(void* o, void* type, Game* g, u32 id, const Spawn* sp) { return vehicle_ctor_0x4317c0<X87>(o, type, g, id, sp); }
void* PUX_THISCALL s_0x4321a0(void* o, u32 flags) { return vehicle_vdelete_0x4321a0(o, flags); }
void PUX_THISCALL s_0x4321c0(void* o) { vehicle_dtor_0x4321c0(o); }
void PUX_THISCALL s_0x436cf0(void* o, void* msg) { vehicle_message_0x436cf0<X87>(o, msg); }
void PUX_THISCALL s_0x432340(void* o, const void* msg) { vehicle_apply_state_0x432340<X87>(o, msg); }
void PUX_THISCALL s_0x433d00(void* o) { vehicle_update_0x433d00<X87>(o); }
void PUX_THISCALL s_0x433020(void* o) { vehicle_visual_0x433020<X87>(o); }
void PUX_THISCALL s_0x434920(void* o) { vehicle_frame_0x434920<X87>(o); }
void PUX_THISCALL s_0x432e70(void* o, const Spawn* sp) { vehicle_spawn_0x432e70<X87>(o, sp); }
CcPosition* PUX_THISCALL s_0x4328f0(void* o, CcPosition* out) { return vehicle_position_0x4328f0<X87>(o, out); }
CcMatrixRot* PUX_THISCALL s_0x432140(void* o, CcMatrixRot* out) { return vehicle_rotation_0x432140(o, out); }
PhOBB* PUX_THISCALL s_0x4329f0(void* o, PhOBB* out) { return vehicle_obb_0x4329f0<X87>(o, out); }
PhSphere* PUX_THISCALL s_0x432ce0(void* o, PhSphere* out) { return vehicle_sphere_0x432ce0<X87>(o, out); }
CcCoord3d* PUX_THISCALL s_0x432170(void* o, CcCoord3d* out) { return vehicle_velocity_0x432170(o, out); }
void PUX_THISCALL s_0x437370(void* o, PhCollidedPolyList* polys) { vehicle_contact_0x437370<X87>(o, polys); }
void PUX_THISCALL s_0x437830(void* o, void* other) { vehicle_on_collide_0x437830<X87>(o, other); }
void PUX_THISCALL s_0x436db0(void* o, const CcCoord3d* v) { vehicle_move_0x436db0<X87>(o, v); }
void PUX_THISCALL s_0x436e50(void* o, CcCoord3d* p, CcCoord3d* j) { vehicle_impulse_0x436e50<X87>(o, p, j); }
PhOBB* PUX_THISCALL s_0x432bd0(void* o, PhOBB* out) { return vehicle_mass_obb_0x432bd0(o, out); }
// 0x436eb0 (collisions) and 0x437b10 (wheels; its bool result is ignored by
// its one caller, 0x437370), called directly by the update and the contact.
void PUX_THISCALL s_0x436eb0(void* o) {
    VehicleIn v(o);
    pv::vehicle_collide<X87>(v.car, v.env);
}
void PUX_THISCALL s_0x437b10(void* o, PhCollidedPolyList* polys) {
    VehicleIn v(o);
    pv::vehicle_wheels<X87>(v.car, v.env, polys);
}
bool PUX_THISCALL s_0x4328d0(void* o) { return vehicle_is_player_0x4328d0(o); }
int32_t PUX_THISCALL s_0x436d70(void* o) { return vehicle_package_count_0x436d70(o); }
void* PUX_THISCALL s_0x436d90(void* o, void* prev) { return vehicle_next_package_0x436d90(o, prev); }
void* PUX_THISCALL s_0x439b10(void* o, void* prev) { return vehicle_next_wheel_0x439b10(o, prev); }
int32_t PUX_THISCALL s_0x433c20(const float* c) { return colour_pack_0x433c20<X87>(c); }
void PUX_THISCALL s_0x4325b0(void* o, float v) { vehicle_set_throttle_0x4325b0(o, v); }
void PUX_THISCALL s_0x432600(void* o, float v) { vehicle_set_brake_0x432600(o, v); }
void PUX_THISCALL s_0x432650(void* o, float v) { vehicle_set_left_0x432650(o, v); }
void PUX_THISCALL s_0x4326a0(void* o, float v) { vehicle_set_right_0x4326a0(o, v); }
void PUX_THISCALL s_0x4326f0(void* o, float v) { vehicle_set_steer_0x4326f0(o, v); }
void PUX_THISCALL s_0x432740(void* o, float v) { vehicle_set_axis_0x432740(o, v); }
void PUX_THISCALL s_0x432790(void* o) { vehicle_clear_controls_0x432790(o); }
void PUX_THISCALL s_0x4327c0(void* o, float v) { vehicle_set_zoom_in_0x4327c0(o, v); }
void PUX_THISCALL s_0x432810(void* o, float v) { vehicle_set_zoom_out_0x432810(o, v); }
void PUX_THISCALL s_0x432860(void* o, u32 on) { vehicle_horn_0x432860(o, (on & 0xff) != 0); }  // a byte argument

#define VEH(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_vehicle[] = {
    VEH(0x4317c0, "Vehicle ctor"),
    VEH(0x4321a0, "Vehicle vdelete"),
    VEH(0x4321c0, "Vehicle dtor"),
    VEH(0x436cf0, "Vehicle message"),
    VEH(0x432340, "Vehicle network state"),
    VEH(0x433d00, "Vehicle update"),
    VEH(0x433020, "Vehicle visual"),
    VEH(0x434920, "Vehicle frame pass"),
    VEH(0x432e70, "Vehicle spawn"),
    VEH(0x4328f0, "Vehicle position"),
    VEH(0x432140, "Vehicle rotation"),
    VEH(0x4329f0, "Vehicle OBB"),
    VEH(0x432ce0, "Vehicle sphere"),
    VEH(0x432170, "Vehicle velocity"),
    VEH(0x437370, "Vehicle world contact"),
    VEH(0x437830, "Vehicle on collide"),
    VEH(0x436db0, "Vehicle move"),
    VEH(0x436e50, "Vehicle impulse"),
    VEH(0x432bd0, "Vehicle mass OBB"),
    VEH(0x436eb0, "Vehicle collisions"),
    VEH(0x437b10, "Vehicle wheels"),
    VEH(0x4328d0, "Vehicle is the camera's"),
    VEH(0x436d70, "Vehicle package count"),
    VEH(0x436d90, "Vehicle next package"),
    VEH(0x439b10, "Vehicle next wheel"),
    VEH(0x433c20, "colour pack"),
    VEH(0x4325b0, "Vehicle throttle"),
    VEH(0x432600, "Vehicle brake"),
    VEH(0x432650, "Vehicle left"),
    VEH(0x4326a0, "Vehicle right"),
    VEH(0x4326f0, "Vehicle analog steering"),
    VEH(0x432740, "Vehicle axis"),
    VEH(0x432790, "Vehicle clear controls"),
    VEH(0x4327c0, "Vehicle zoom in"),
    VEH(0x432810, "Vehicle zoom out"),
    VEH(0x432860, "Vehicle horn"),
};
#undef VEH
