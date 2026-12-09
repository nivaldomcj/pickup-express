// pux-game-headers-check: the packages', props' and skid marks' headers
// compile natively and their float instances link.
#include "game/package.h"
#include "game/skid.h"
#include "game/game.h"

namespace pux::pue2::game {
template int32_t ptype_pickup_count_0x42aa20<float>(void*);
template void* ptype_pickup_nth_0x42ab20<float>(void*, int32_t);
template int32_t ptype_drop_count_0x42ac30<float>(void*);
template void* ptype_drop_nth_0x42ad30<float>(void*, int32_t);
template void* delivery_new_package_0x406600<float>(Game*, const char*);
template float package_since_pickup_0x42b060<float>(void*);
template float package_since_delivery_0x42b090<float>(void*);
template void package_update_0x42b0c0<float>(void*);
template void package_visual_0x42b560<float>(void*);
template void package_message_0x42b6c0<float>(void*, void*);
template void prop_update_0x42bac0<float>(void*);
template void* skid_ctor_0x431ce0<float>(void*, void*, float, u32);
template void skid_add_0x431d90<float>(void*, const void*);
template void skid_paint_0x431db0<float>(void*, const void*, float);
template void skid_end_0x4322a0<float>(void*);
template void* skidseg_ctor_0x432350<float>(void*, void*, const void*, float);
}  // namespace pux::pue2::game
