// pux-game-headers-check: the vehicle's game-facing header (src/game/vehicle.h)
// compiles natively and its float instances link.
#include "game/vehicle.h"
#include "game/game.h"

namespace pux::pue1::game {
template void* vehicle_ctor_0x432d10<float>(void*, void*, Game*, u32, const Spawn*);
template void vehicle_apply_state_0x433890<float>(void*, const void*);
template void vehicle_message_0x4382c0<float>(void*, void*);
template void vehicle_update_0x435250<float>(void*);
template void vehicle_visual_0x434570<float>(void*);
template void vehicle_frame_0x435ee0<float>(void*);
template void vehicle_spawn_0x4343c0<float>(void*, const Spawn*);
template CcPosition* vehicle_position_0x433e40<float>(void*, CcPosition*);
template PhOBB* vehicle_obb_0x433f40<float>(void*, PhOBB*);
template PhSphere* vehicle_sphere_0x434230<float>(void*, PhSphere*);
template void vehicle_contact_0x438940<float>(void*, PhCollidedPolyList*);
template void vehicle_on_collide_0x438e10<float>(void*, void*);
template void vehicle_move_0x438380<float>(void*, const CcCoord3d*);
template void vehicle_impulse_0x438420<float>(void*, CcCoord3d*, CcCoord3d*);
template int32_t colour_pack_0x435170<float>(const float*);
template struct GameEnv<float>;
}  // namespace pux::pue1::game

// The native Car is the raw object first (its vtable word at +0).
static_assert(__builtin_offsetof(pux::pue1::vehicle::Car, raw) == 0);
