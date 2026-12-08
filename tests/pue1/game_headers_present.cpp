// pux-game-headers-check: the in-game presentation's headers (camera.h,
// render.h, hud.h) compile natively and their float instances link.
#include "game/camera.h"
#include "game/hud.h"
#include "game/render.h"
#include "game/game.h"

namespace pux::pue1::game {
template u32 colour_argb_0x416c60<float>(void*);
template void vec_rotate_0x439ed0<float>(CcCoord3d*, const CcMatrixRot*);
template void vec_add_0x439f30<float>(CcCoord3d*, const CcCoord3d*);
template CcCoord3d* vec_plus_0x439f50<float>(const CcCoord3d*, CcCoord3d*, const CcCoord3d*);
template CcCoord3d* vec_minus_0x439fa0<float>(const CcCoord3d*, CcCoord3d*, const CcCoord3d*);
template CcCoord3d* vec_neg_0x439ff0<float>(const CcCoord3d*, CcCoord3d*);
template CcCoord3d* vec_scale_0x43a030<float>(const CcCoord3d*, CcCoord3d*, float);
template void car_camera_0x4390a0<float>(void*, bool);
template void game_follow_car_0x423e40<float>(Game*, void*);
template float car_forward_speed_0x433e40<float>(void*);
template float car_side_speed_0x433eb0<float>(void*);
template void mode4_render_0x4058c0<float>(Game*);
template void mode1_render_0x405ec0<float>(Game*);
template void mode3_render_0x406db0<float>(Game*);
template void mode2_render_0x407b40<float>(Game*);
template float* town_map_point_0x42eab0<float>(void*, float*, const float*);
template void town_overlay_0x42d590<float>(void*);
// the frame render is instantiated in render.cpp for the build's value type
[[maybe_unused]] static void (*const kFrameRender)(Game*) = &frame_render_0x4146a0<pux::cc::Real>;
}  // namespace pux::pue1::game
