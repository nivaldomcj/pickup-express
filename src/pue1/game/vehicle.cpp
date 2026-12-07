// The Vehicle's destructor and box slot (vehicle.h), and natively its vtable.
#include "game/vehicle.h"
#include "game/game.h"

namespace pux::pue1::game {

void package_detach_0x42b8d0(void* self);  // package.h

void vehicle_dtor_0x433710(void* o) {
    set_vtable(o, vt::vehicle());
    u8* g = ptr<u8>(o, entity::kGame);
    // the sound buffers still playing are stopped: the engine (the type's
    // sound +0x44), and the game's samples +0x1678, +0x167c, +0x1664 (the
    // car's +0x110c, +0x1110, +0x1118: the horn is the last)
    if (void* b = fn_0x409710(ptr<void>(ptr<u8>(o, vehicle::kRecord), vtype::kSound), at<u32>(o, vehicle::kEngineSound)))
        fn_0x409dc0(b, 0);
    if (void* b = fn_0x409710(ptr<void>(g, 0x1678), at<u32>(o, 0x110c))) fn_0x409dc0(b, 0);
    if (void* b = fn_0x409710(ptr<void>(ptr<u8>(o, entity::kGame), 0x167c), at<u32>(o, 0x1110))) fn_0x409dc0(b, 0);
    if (void* b = fn_0x409710(ptr<void>(ptr<u8>(o, entity::kGame), 0x1664), at<u32>(o, 0x1118))) fn_0x409dc0(b, 0);
    if (CcProjector* p = ptr<CcProjector>(o, vehicle::kShadow)) cc_delete(p);
    // the camera's car: the next vehicle of the town, else the previous
    g = ptr<u8>(o, entity::kGame);
    if (ptr<u8>(g, vehicle::kGamePlayerCar) == static_cast<u8*>(o)) {
        at<u32>(g, vehicle::kGamePlayerCar) = at<u32>(o, vehicle::kLevelNext);
        g = ptr<u8>(o, entity::kGame);
        if (!at<u32>(g, vehicle::kGamePlayerCar)) at<u32>(g, vehicle::kGamePlayerCar) = at<u32>(o, vehicle::kLevelPrev);
        if (u8* c = ptr<u8>(ptr<u8>(o, entity::kGame), vehicle::kGamePlayerCar)) car_camera_0x43a2b0<pux::cc::Real>(c, true);
    }
    // out of the town's vehicle list
    if (u8* n = ptr<u8>(o, vehicle::kLevelNext)) at<u32>(n, vehicle::kLevelPrev) = at<u32>(o, vehicle::kLevelPrev);
    if (u8* p = ptr<u8>(o, vehicle::kLevelPrev))
        at<u32>(p, vehicle::kLevelNext) = at<u32>(o, vehicle::kLevelNext);
    else
        at<u32>(ptr<u8>(o, body::kTown), vehicle::kTownVehicles) = at<u32>(o, vehicle::kLevelNext);
    if (u8* d = ptr<u8>(o, vehicle::kDriver)) at<u32>(d, 0x44) = 0;  // the player's car
    while (u8* pk = ptr<u8>(o, vehicle::kPackages)) package_detach_0x42b8d0(pk);
    if (CcSrtNode* m = ptr<CcSrtNode>(o, vehicle::kModel)) m->DeleteHierarchy();
    // The wheel nodes and their skid marks are not freed (as the original).
    body_dtor(o);  // 0x4114a0
}

void* PUX_THISCALL vehicle_vdelete_0x4336f0(void* o, u32 flags) {
    vehicle_dtor_0x433710(o);
    if (flags & 1) ::operator delete(o);
    return o;
}

PhOBB* PUX_THISCALL vehicle_mass_obb_0x434120(void* o, PhOBB* out) {
    CarScope s(o);
    pv::Car& car = s.car;
    PhOBB local;
    alignas(4) u8 rot[sizeof(CcMatrixRot)];
    const u32* m = reinterpret_cast<const u32*>(vcall<CcMatrixRot*>(o, 8, reinterpret_cast<CcMatrixRot*>(rot)));
    for (unsigned i = 0; i < 11; ++i) at<u32>(local.rows, 4 * i) = m[i];  // rep movsd
    *reinterpret_cast<CcPosition*>(&local.center) = pux::pue1::vehicle::field<CcCoord3d>(car, 0x1190);
    local.room = pux::pue1::vehicle::room(car);
    for (unsigned i = 0; i < 12; i += 4) at<u32>(&local.ext, i) = rd<u32>(pux::pue1::vehicle::record(car), 0x90 + i);
#ifdef PUX_SUBST
    const u8* src = reinterpret_cast<const u8*>(&local);
    u8* d = reinterpret_cast<u8*>(out);
    d[4] = src[4];
    for (unsigned i = 4; i < 0x68; i += 4) at<u32>(d, i) = rd<u32>(src, i);
    d[0x68] = src[0x68];
    d[0x69] = src[0x69];
    at<u32>(out, 0) = *reinterpret_cast<const u32*>(0x43d0e4);  // PhOBB::`vftable'
#else
    ::new (static_cast<void*>(out), Place{}) PhOBB(local);
#endif
    return out;
}  // ~PhOBB

#ifndef PUX_SUBST
namespace {
template <class F>
void* fp(F f) {
    return ::pux::pue1::game::slot(f);  // checked: thiscall in the 32-bit builds
}
}  // namespace

namespace vt {
void* const kVehicle[21] = {
    fp(&vehicle_vdelete_0x4336f0),             // 0
    fp(&vehicle_message_0x4382c0<pux::cc::Real>),      // 1
    fp(&vehicle_update_0x435250<pux::cc::Real>),       // 2
    fp(&vehicle_visual_0x434570<pux::cc::Real>),       // 3
    fp(&vehicle_frame_0x435ee0<pux::cc::Real>),   // 4
    fp(&vehicle_spawn_0x4343c0<pux::cc::Real>),        // 5
    fp(&vehicle_position_0x433e40<pux::cc::Real>),     // 6
    fp(&body_position_ref),                    // 7  0x42ba40
    fp(&vehicle_rotation_0x433690),            // 8
    fp(&vehicle_obb_0x433f40<pux::cc::Real>),          // 9
    fp(&vehicle_sphere_0x434230<pux::cc::Real>),       // 10
    fp(&vehicle_velocity_0x4336c0),            // 11
    fp(&body_mass),                            // 12 0x411430
    fp(&ret_this_0x40a680),                    // 13 a car
    fp(&ret0_0x42bee0),                        // 14 a package
    fp(&ret0_0x42bee0),                        // 15 a boost
    fp(&vehicle_contact_0x438940<pux::cc::Real>),      // 16
    fp(&vehicle_on_collide_0x438e10<pux::cc::Real>),   // 17
    fp(&vehicle_move_0x438380<pux::cc::Real>),         // 18
    fp(&vehicle_impulse_0x438420<pux::cc::Real>),      // 19
    fp(&vehicle_mass_obb_0x434120),            // 20
};
}  // namespace vt
#endif

}  // namespace pux::pue1::game

namespace pux::pue1::game {
unsigned vehicle_alloc_size() { return kVehicleAlloc; }
}  // namespace pux::pue1::game
