// pux-game-headers-check: the packages', props' and skid marks' headers
// compile natively and their float instances link.
#include "game/package.h"
#include "game/skid.h"
#include "game/game.h"

namespace pux::pue1::game {
template int32_t ptype_pickup_count_0x429cc0<float>(void*);
template void* ptype_pickup_nth_0x429dd0<float>(void*, int32_t);
template int32_t ptype_drop_count_0x429ee0<float>(void*);
template void* ptype_drop_nth_0x429ff0<float>(void*, int32_t);
template void* delivery_new_package_0x4066a0<float>(Game*, const char*);
template float package_since_pickup_0x42a320<float>(void*);
template float package_since_delivery_0x42a350<float>(void*);
template void package_update_0x42a380<float>(void*);
template void package_visual_0x42a820<float>(void*);
template void package_message_0x42a970<float>(void*, void*);
template void prop_update_0x42ad70<float>(void*);
template void* skid_ctor_0x4308f0<float>(void*, void*, float, u32);
template void skid_add_0x4309a0<float>(void*, const void*);
template void skid_paint_0x4309c0<float>(void*, const void*, float);
template void skid_end_0x430eb0<float>(void*);
template void* skidseg_ctor_0x430f30<float>(void*, void*, const void*, float);
}  // namespace pux::pue1::game
