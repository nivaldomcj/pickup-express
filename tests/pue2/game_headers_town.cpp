// The town area's headers (src/game/town.h, content.h) compile natively and
// their float instances link (pux-game-headers-check; no main here).
#include "game/content.h"
#include "game/game.h"

namespace pux::pue2::game {
template void aigraph_link_0x40dd60<float>(void*, int32_t, int32_t);
template void pathfinder_relax_0x40de10<float>(void*, int32_t);
template bool pathfinder_build_0x40ded0<float>(void*);
template int32_t pathfinder_nearest_0x40e060<float>(void*, const CcCoord3d*);
template void rect_scale_0x428870<float>(void*, float, float);
template void town_update_0x42cfc0<float>(void*);
template bool town_load_0x42c350<float>(void*);
template bool game_load_town_0x423dc0<float>(Game*);
template float spawnpoint_distance_0x430150<float>(void*);
template void droppoint_animate_0x4305f0<float>(void*, float);
template bool marker_link_graph<float>(void*);
template bool town_markers_delivery_0x42e980<float>(void*);
template bool town_markers_formula_0x42f560<float>(void*);
template bool town_markers_thunder_0x42fb90<float>(void*);
}  // namespace pux::pue2::game
