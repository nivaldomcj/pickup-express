// pux-game-headers-check: the vehicle's game-facing header (src/game/vehicle.h)
// compiles natively and its float instances link.
#include "game/vehicle.h"
#include "game/game.h"

namespace pux::pue2::game {
template void* vehicle_ctor_0x4317c0<float>(void*, void*, Game*, u32, const Spawn*);
template void vehicle_apply_state_0x432340<float>(void*, const void*);
template void vehicle_message_0x436cf0<float>(void*, void*);
template void vehicle_update_0x433d00<float>(void*);
template void vehicle_visual_0x433020<float>(void*);
template void vehicle_frame_0x434920<float>(void*);
template void vehicle_spawn_0x432e70<float>(void*, const Spawn*);
template CcPosition* vehicle_position_0x4328f0<float>(void*, CcPosition*);
template PhOBB* vehicle_obb_0x4329f0<float>(void*, PhOBB*);
template PhSphere* vehicle_sphere_0x432ce0<float>(void*, PhSphere*);
template void vehicle_contact_0x437370<float>(void*, PhCollidedPolyList*);
template void vehicle_on_collide_0x437830<float>(void*, void*);
template void vehicle_move_0x436db0<float>(void*, const CcCoord3d*);
template void vehicle_impulse_0x436e50<float>(void*, CcCoord3d*, CcCoord3d*);
template int32_t colour_pack_0x433c20<float>(const float*);
template struct GameEnv<float>;
}  // namespace pux::pue2::game

// The native Car is the raw object first (its vtable word at +0).
static_assert(__builtin_offsetof(pux::pue2::vehicle::Car, raw) == 0);
