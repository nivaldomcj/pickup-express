// PUE1's substitutes of this area (ROADMAP 10.4.5): PT-BR's src/pxgame/subst/present.inc
// by tools/re/pue1_subst.py, with PUE1's addresses and only the functions
// ported for PUE1 (docs/port/pue1.md); 21 of PT-BR's 21.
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
void* PUX_THISCALL s_0x416cb0(void* o, u32 v) { return word_set_0x416cb0(o, v); }
u32 PUX_THISCALL s_0x416c60(void* c) { return colour_argb_0x416c60<X87>(c); }

// ---- the camera (camera.h) ----
void* PUX_THISCALL s_0x4134d0(void* cam, u32 flags) { return gamecamera_delete_0x4134d0(cam, flags); }
void PUX_THISCALL s_0x4390a0(void* car, u32 snap) { car_camera_0x4390a0<X87>(car, u8(snap) != 0); }
void PUX_THISCALL s_0x423e40(Game* g, void* car) { game_follow_car_0x423e40<X87>(g, car); }
void PUX_THISCALL s_0x42d530(void* town) { town_spin_props_0x42d530(town); }
void PUX_THISCALL s_0x439ed0(CcCoord3d* v, const CcMatrixRot* m) { vec_rotate_0x439ed0<X87>(v, m); }
void PUX_THISCALL s_0x439f30(CcCoord3d* v, const CcCoord3d* a) { vec_add_0x439f30<X87>(v, a); }
CcCoord3d* PUX_THISCALL s_0x439f50(const CcCoord3d* v, CcCoord3d* o, const CcCoord3d* b) { return vec_plus_0x439f50<X87>(v, o, b); }
CcCoord3d* PUX_THISCALL s_0x439fa0(const CcCoord3d* v, CcCoord3d* o, const CcCoord3d* b) { return vec_minus_0x439fa0<X87>(v, o, b); }
CcCoord3d* PUX_THISCALL s_0x439ff0(const CcCoord3d* v, CcCoord3d* o) { return vec_neg_0x439ff0<X87>(v, o); }
CcCoord3d* PUX_THISCALL s_0x43a030(const CcCoord3d* v, CcCoord3d* o, float k) { return vec_scale_0x43a030<X87>(v, o, k); }
X87 PUX_THISCALL s_0x433e40(void* car) { return car_forward_speed_0x433e40<X87>(car); }
X87 PUX_THISCALL s_0x433eb0(void* car) { return car_side_speed_0x433eb0<X87>(car); }

// ---- the modes' renders, the frame (render.h, render.cpp) and the overlay (hud.h) ----
void PUX_THISCALL s_0x4058c0(Game* g) { mode4_render_0x4058c0<long double>(g); }
void PUX_THISCALL s_0x405ec0(Game* g) { mode1_render_0x405ec0<long double>(g); }
void PUX_THISCALL s_0x406db0(Game* g) { mode3_render_0x406db0<long double>(g); }
void PUX_THISCALL s_0x407b40(Game* g) { mode2_render_0x407b40<long double>(g); }
void PUX_THISCALL s_0x4146a0(Game* g) { frame_render_0x4146a0<long double>(g); }
void PUX_THISCALL s_0x42d590(void* t) { town_overlay_0x42d590<long double>(t); }
// The point is returned through the hidden pointer (out), as the original.
float* PUX_THISCALL s_0x42eab0(void* t, float* out, const float* p) { return town_map_point_0x42eab0<long double>(t, out, p); }

const Entry kTable_present[] = {
    {0x4134d0, reinterpret_cast<void*>(&s_0x4134d0), "GameCamera delete"},
    {0x4390a0, reinterpret_cast<void*>(&s_0x4390a0), "car camera"},
    {0x423e40, reinterpret_cast<void*>(&s_0x423e40), "camera follows a car"},
    {0x42d530, reinterpret_cast<void*>(&s_0x42d530), "town: turn the ANIMSF props"},
    {0x439ed0, reinterpret_cast<void*>(&s_0x439ed0), "vector rotate"},
    {0x439f30, reinterpret_cast<void*>(&s_0x439f30), "vector +="},
    {0x439f50, reinterpret_cast<void*>(&s_0x439f50), "vector +"},
    {0x439fa0, reinterpret_cast<void*>(&s_0x439fa0), "vector -"},
    {0x439ff0, reinterpret_cast<void*>(&s_0x439ff0), "vector negate"},
    {0x43a030, reinterpret_cast<void*>(&s_0x43a030), "vector scale"},
    {0x433e40, reinterpret_cast<void*>(&s_0x433e40), "car forward speed"},
    {0x433eb0, reinterpret_cast<void*>(&s_0x433eb0), "car side speed"},
    {0x416cb0, reinterpret_cast<void*>(&s_0x416cb0), "store a word"},
    {0x416c60, reinterpret_cast<void*>(&s_0x416c60), "colour to ARGB"},
    {0x4058c0, reinterpret_cast<void*>(&s_0x4058c0), "render mode 4 (attract demo)"},
    {0x405ec0, reinterpret_cast<void*>(&s_0x405ec0), "render mode 1 (Delivery Express)"},
    {0x406db0, reinterpret_cast<void*>(&s_0x406db0), "render mode 3 (Thunder Race)"},
    {0x407b40, reinterpret_cast<void*>(&s_0x407b40), "render mode 2 (Formula Express)"},
    {0x4146a0, reinterpret_cast<void*>(&s_0x4146a0), "render a frame"},
    {0x42d590, reinterpret_cast<void*>(&s_0x42d590), "town overlay"},
    {0x42eab0, reinterpret_cast<void*>(&s_0x42eab0), "town map point"},
};
