// pux-game-headers-check: the in-game presentation's headers (camera.h,
// render.h, hud.h) compile natively and their float instances link.
#include "game/camera.h"
#include "game/hud.h"
#include "game/render.h"
#include "game/game.h"

namespace pux::pue2::game {
template u32 colour_argb_0x4167f0<float>(void*);
template void vec_rotate_0x439970<float>(CcCoord3d*, const CcMatrixRot*);
template void vec_add_0x4399c0<float>(CcCoord3d*, const CcCoord3d*);
template CcCoord3d* vec_plus_0x4399e0<float>(const CcCoord3d*, CcCoord3d*, const CcCoord3d*);
template CcCoord3d* vec_minus_0x439a30<float>(const CcCoord3d*, CcCoord3d*, const CcCoord3d*);
template CcCoord3d* vec_neg_0x439a80<float>(const CcCoord3d*, CcCoord3d*);
template CcCoord3d* vec_scale_0x439ac0<float>(const CcCoord3d*, CcCoord3d*, float);
template void car_camera_0x438cd0<float>(void*, bool);
template void game_follow_car_0x423b80<float>(Game*, void*);
template float car_forward_speed_0x433c60<float>(void*);
template float car_side_speed_0x433cb0<float>(void*);
template void mode4_render_0x4057f0<float>(Game*);
template void mode1_render_0x405e10<float>(Game*);
template void mode3_render_0x406ce0<float>(Game*);
template void mode2_render_0x407a90<float>(Game*);
template float* town_map_point_0x42e860<float>(void*, float*, const float*);
template void town_overlay_0x42d340<float>(void*);
// the frame render is instantiated in render.cpp for the build's value type
[[maybe_unused]] static void (*const kFrameRender)(Game*) = &frame_render_0x4141a0<pux::cc::Real>;
}  // namespace pux::pue2::game
