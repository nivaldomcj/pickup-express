// The vehicle (src/game/vehicle.h over src/vehicle): the substitutes, with
// the originals' conventions (thiscall; the x87 values in long double). With
// these the car's whole update, collisions, wheels, construction and slots
// run as ours inside the original game.
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/vehicle.h"
namespace {

using X87 = long double;
namespace pv = pux::vehicle;

// GameEnv<X87> around a car of the game, for the functions the slots do not cover.
struct VehicleIn {
    pv::Car& car;
    GameEnv<X87> env;
    explicit VehicleIn(void* o) : car(*static_cast<pv::Car*>(o)), env(car) {}
};

void* PUX_THISCALL s_0x432d10(void* o, void* type, Game* g, u32 id, const Spawn* sp) { return vehicle_ctor_0x432d10<X87>(o, type, g, id, sp); }
void* PUX_THISCALL s_0x4336f0(void* o, u32 flags) { return vehicle_vdelete_0x4336f0(o, flags); }
void PUX_THISCALL s_0x433710(void* o) { vehicle_dtor_0x433710(o); }
void PUX_THISCALL s_0x4382c0(void* o, void* msg) { vehicle_message_0x4382c0<X87>(o, msg); }
void PUX_THISCALL s_0x433890(void* o, const void* msg) { vehicle_apply_state_0x433890<X87>(o, msg); }
void PUX_THISCALL s_0x435250(void* o) { vehicle_update_0x435250<X87>(o); }
void PUX_THISCALL s_0x434570(void* o) { vehicle_visual_0x434570<X87>(o); }
void PUX_THISCALL s_0x435ee0(void* o) { vehicle_frame_0x435ee0<X87>(o); }
void PUX_THISCALL s_0x4343c0(void* o, const Spawn* sp) { vehicle_spawn_0x4343c0<X87>(o, sp); }
CcPosition* PUX_THISCALL s_0x433e40(void* o, CcPosition* out) { return vehicle_position_0x433e40<X87>(o, out); }
CcMatrixRot* PUX_THISCALL s_0x433690(void* o, CcMatrixRot* out) { return vehicle_rotation_0x433690(o, out); }
PhOBB* PUX_THISCALL s_0x433f40(void* o, PhOBB* out) { return vehicle_obb_0x433f40<X87>(o, out); }
PhSphere* PUX_THISCALL s_0x434230(void* o, PhSphere* out) { return vehicle_sphere_0x434230<X87>(o, out); }
CcCoord3d* PUX_THISCALL s_0x4336c0(void* o, CcCoord3d* out) { return vehicle_velocity_0x4336c0(o, out); }
void PUX_THISCALL s_0x438940(void* o, PhCollidedPolyList* polys) { vehicle_contact_0x438940<X87>(o, polys); }
void PUX_THISCALL s_0x438e10(void* o, void* other) { vehicle_on_collide_0x438e10<X87>(o, other); }
void PUX_THISCALL s_0x438380(void* o, const CcCoord3d* v) { vehicle_move_0x438380<X87>(o, v); }
void PUX_THISCALL s_0x438420(void* o, CcCoord3d* p, CcCoord3d* j) { vehicle_impulse_0x438420<X87>(o, p, j); }
PhOBB* PUX_THISCALL s_0x434120(void* o, PhOBB* out) { return vehicle_mass_obb_0x434120(o, out); }
// 0x438480 (collisions) and 0x4390f0 (wheels; its bool result is ignored by
// its one caller, 0x438940), called directly by the update and the contact.
void PUX_THISCALL s_0x438480(void* o) {
    VehicleIn v(o);
    pv::vehicle_collide<X87>(v.car, v.env);
}
void PUX_THISCALL s_0x4390f0(void* o, PhCollidedPolyList* polys) {
    VehicleIn v(o);
    pv::vehicle_wheels<X87>(v.car, v.env, polys);
}
bool PUX_THISCALL s_0x433e20(void* o) { return vehicle_is_player_0x433e20(o); }
int32_t PUX_THISCALL s_0x438340(void* o) { return vehicle_package_count_0x438340(o); }
void* PUX_THISCALL s_0x438360(void* o, void* prev) { return vehicle_next_package_0x438360(o, prev); }
void* PUX_THISCALL s_0x43b0f0(void* o, void* prev) { return vehicle_next_wheel_0x43b0f0(o, prev); }
int32_t PUX_THISCALL s_0x435170(const float* c) { return colour_pack_0x435170<X87>(c); }
void PUX_THISCALL s_0x433b00(void* o, float v) { vehicle_set_throttle_0x433b00(o, v); }
void PUX_THISCALL s_0x433b50(void* o, float v) { vehicle_set_brake_0x433b50(o, v); }
void PUX_THISCALL s_0x433ba0(void* o, float v) { vehicle_set_left_0x433ba0(o, v); }
void PUX_THISCALL s_0x433bf0(void* o, float v) { vehicle_set_right_0x433bf0(o, v); }
void PUX_THISCALL s_0x433c40(void* o, float v) { vehicle_set_steer_0x433c40(o, v); }
void PUX_THISCALL s_0x433c90(void* o, float v) { vehicle_set_axis_0x433c90(o, v); }
void PUX_THISCALL s_0x433ce0(void* o) { vehicle_clear_controls_0x433ce0(o); }
void PUX_THISCALL s_0x433d10(void* o, float v) { vehicle_set_zoom_in_0x433d10(o, v); }
void PUX_THISCALL s_0x433d60(void* o, float v) { vehicle_set_zoom_out_0x433d60(o, v); }
void PUX_THISCALL s_0x433db0(void* o, u32 on) { vehicle_horn_0x433db0(o, (on & 0xff) != 0); }  // a byte argument

#define VEH(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_vehicle[] = {
    VEH(0x432d10, "Vehicle ctor"),
    VEH(0x4336f0, "Vehicle vdelete"),
    VEH(0x433710, "Vehicle dtor"),
    VEH(0x4382c0, "Vehicle message"),
    VEH(0x433890, "Vehicle network state"),
    VEH(0x435250, "Vehicle update"),
    VEH(0x434570, "Vehicle visual"),
    VEH(0x435ee0, "Vehicle frame pass"),
    VEH(0x4343c0, "Vehicle spawn"),
    VEH(0x433e40, "Vehicle position"),
    VEH(0x433690, "Vehicle rotation"),
    VEH(0x433f40, "Vehicle OBB"),
    VEH(0x434230, "Vehicle sphere"),
    VEH(0x4336c0, "Vehicle velocity"),
    VEH(0x438940, "Vehicle world contact"),
    VEH(0x438e10, "Vehicle on collide"),
    VEH(0x438380, "Vehicle move"),
    VEH(0x438420, "Vehicle impulse"),
    VEH(0x434120, "Vehicle mass OBB"),
    VEH(0x438480, "Vehicle collisions"),
    VEH(0x4390f0, "Vehicle wheels"),
    VEH(0x433e20, "Vehicle is the camera's"),
    VEH(0x438340, "Vehicle package count"),
    VEH(0x438360, "Vehicle next package"),
    VEH(0x43b0f0, "Vehicle next wheel"),
    VEH(0x435170, "colour pack"),
    VEH(0x433b00, "Vehicle throttle"),
    VEH(0x433b50, "Vehicle brake"),
    VEH(0x433ba0, "Vehicle left"),
    VEH(0x433bf0, "Vehicle right"),
    VEH(0x433c40, "Vehicle analog steering"),
    VEH(0x433c90, "Vehicle axis"),
    VEH(0x433ce0, "Vehicle clear controls"),
    VEH(0x433d10, "Vehicle zoom in"),
    VEH(0x433d60, "Vehicle zoom out"),
    VEH(0x433db0, "Vehicle horn"),
};
#undef VEH
