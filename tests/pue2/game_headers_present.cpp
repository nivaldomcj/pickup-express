// pux-game-headers-check: the in-game presentation's headers (camera.h,
// render.h, hud.h) compile natively and their float instances link.
#include "game/camera.h"
#include "game/hud.h"
#include "game/render.h"
#include "game/game.h"

namespace pux::pue2::game {
template u32 colour_argb_0x417000<float>(void*);
template void vec_rotate_0x43af50<float>(CcCoord3d*, const CcMatrixRot*);
template void vec_add_0x43afa0<float>(CcCoord3d*, const CcCoord3d*);
template CcCoord3d* vec_plus_0x43afc0<float>(const CcCoord3d*, CcCoord3d*, const CcCoord3d*);
template CcCoord3d* vec_minus_0x43b010<float>(const CcCoord3d*, CcCoord3d*, const CcCoord3d*);
template CcCoord3d* vec_neg_0x43b060<float>(const CcCoord3d*, CcCoord3d*);
template CcCoord3d* vec_scale_0x43b0a0<float>(const CcCoord3d*, CcCoord3d*, float);
template void car_camera_0x43a2b0<float>(void*, bool);
template void game_follow_car_0x4247c0<float>(Game*, void*);
template float car_forward_speed_0x4351b0<float>(void*);
template float car_side_speed_0x435200<float>(void*);
template void mode4_render_0x4057f0<float>(Game*);
template void mode1_render_0x405e10<float>(Game*);
template void mode3_render_0x406ce0<float>(Game*);
template void mode2_render_0x407a90<float>(Game*);
template float* town_map_point_0x42fb10<float>(void*, float*, const float*);
template void town_overlay_0x42e5f0<float>(void*);
// the frame render is instantiated in render.cpp for the build's value type
[[maybe_unused]] static void (*const kFrameRender)(Game*) = &frame_render_0x414960<pux::cc::Real>;
}  // namespace pux::pue2::game
