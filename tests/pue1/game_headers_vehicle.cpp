// pux-game-headers-check: the vehicle's game-facing header (src/game/vehicle.h)
// compiles natively and its float instances link.
#include "game/vehicle.h"
#include "game/game.h"

namespace pux::pue1::game {
template void* vehicle_ctor_0x431900<float>(void*, void*, Game*, u32, const Spawn*);
template void vehicle_apply_state_0x4324a0<float>(void*, const void*);
template void vehicle_message_0x436ff0<float>(void*, void*);
template void vehicle_update_0x433f20<float>(void*);
template void vehicle_visual_0x4331d0<float>(void*);
template void vehicle_frame_0x434b40<float>(void*);
template void vehicle_spawn_0x433020<float>(void*, const Spawn*);
template CcPosition* vehicle_position_0x432a50<float>(void*, CcPosition*);
template PhOBB* vehicle_obb_0x432b60<float>(void*, PhOBB*);
template PhSphere* vehicle_sphere_0x432e90<float>(void*, PhSphere*);
template void vehicle_contact_0x437670<float>(void*, PhCollidedPolyList*);
template void vehicle_on_collide_0x437b40<float>(void*, void*);
template void vehicle_move_0x4370b0<float>(void*, const CcCoord3d*);
template void vehicle_impulse_0x437150<float>(void*, CcCoord3d*, CcCoord3d*);
template int32_t colour_pack_0x433e00<float>(const float*);
template struct GameEnv<float>;
}  // namespace pux::pue1::game

// The native Car is the raw object first (its vtable word at +0).
static_assert(__builtin_offsetof(pux::pue1::vehicle::Car, raw) == 0);
