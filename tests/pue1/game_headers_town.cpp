// The town area's headers (src/game/town.h, content.h) compile natively and
// their float instances link (pux-game-headers-check; no main here).
#include "game/content.h"
#include "game/game.h"

namespace pux::pue1::game {
template void aigraph_link_0x40deb0<float>(void*, int32_t, int32_t);
template void pathfinder_relax_0x40df60<float>(void*, int32_t);
template bool pathfinder_build_0x40e020<float>(void*);
template int32_t pathfinder_nearest_0x40e1b0<float>(void*, const CcCoord3d*);
template void rect_scale_0x428aa0<float>(void*, float, float);
template void town_update_0x42d220<float>(void*);
template bool town_load_0x42c5d0<float>(void*);
template bool game_load_town_0x424a00<float>(Game*);
template float spawnpoint_distance_0x430250<float>(void*);
template void droppoint_animate_0x430710<float>(void*, float);
template bool marker_link_graph<float>(void*);
template bool town_markers_delivery_0x42ebd0<float>(void*);
template bool town_markers_formula_0x42f660<float>(void*);
template bool town_markers_thunder_0x42fca0<float>(void*);
}  // namespace pux::pue1::game
