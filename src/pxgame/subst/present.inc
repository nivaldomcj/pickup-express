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
void* PUX_THISCALL s_0x417050(void* o, u32 v) { return word_set_0x417050(o, v); }
u32 PUX_THISCALL s_0x417000(void* c) { return colour_argb_0x417000<X87>(c); }

// ---- the camera (camera.h) ----
void* PUX_THISCALL s_0x413480(void* cam, u32 flags) { return gamecamera_delete_0x413480(cam, flags); }
void PUX_THISCALL s_0x43a2b0(void* car, u32 snap) { car_camera_0x43a2b0<X87>(car, u8(snap) != 0); }
void PUX_THISCALL s_0x4247c0(Game* g, void* car) { game_follow_car_0x4247c0<X87>(g, car); }
void PUX_THISCALL s_0x42e590(void* town) { town_spin_props_0x42e590(town); }
void PUX_THISCALL s_0x43af50(CcCoord3d* v, const CcMatrixRot* m) { vec_rotate_0x43af50<X87>(v, m); }
void PUX_THISCALL s_0x43afa0(CcCoord3d* v, const CcCoord3d* a) { vec_add_0x43afa0<X87>(v, a); }
CcCoord3d* PUX_THISCALL s_0x43afc0(const CcCoord3d* v, CcCoord3d* o, const CcCoord3d* b) { return vec_plus_0x43afc0<X87>(v, o, b); }
CcCoord3d* PUX_THISCALL s_0x43b010(const CcCoord3d* v, CcCoord3d* o, const CcCoord3d* b) { return vec_minus_0x43b010<X87>(v, o, b); }
CcCoord3d* PUX_THISCALL s_0x43b060(const CcCoord3d* v, CcCoord3d* o) { return vec_neg_0x43b060<X87>(v, o); }
CcCoord3d* PUX_THISCALL s_0x43b0a0(const CcCoord3d* v, CcCoord3d* o, float k) { return vec_scale_0x43b0a0<X87>(v, o, k); }
X87 PUX_THISCALL s_0x4351b0(void* car) { return car_forward_speed_0x4351b0<X87>(car); }
X87 PUX_THISCALL s_0x435200(void* car) { return car_side_speed_0x435200<X87>(car); }

// ---- the modes' renders, the frame (render.h, render.cpp) and the overlay (hud.h) ----
void PUX_THISCALL s_0x4057f0(Game* g) { mode4_render_0x4057f0<long double>(g); }
void PUX_THISCALL s_0x405e10(Game* g) { mode1_render_0x405e10<long double>(g); }
void PUX_THISCALL s_0x406ce0(Game* g) { mode3_render_0x406ce0<long double>(g); }
void PUX_THISCALL s_0x407a90(Game* g) { mode2_render_0x407a90<long double>(g); }
void PUX_THISCALL s_0x414960(Game* g) { frame_render_0x414960<long double>(g); }
void PUX_THISCALL s_0x42e5f0(void* t) { town_overlay_0x42e5f0<long double>(t); }
// The point is returned through the hidden pointer (out), as the original.
float* PUX_THISCALL s_0x42fb10(void* t, float* out, const float* p) { return town_map_point_0x42fb10<long double>(t, out, p); }

const Entry kTable_present[] = {
    {0x413480, reinterpret_cast<void*>(&s_0x413480), "GameCamera delete"},
    {0x43a2b0, reinterpret_cast<void*>(&s_0x43a2b0), "car camera"},
    {0x4247c0, reinterpret_cast<void*>(&s_0x4247c0), "camera follows a car"},
    {0x42e590, reinterpret_cast<void*>(&s_0x42e590), "town: turn the ANIMSF props"},
    {0x43af50, reinterpret_cast<void*>(&s_0x43af50), "vector rotate"},
    {0x43afa0, reinterpret_cast<void*>(&s_0x43afa0), "vector +="},
    {0x43afc0, reinterpret_cast<void*>(&s_0x43afc0), "vector +"},
    {0x43b010, reinterpret_cast<void*>(&s_0x43b010), "vector -"},
    {0x43b060, reinterpret_cast<void*>(&s_0x43b060), "vector negate"},
    {0x43b0a0, reinterpret_cast<void*>(&s_0x43b0a0), "vector scale"},
    {0x4351b0, reinterpret_cast<void*>(&s_0x4351b0), "car forward speed"},
    {0x435200, reinterpret_cast<void*>(&s_0x435200), "car side speed"},
    {0x417050, reinterpret_cast<void*>(&s_0x417050), "store a word"},
    {0x417000, reinterpret_cast<void*>(&s_0x417000), "colour to ARGB"},
    {0x4057f0, reinterpret_cast<void*>(&s_0x4057f0), "render mode 4 (attract demo)"},
    {0x405e10, reinterpret_cast<void*>(&s_0x405e10), "render mode 1 (Delivery Express)"},
    {0x406ce0, reinterpret_cast<void*>(&s_0x406ce0), "render mode 3 (Thunder Race)"},
    {0x407a90, reinterpret_cast<void*>(&s_0x407a90), "render mode 2 (Formula Express)"},
    {0x414960, reinterpret_cast<void*>(&s_0x414960), "render a frame"},
    {0x42e5f0, reinterpret_cast<void*>(&s_0x42e5f0), "town overlay"},
    {0x42fb10, reinterpret_cast<void*>(&s_0x42fb10), "town map point"},
};
