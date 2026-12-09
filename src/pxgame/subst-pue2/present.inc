// PUE2's substitutes of this area: PT-BR's src/pxgame/subst/present.inc
// by tools/re/pue1_subst.py --release pue2, with PUE2's addresses and only the
// functions ported for PUE2; 21 of PT-BR's 21.
// The in-game presentation's substitutes (src/game/camera.h, render.h,
// render.cpp, hud.h), with the originals' conventions (thiscall; x87 values
// in long double). Included by pxgame.cpp inside its anonymous namespace:
// closed here around the headers.
}  // namespace
#include "game/camera.h"
#include "game/hud.h"
#include "game/render.h"
namespace {

using X87 = long double;

// ---- small helpers (hud.h) ----
void* PUX_THISCALL s_0x416840(void* o, u32 v) { return word_set_0x416840(o, v); }
u32 PUX_THISCALL s_0x4167f0(void* c) { return colour_argb_0x4167f0<X87>(c); }

// ---- the camera (camera.h) ----
void* PUX_THISCALL s_0x412e80(void* cam, u32 flags) { return gamecamera_delete_0x412e80(cam, flags); }
void PUX_THISCALL s_0x438cd0(void* car, u32 snap) { car_camera_0x438cd0<X87>(car, u8(snap) != 0); }
void PUX_THISCALL s_0x423b80(Game* g, void* car) { game_follow_car_0x423b80<X87>(g, car); }
void PUX_THISCALL s_0x42d2e0(void* town) { town_spin_props_0x42d2e0(town); }
void PUX_THISCALL s_0x439970(CcCoord3d* v, const CcMatrixRot* m) { vec_rotate_0x439970<X87>(v, m); }
void PUX_THISCALL s_0x4399c0(CcCoord3d* v, const CcCoord3d* a) { vec_add_0x4399c0<X87>(v, a); }
CcCoord3d* PUX_THISCALL s_0x4399e0(const CcCoord3d* v, CcCoord3d* o, const CcCoord3d* b) { return vec_plus_0x4399e0<X87>(v, o, b); }
CcCoord3d* PUX_THISCALL s_0x439a30(const CcCoord3d* v, CcCoord3d* o, const CcCoord3d* b) { return vec_minus_0x439a30<X87>(v, o, b); }
CcCoord3d* PUX_THISCALL s_0x439a80(const CcCoord3d* v, CcCoord3d* o) { return vec_neg_0x439a80<X87>(v, o); }
CcCoord3d* PUX_THISCALL s_0x439ac0(const CcCoord3d* v, CcCoord3d* o, float k) { return vec_scale_0x439ac0<X87>(v, o, k); }
X87 PUX_THISCALL s_0x433c60(void* car) { return car_forward_speed_0x433c60<X87>(car); }
X87 PUX_THISCALL s_0x433cb0(void* car) { return car_side_speed_0x433cb0<X87>(car); }

// ---- the modes' renders, the frame (render.h, render.cpp) and the overlay (hud.h) ----
void PUX_THISCALL s_0x4057f0(Game* g) { mode4_render_0x4057f0<long double>(g); }
void PUX_THISCALL s_0x405e10(Game* g) { mode1_render_0x405e10<long double>(g); }
void PUX_THISCALL s_0x406ce0(Game* g) { mode3_render_0x406ce0<long double>(g); }
void PUX_THISCALL s_0x407a90(Game* g) { mode2_render_0x407a90<long double>(g); }
void PUX_THISCALL s_0x4141a0(Game* g) { frame_render_0x4141a0<long double>(g); }
void PUX_THISCALL s_0x42d340(void* t) { town_overlay_0x42d340<long double>(t); }
// The point is returned through the hidden pointer (out), as the original.
float* PUX_THISCALL s_0x42e860(void* t, float* out, const float* p) { return town_map_point_0x42e860<long double>(t, out, p); }

const Entry kTable_present[] = {
    {0x412e80, reinterpret_cast<void*>(&s_0x412e80), "GameCamera delete"},
    {0x438cd0, reinterpret_cast<void*>(&s_0x438cd0), "car camera"},
    {0x423b80, reinterpret_cast<void*>(&s_0x423b80), "camera follows a car"},
    {0x42d2e0, reinterpret_cast<void*>(&s_0x42d2e0), "town: turn the ANIMSF props"},
    {0x439970, reinterpret_cast<void*>(&s_0x439970), "vector rotate"},
    {0x4399c0, reinterpret_cast<void*>(&s_0x4399c0), "vector +="},
    {0x4399e0, reinterpret_cast<void*>(&s_0x4399e0), "vector +"},
    {0x439a30, reinterpret_cast<void*>(&s_0x439a30), "vector -"},
    {0x439a80, reinterpret_cast<void*>(&s_0x439a80), "vector negate"},
    {0x439ac0, reinterpret_cast<void*>(&s_0x439ac0), "vector scale"},
    {0x433c60, reinterpret_cast<void*>(&s_0x433c60), "car forward speed"},
    {0x433cb0, reinterpret_cast<void*>(&s_0x433cb0), "car side speed"},
    {0x416840, reinterpret_cast<void*>(&s_0x416840), "store a word"},
    {0x4167f0, reinterpret_cast<void*>(&s_0x4167f0), "colour to ARGB"},
    {0x4057f0, reinterpret_cast<void*>(&s_0x4057f0), "render mode 4 (attract demo)"},
    {0x405e10, reinterpret_cast<void*>(&s_0x405e10), "render mode 1 (Delivery Express)"},
    {0x406ce0, reinterpret_cast<void*>(&s_0x406ce0), "render mode 3 (Thunder Race)"},
    {0x407a90, reinterpret_cast<void*>(&s_0x407a90), "render mode 2 (Formula Express)"},
    {0x4141a0, reinterpret_cast<void*>(&s_0x4141a0), "render a frame"},
    {0x42d340, reinterpret_cast<void*>(&s_0x42d340), "town overlay"},
    {0x42e860, reinterpret_cast<void*>(&s_0x42e860), "town map point"},
};
