// 0x414960, the frame render, ported from the assembly (docs/pickup-exe.md,
// "Frame rendering, HUD & frontend screens"; docs/engine-cc.md, the frame).
// Declared in render.h; defined here for the build's value type
// (pux::cc::Real: long double in the substitution build, float natively).
//
// The game fields it reads:
//   +0x08 MCI CD device id  +0x0c CD track  +0x21 (byte) music disabled
//   +0x25 window active  +0x26 (byte) device ready  +0x27 (byte) skip the
//   next Present (cleared every frame)  +0x70 the joystick (with
//   +0x74 settings: 0x40f390 the joystick steers)  +0x94 frontend object (the pause
//   menu in a race)  +0x10b0..+0x10bc the network links (slot 2 each frame)
//   +0x10c0 / +0x10c8 QPC frequency and zero (clock.h)  +0x10f0 frame
//   seconds  +0x1100 i64 the FPS graph's last tick  +0x1108 i64 the
//   countdown (clock.h)  +0x1124 / +0x1128 / +0x112c the fade (step,
//   length, direction)  +0x12c4 language table  +0x12c8 town
//   +0x12dc local player  +0x12e0 followed car  +0x12e8 device
//   +0x12ec camera  +0x12f0 sound device  +0x161c (byte) paused
//   +0x1648 / +0x1654 fonts  +0x284 / +0x294 / +0x2a0 state request,
//   state, mode  +0x2c9 the countdown text  +0x309 (byte) console
//   +0x30c console lines (char*, 12 pixels apart, up from the bottom)
//   debug flags: +0x12f4 boxes, +0x12f5 players, +0x12f6 location,
//   +0x12f7 sounds, +0x12f8 bodies, +0x12f9 FPS graph (+0x12fc f32[200]
//   frames per second, newest last at +0x1618).
#include "game/render.h"

#include "game/clock.h"
#include "game/frontend.h"
#include "game/menu.h"
#include "game/game.h"
#include "game/input.h"
#include "game/vehicle.h"

// GtFont's measures (src/cc/gtfont.cpp): exports returning their ST(0)
// unrounded (as src/game/menu.h declares them).
extern "C" pux::cc::Real __cdecl gtfont_string_width(GtFont* f, char* fmt, ...) CC_MSVC_NAME("?GetStringWidth@GtFont@@QAAMPADZZ");
extern "C" pux::cc::Real __cdecl gtfont_string_height(GtFont* f, char* fmt, ...) CC_MSVC_NAME("?GetStringHeight@GtFont@@QAAMPADZZ");

namespace pux::game {

namespace frame_detail {

// mciSendCommandA, through Pickup.exe's import slot (WINMM 0x43d424).
// Natively there is no MCI CD audio: an error (nonzero), so the frame
// never restarts a track.
#ifdef PUX_SUBST
inline u32 mci_send(u32 dev, u32 msg, u32 flags, void* parms) {
    return (**reinterpret_cast<u32(__stdcall**)(u32, u32, u32, void*)>(0x43d424))(dev, msg, flags, parms);
}
#else
inline u32 mci_send(u32, u32, u32, void*) { return 1; }
#endif

// CcCamera::RenderLine(a, b, colour, colour, project, transform) with both
// flags set: a world-space line in the debug overlays.
inline void line(CcCamera* cam, CcCoord3d a, CcCoord3d b, u32 colour) {
    cam->RenderLine(a, b, int(colour), int(colour), true, true);
}

// The debug boxes (+0x12f4). Generated from the assembly by a symbolic
// x87 run (each fstp to a float a `const float`, each value kept on the
// x87 stack an X; the names are that run's): the operations, their
// grouping and the rounding points are the original's, line by line.

// A body's box (slot 9's PhOBB, 0x414a8f..0x41556b): its 8 corners
// (centre +- the rows scaled by the half extents) joined by 12 green lines.
template <class X>
void body_box(CcCamera* cam, const PhOBB* ob) {
    const X x1 = -X(ob->ext.x);
    const float f3 = F(-X(ob->ext.z));
    const float f4 = F(x1);
    const float f6 = F((X(ob->rows[4]) * X(ob->ext.y)));
    const float f9 = F(((X(ob->rows[7]) * X(ob->ext.z)) + X(f6)));
    const float f12 = F(((X(ob->rows[1]) * x1) + X(f9)));
    const float f14 = F((X(ob->rows[5]) * X(ob->ext.y)));
    const float f17 = F(((X(ob->rows[8]) * X(ob->ext.z)) + X(f14)));
    const float f20 = F(((X(ob->rows[2]) * x1) + X(f17)));
    const float f22 = F((X(ob->rows[6]) * X(ob->ext.z)));
    const float f24 = F((X(ob->rows[3]) * X(ob->ext.y)));
    const float f28 = F((((X(ob->rows[0]) * x1) + X(f24)) + X(f22)));
    const X x29 = X(ob->rows[1]) * X(ob->ext.x);
    const float f31 = F((X(f9) + x29));
    const X x32 = X(ob->rows[2]) * X(ob->ext.x);
    const float f34 = F((X(f17) + x32));
    const X x35 = X(ob->rows[0]) * X(ob->ext.x);
    const float f36 = F(x35);
    const float f39 = F(((x35 + X(f24)) + X(f22)));
    const float f43 = F((((X(ob->rows[7]) * X(f3)) + X(f6)) + x29));
    const float f47 = F((((X(ob->rows[8]) * X(f3)) + X(f14)) + x32));
    const float f51 = F((((X(ob->rows[6]) * X(f3)) + X(f36)) + X(f24)));
    const float f56 = F((((X(ob->rows[7]) * X(f3)) + (X(ob->rows[1]) * X(f4))) + X(f6)));
    const float f61 = F((((X(ob->rows[8]) * X(f3)) + (X(ob->rows[2]) * X(f4))) + X(f14)));
    const float f66 = F((((X(ob->rows[6]) * X(f3)) + (X(ob->rows[0]) * X(f4))) + X(f24)));
    const float f68 = F((X(ob->center.x) + X(f39)));
    const float f70 = F((X(f31) + X(ob->center.y)));
    const float f72 = F((X(f34) + X(ob->center.z)));
    const float f74 = F((X(ob->center.x) + X(f28)));
    const float f76 = F((X(f12) + X(ob->center.y)));
    const float f78 = F((X(f20) + X(ob->center.z)));
    line(cam, {f74, f76, f78}, {f68, f70, f72}, 0xff00ff00);
    const float f80 = F((X(ob->center.x) + X(f51)));
    const float f82 = F((X(f43) + X(ob->center.y)));
    const float f84 = F((X(f47) + X(ob->center.z)));
    const float f86 = F((X(ob->center.x) + X(f39)));
    const float f88 = F((X(f31) + X(ob->center.y)));
    const float f90 = F((X(f34) + X(ob->center.z)));
    line(cam, {f86, f88, f90}, {f80, f82, f84}, 0xff00ff00);
    const float f92 = F((X(ob->center.x) + X(f66)));
    const float f94 = F((X(f56) + X(ob->center.y)));
    const float f96 = F((X(f61) + X(ob->center.z)));
    line(cam, {f80, f82, f84}, {f92, f94, f96}, 0xff00ff00);
    const float f98 = F((X(ob->center.x) + X(f28)));
    const float f100 = F((X(f12) + X(ob->center.y)));
    const float f102 = F((X(f20) + X(ob->center.z)));
    line(cam, {f92, f94, f96}, {f98, f100, f102}, 0xff00ff00);
    const float f104 = F((X(ob->center.x) - X(f66)));
    const float f106 = F((X(ob->center.y) - X(f56)));
    const float f108 = F((X(ob->center.z) - X(f61)));
    line(cam, {f86, f88, f90}, {f104, f106, f108}, 0xff00ff00);
    const float f110 = F((X(ob->center.x) - X(f51)));
    const float f112 = F((X(ob->center.y) - X(f43)));
    const float f114 = F((X(ob->center.z) - X(f47)));
    line(cam, {f110, f112, f114}, {f98, f100, f102}, 0xff00ff00);
    const float f116 = F((X(ob->center.x) - X(f39)));
    const float f118 = F((X(ob->center.y) - X(f31)));
    const float f120 = F((X(ob->center.z) - X(f34)));
    line(cam, {f92, f94, f96}, {f116, f118, f120}, 0xff00ff00);
    const float f122 = F((X(ob->center.x) - X(f28)));
    const float f124 = F((X(ob->center.y) - X(f12)));
    const float f126 = F((X(ob->center.z) - X(f20)));
    line(cam, {f122, f124, f126}, {f116, f118, f120}, 0xff00ff00);
    line(cam, {f116, f118, f120}, {f110, f112, f114}, 0xff00ff00);
    line(cam, {f110, f112, f114}, {f104, f106, f108}, 0xff00ff00);
    line(cam, {f104, f106, f108}, {f122, f124, f126}, 0xff00ff00);
    line(cam, {f80, f82, f84}, {f122, f124, f126}, 0xff00ff00);
}

// A car's box (slot 20's PhOBB, 0x4155b0..0x416093): the same sequence
// with the products' operands in another order, 12 blue lines.
template <class X>
void car_box(CcCamera* cam, const PhOBB* ob) {
    const X x1 = -X(ob->ext.x);
    const float f3 = F(-X(ob->ext.z));
    const float f4 = F(x1);
    const float f6 = F((X(ob->rows[4]) * X(ob->ext.y)));
    const float f9 = F(((X(ob->rows[7]) * X(ob->ext.z)) + X(f6)));
    const float f12 = F(((X(ob->rows[1]) * x1) + X(f9)));
    const float f14 = F((X(ob->ext.y) * X(ob->rows[5])));
    const float f17 = F(((X(ob->ext.z) * X(ob->rows[8])) + X(f14)));
    const float f20 = F(((X(ob->rows[2]) * x1) + X(f17)));
    const float f22 = F((X(ob->ext.y) * X(ob->rows[3])));
    const float f25 = F(((X(ob->ext.z) * X(ob->rows[6])) + X(f22)));
    const float f28 = F(((x1 * X(ob->rows[0])) + X(f25)));
    const X x29 = X(ob->rows[1]) * X(ob->ext.x);
    const float f31 = F((X(f9) + x29));
    const X x32 = X(ob->ext.x) * X(ob->rows[2]);
    const float f34 = F((X(f17) + x32));
    const X x35 = X(ob->ext.x) * X(ob->rows[0]);
    const float f36 = F(x35);
    const float f38 = F((x35 + X(f25)));
    const float f42 = F((((X(ob->rows[7]) * X(f3)) + x29) + X(f6)));
    const float f46 = F((((X(f3) * X(ob->rows[8])) + x32) + X(f14)));
    const float f50 = F((((X(f3) * X(ob->rows[6])) + X(f36)) + X(f22)));
    const float f55 = F((((X(ob->rows[7]) * X(f3)) + (X(ob->rows[1]) * X(f4))) + X(f6)));
    const float f60 = F((((X(f3) * X(ob->rows[8])) + (X(f4) * X(ob->rows[2]))) + X(f14)));
    const float f65 = F((((X(f3) * X(ob->rows[6])) + (X(f4) * X(ob->rows[0]))) + X(f22)));
    const float f67 = F((X(f38) + X(ob->center.x)));
    const float f69 = F((X(f31) + X(ob->center.y)));
    const float f71 = F((X(f34) + X(ob->center.z)));
    const float f73 = F((X(f28) + X(ob->center.x)));
    const float f75 = F((X(f12) + X(ob->center.y)));
    const float f77 = F((X(f20) + X(ob->center.z)));
    line(cam, {f73, f75, f77}, {f67, f69, f71}, 0xff0000ff);
    const float f79 = F((X(ob->center.x) + X(f50)));
    const float f81 = F((X(f42) + X(ob->center.y)));
    const float f83 = F((X(f46) + X(ob->center.z)));
    const float f85 = F((X(ob->center.x) + X(f38)));
    const float f87 = F((X(f31) + X(ob->center.y)));
    const float f89 = F((X(f34) + X(ob->center.z)));
    line(cam, {f85, f87, f89}, {f79, f81, f83}, 0xff0000ff);
    const float f91 = F((X(ob->center.x) + X(f65)));
    const float f93 = F((X(f55) + X(ob->center.y)));
    const float f95 = F((X(f60) + X(ob->center.z)));
    line(cam, {f79, f81, f83}, {f91, f93, f95}, 0xff0000ff);
    const float f97 = F((X(ob->center.x) + X(f28)));
    const float f99 = F((X(f12) + X(ob->center.y)));
    const float f101 = F((X(f20) + X(ob->center.z)));
    line(cam, {f91, f93, f95}, {f97, f99, f101}, 0xff0000ff);
    const float f103 = F((X(ob->center.x) - X(f65)));
    const float f105 = F((X(ob->center.y) - X(f55)));
    const float f107 = F((X(ob->center.z) - X(f60)));
    line(cam, {f85, f87, f89}, {f103, f105, f107}, 0xff0000ff);
    const float f109 = F((X(ob->center.x) - X(f50)));
    const float f111 = F((X(ob->center.y) - X(f42)));
    const float f113 = F((X(ob->center.z) - X(f46)));
    line(cam, {f109, f111, f113}, {f97, f99, f101}, 0xff0000ff);
    const float f115 = F((X(ob->center.x) - X(f38)));
    const float f117 = F((X(ob->center.y) - X(f31)));
    const float f119 = F((X(ob->center.z) - X(f34)));
    line(cam, {f91, f93, f95}, {f115, f117, f119}, 0xff0000ff);
    const float f121 = F((X(ob->center.x) - X(f28)));
    const float f123 = F((X(ob->center.y) - X(f12)));
    const float f125 = F((X(ob->center.z) - X(f20)));
    line(cam, {f121, f123, f125}, {f115, f117, f119}, 0xff0000ff);
    line(cam, {f115, f117, f119}, {f109, f111, f113}, 0xff0000ff);
    line(cam, {f109, f111, f113}, {f103, f105, f107}, 0xff0000ff);
    line(cam, {f103, f105, f107}, {f121, f123, f125}, 0xff0000ff);
    line(cam, {f79, f81, f83}, {f121, f123, f125}, 0xff0000ff);
}

// A wheel of a car (0x4160e5..0x4163e7): from the car's position (slot 6)
// plus its rotation (slot 8) applied by column to the wheel's +0x2c, to the
// same of +0x2c + +0x3c (the sum kept unrounded); red when the wheel's
// byte +0x14 (ground contact, docs/vehicle.md) is set, else blue.
template <class X>
void wheel_line(CcCamera* cam, void* w, const CcCoord3d& pos, const CcMatrixRot& rot, u32 colour) {
    const X x1 = X(at<float>(w, 0x3c)) + X(at<float>(w, 0x2c));
    const X x2 = X(at<float>(w, 0x40)) + X(at<float>(w, 0x30));
    const X x3 = X(at<float>(w, 0x44)) + X(at<float>(w, 0x34));
    const float f9 = F((((X(at<float>(w, 0x34)) * X(rot.m[7])) + (X(at<float>(w, 0x30)) * X(rot.m[4]))) + (X(rot.m[1]) * X(at<float>(w, 0x2c)))));
    const float f15 = F((((X(at<float>(w, 0x34)) * X(rot.m[8])) + (X(at<float>(w, 0x30)) * X(rot.m[5]))) + (X(rot.m[2]) * X(at<float>(w, 0x2c)))));
    const float f21 = F((((X(at<float>(w, 0x34)) * X(rot.m[6])) + (X(at<float>(w, 0x30)) * X(rot.m[3]))) + (X(rot.m[0]) * X(at<float>(w, 0x2c)))));
    const float f27 = F((((X(rot.m[7]) * x3) + (X(rot.m[4]) * x2)) + (X(rot.m[1]) * x1)));
    const float f33 = F((((X(rot.m[8]) * x3) + (X(rot.m[5]) * x2)) + (X(rot.m[2]) * x1)));
    const float f40 = F((X(pos.x) + (((X(rot.m[6]) * x3) + (X(rot.m[3]) * x2)) + (X(rot.m[0]) * x1))));
    const float f42 = F((X(pos.y) + X(f27)));
    const float f44 = F((X(pos.z) + X(f33)));
    const float f46 = F((X(pos.x) + X(f21)));
    const float f48 = F((X(pos.y) + X(f9)));
    const float f50 = F((X(pos.z) + X(f15)));
    line(cam, {f46, f48, f50}, {f40, f42, f44}, colour);
}

// A package's line (slot 9's PhOBB, 0x41643b..0x4165fc): from its centre
// (plus the rows times 0.0, 0x43d520) to the centre less half extent y
// along the second row, red.
template <class X>
void package_line(CcCamera* cam, const PhOBB* ob) {
    const X x1 = -X(ob->ext.y);
    const X x2 = X(ob->rows[7]) * X(0.0f) /* 0x43d520 */;
    const X x3 = X(ob->rows[1]) * X(0.0f) /* 0x43d520 */;
    const float f7 = F((((X(ob->rows[4]) * X(0.0f) /* 0x43d520 */) + x3) + x2));
    const float f9 = F((X(ob->rows[8]) * X(0.0f) /* 0x43d520 */));
    const float f11 = F((X(ob->rows[2]) * X(0.0f) /* 0x43d520 */));
    const float f15 = F((((X(ob->rows[5]) * X(0.0f) /* 0x43d520 */) + X(f11)) + X(f9)));
    const float f18 = F(((X(ob->rows[6]) + X(ob->rows[0])) * X(0.0f) /* 0x43d520 */));
    const float f21 = F(((X(ob->rows[3]) * X(0.0f) /* 0x43d520 */) + X(f18)));
    const float f28 = F((((x1 * X(ob->rows[5])) + X(f11)) + X(f9)));
    const float f32 = F((((x1 * X(ob->rows[3])) + X(f18)) + X(ob->center.x)));
    const float f34 = F(((x2 + ((x1 * X(ob->rows[4])) + x3)) + X(ob->center.y)));
    const float f36 = F((X(f28) + X(ob->center.z)));
    const float f38 = F((X(f21) + X(ob->center.x)));
    const float f40 = F((X(f7) + X(ob->center.y)));
    const float f42 = F((X(f15) + X(ob->center.z)));
    line(cam, {f38, f40, f42}, {f32, f34, f36}, 0xffff0000);
}

// A PhOBB filled by a body's slot 9 (or a car's slot 20) in place: the
// original's stack buffer, destroyed with PhOBB's destructor (called
// directly, not through the vtable).
struct ObbBuf {
    alignas(8) u8 raw[sizeof(PhOBB)];
    PhOBB* get() { return reinterpret_cast<PhOBB*>(raw); }
};

// +0x12f4: every body's box, every car's box and wheels, every package's
// line (no test of the town).
template <class X>
void debug_boxes(Game* g) {
    ObbBuf buf;
    PhOBB* ob = buf.get();
    for (u8* b = town_next_body_0x42e170(ptr<u8>(g, 0x12c8), nullptr); b; b = town_next_body_0x42e170(ptr<u8>(g, 0x12c8), b)) {
        vcall<void*>(b, 9, static_cast<void*>(ob));
        body_box<X>(ptr<CcCamera>(g, 0x12ec), ob);
        ob->PhOBB::~PhOBB();
    }
    for (u8* c = town_next_car_0x42e190(ptr<u8>(g, 0x12c8), nullptr); c; c = town_next_car_0x42e190(ptr<u8>(g, 0x12c8), c)) {
        vcall<void*>(c, 20, static_cast<void*>(ob));
        car_box<X>(ptr<CcCamera>(g, 0x12ec), ob);
        ob->PhOBB::~PhOBB();
        u32 pbuf[4];
        const float* p = vcall<float*>(c, 6, static_cast<void*>(pbuf));
        const CcCoord3d pos{p[0], p[1], p[2]};
        CcMatrixRot rot;
        vcall<void*>(c, 8, static_cast<void*>(&rot));
        for (u8* w = static_cast<u8*>(vehicle_next_wheel_0x43b0f0(c, nullptr)); w; w = static_cast<u8*>(vehicle_next_wheel_0x43b0f0(c, w)))
            wheel_line<X>(ptr<CcCamera>(g, 0x12ec), w, pos, rot, at<u8>(w, 0x14) ? 0xffff0000u : 0xff0000ffu);
    }
    for (u8* k = town_next_package_0x42e250(ptr<u8>(g, 0x12c8), nullptr); k; k = town_next_package_0x42e250(ptr<u8>(g, 0x12c8), k)) {
        vcall<void*>(k, 9, static_cast<void*>(ob));
        package_line<X>(ptr<CcCamera>(g, 0x12ec), ob);
        ob->PhOBB::~PhOBB();
    }
}

// +0x12f9: the frames-per-second graph. Now in ticks (QPC less the zero,
// x 100,000 / frequency: _allmul 0x43cb40, _alldiv 0x43ca90), the rate
// 100,000 (0x43d938) / the ticks since the last frame. When time went
// forward: the 200 rates moved down one (rep movsd), the new one last;
// each drawn as a 1-pixel bar from the bottom, half its value high, its
// colour from the rate clamped to 100 (0x43d714): red (25 - c) x 0.04
// below 25, green c x 0.02 below 50 (else 1), blue 0, alpha 0.75; then
// "FPS: %.3f" at the bottom left (font +0x1654). The last tick is kept
// either way.
template <class X>
void fps_graph(Game* g) {
    i64 counter;
    sys::qpc(&counter);
    const i64 now = detail::to_ticks(counter - at<i64>(g, clock::kZero), at<i64>(g, clock::kFrequency));
    const i64 d = now - at<i64>(g, 0x1100);
    const float fps = F(X(100000.0f) / X(d));  // fild qword; fdivr 0x43d938
    if (now > at<i64>(g, 0x1100)) {
        for (unsigned i = 0; i < 199; ++i) at<u32>(g, 0x12fc + 4 * i) = at<u32>(g, 0x1300 + 4 * i);
        at<float>(g, 0x1618) = fps;
        for (int32_t i = 0; i < 200; ++i) {
            const float v = at<float>(g, 0x12fc + 4 * unsigned(i));
            const X c = X(v) < X(100.0f) ? X(v) : X(100.0f);  // 0x43d714
            float col[4];
            col[3] = 0.75f;  // 0x3f400000
            col[0] = c < X(25.0f) ? F((X(25.0f) - c) * X(0.04f)) : 0.0f;  // 0x43d578, 0x43d934
            col[1] = c < X(50.0f) ? F(c * X(0.02f)) : 1.0f;              // 0x43d828, 0x43d930
            col[2] = 0.0f;
            GtDevice* dev = ptr<GtDevice>(g, 0x12e8);
            const float h = F(X(v) * X(0.5f));  // 0x43d52c
            const float y = F(X(dev->screen_h) - X(h));
            const float x = F(X(i));  // fild dword
            u32 colour;
            word_set_0x417050(&colour, colour_argb_0x417000<X>(col));
            dev->Fill(CcColorInt{colour}, x, y, 1.0f, h, GT_ALPHA_BLEND, false);
        }
        GtFont* f = ptr<GtFont>(g, 0x1654);
        f->halign = GTFONTALIGN_START;
        f->valign = GTFONTALIGN_END;
        f->Printf(0.0f, ptr<GtDevice>(g, 0x12e8)->screen_h, exe::ptr<char>(0x442bf0), double(fps));  // "FPS: %.3f"
    }
    at<i64>(g, 0x1100) = now;
}

// The countdown text (+0x2c9) while +0x1108 > 0: centred, its scale fading
// out from 1 over ticks 280,000..300,000 (x 5e-5, 0x43d92c), its alpha over
// the last 50,000 (x 2e-5, 0x43d594); behind it a black box 1.2 (0x43d788)
// times the text's size, alpha x 127 (0x43d79c); the text alpha x 255
// (0x43d574), subpixel.
template <class X>
void countdown(Game* g) {
    using msg_detail::ftol;
    const i64 c = at<i64>(g, clock::kCountdown);
    float s1 = 1.0f;
    if (c > 0x445bf && c < 0x493e0) s1 = F(X(1.0f) - X(c - 0x445bf) * X(4.999999873689376e-05f));  // 0x43d550 - fild x 0x43d92c
    GtFont* f = ptr<GtFont>(g, 0x1654);
    char* text = &at<char>(g, 0x2c9);
    const float ws = F(X(gtfont_string_width(f, text)) * X(s1));
    const X hs = X(gtfont_string_height(ptr<GtFont>(g, 0x1654), text)) * X(s1);
    float s2 = 1.0f;
    if (c < 50000) s2 = F(X(1.0f) - X(i64(50000) - c) * X(1.9999999494757503e-05f));  // 0x43d594
    GtDevice* dev = ptr<GtDevice>(g, 0x12e8);
    const float bh = F(X(1.2000000476837158f) * hs);  // 0x43d788
    const float bw = F(X(ws) * X(1.2000000476837158f));
    const float by = F(X(dev->screen_h) * X(0.5f) - hs * X(0.6000000238418579f));  // 0x43d52c, 0x43d928
    const float bx = F(X(dev->screen_w) * X(0.5f) - X(ws) * X(0.6000000238418579f));
    u32 box;
    word_set_0x417050(&box, u32(ftol<X>(X(s2) * X(127.0f))) << 24);
    dev->Fill(CcColorInt{box}, bx, by, bw, bh, GT_ALPHA_BLEND, false);
    const u32 a = u32(ftol<X>(X(s2) * X(255.0f))) << 24;  // 0x43d574
    f = ptr<GtFont>(g, 0x1654);
    f->halign = GTFONTALIGN_CENTRE;
    f->valign = GTFONTALIGN_CENTRE;
    ptr<GtFont>(g, 0x1654)->SetColor(CcColorInt{a | 0xffffff});
    ptr<GtFont>(g, 0x1654)->scale = s1;
    f = ptr<GtFont>(g, 0x1654);
    f->subpixel = true;
    dev = ptr<GtDevice>(g, 0x12e8);
    f->Print(F(X(dev->screen_w) * X(0.5f)), F(X(dev->screen_h) * X(0.5f)), text);
}

}  // namespace frame_detail

// 0x414960 (game): a frame. Nothing unless the device is ready (+0x26) and
// the window active (+0x25).
//   1. With a town: its props turned (0x42e590), every body's per-frame
//      visual update (slot 3). The input devices' slot 2.
//   2. Unless a state change is pending (+0x284): the state's screen
//      (1: 0x417060, 2: 0x417be0, 3: the mode's render).
//   3. Debug overlays: boxes (+0x12f4).
//   4. With a town: every body's slot 4, then the town's overlay 0x42e5f0.
//   5. In a race with the frontend object +0x94: when paused, the pause
//      text (string 0x6f, font +0x1654 at scale 4, centred at 0.5 / 0.3 of
//      the screen, colour 0x7fffffff); the pause menu (0x429a40) 260 x 120
//      centred.
//   6. Debug text (font +0x1648, 10 pixels a line): the followed car's
//      location and room (+0x12f6), the players (+0x12f5), the sounds
//      (+0x12f7), the bodies (+0x12f8); the console (+0x309); the FPS
//      graph (+0x12f9).
//   7. The countdown text; the fade (+0x1128): the screen filled black with
//      alpha step x 255 / length (or (length - step) when +0x112c is 0).
//   8. The joystick's force feedback (+0x70) from the local player's car
//      (not in mode 4).
//   9. The sound listener at the camera (position and rotation; the master
//      pitch 0 when paused, which halts every voice in place, else 1:
//      docs/sound.md), the sound device's update; Present unless
//      +0x27; the CD track restarted when MCI reports it stopped.
template <class X>
void frame_render_0x414960(Game* g) {
    using namespace frame_detail;
    if (!at<u8>(g, 0x26) || !at<u8>(g, 0x25)) return;
    if (ptr<u8>(g, 0x12c8)) {
        town_spin_props_0x42e590(ptr<u8>(g, 0x12c8));
        for (u8* b = town_next_body_0x42e170(ptr<u8>(g, 0x12c8), nullptr); b; b = town_next_body_0x42e170(ptr<u8>(g, 0x12c8), b))
            vcall(b, 3);
    }
    vcall(ptr<u8>(g, 0x10b8), 2);
    vcall(ptr<u8>(g, 0x10bc), 2);
    vcall(ptr<u8>(g, 0x10b0), 2);
    vcall(ptr<u8>(g, 0x10b4), 2);
    if (!at<u32>(g, 0x284)) {
        switch (at<u32>(g, 0x294)) {
        case 1: frontend_render_state1_0x417060<pux::cc::Real>(g); break;
        case 2: frontend_render_state2_0x417be0<pux::cc::Real>(g); break;
        case 3:
            switch (at<u32>(g, 0x2a0)) {
            case 1: mode1_render_0x405e10<X>(g); break;
            case 3: mode3_render_0x406ce0<X>(g); break;
            case 2: mode2_render_0x407a90<X>(g); break;
            case 4: mode4_render_0x4057f0<X>(g); break;
            default: break;
            }
            break;
        default: break;
        }
    }
    if (at<u8>(g, 0x12f4)) debug_boxes<X>(g);
    if (ptr<u8>(g, 0x12c8)) {
        for (u8* b = town_next_body_0x42e170(ptr<u8>(g, 0x12c8), nullptr); b; b = town_next_body_0x42e170(ptr<u8>(g, 0x12c8), b))
            vcall(b, 4);
        town_overlay_0x42e5f0<X>(ptr<u8>(g, 0x12c8));
    }
    if (at<u32>(g, 0x294) == 3 && ptr<u8>(g, 0x94)) {
        if (at<u8>(g, 0x161c)) {
            GtFont* f = ptr<GtFont>(g, 0x1654);
            f->scale = 4.0f;  // 0x40800000
            f->halign = GTFONTALIGN_CENTRE;
            f->valign = GTFONTALIGN_CENTRE;
            f->SetColor(CcColorInt{0x7fffffff});
            GtDevice* dev = ptr<GtDevice>(g, 0x12e8);
            char* s = lang_get_0x411b50(ptr<u8>(g, 0x12c4), 0x6f);
            const float y = F(X(dev->screen_h) * X(0.30000001192092896f));  // 0x43d640
            ptr<GtFont>(g, 0x1654)->Print(F(X(dev->screen_w) * X(0.5f)), y, s);
        }
        GtDevice* dev = ptr<GtDevice>(g, 0x12e8);
        const float y = F(X(dev->screen_h) * X(0.5f) - X(60.0f));   // 0x43d52c, 0x43d944
        const float x = F(X(dev->screen_w) * X(0.5f) - X(130.0f));  // 0x43d940
        menu_draw_0x429a40<pux::cc::Real>(ptr<u8>(g, 0x94), x, y, 260.0f, 120.0f);          // 0x43820000, 0x42f00000
    }
    if (at<u8>(g, 0x12f6)) {
        // "Current Location - Pos: %.3f %.3f %.3f, Room: %s": the followed
        // car's position (slot 6) and its room's +0x48 (name) and +0x4c (a
        // second word pushed, not in the format).
        u32 pbuf[4];
        vcall<void*>(ptr<u8>(g, 0x12e0), 6, static_cast<void*>(pbuf));
        const float* p = reinterpret_cast<const float*>(pbuf);
        CcRoom* room = pux::cc::ptr_from_bits<CcRoom>(pbuf[3]);
        ptr<GtFont>(g, 0x1648)->Printf(0.0f, 0.0f, exe::ptr<char>(0x442c88), double(p[0]), double(p[1]), double(p[2]),
                                       pux::cc::ptr_from_bits<char>(pux::cc::vfield<u32>(room, 0x48)), pux::cc::vfield<u32>(room, 0x4c));
    }
    if (at<u8>(g, 0x12f5)) {
        // "Player %d - Id: %08x, Name: %s - VehicleType: %s" per player
        // (+0x34 id, +0x40 vehicle type: its +0x14 name, or "[None]").
        int32_t i = 0;
        for (u8* p = game_next_player_0x41c830(g, nullptr); p; p = game_next_player_0x41c830(g, p), ++i) {
            char* type = ptr<u8>(p, 0x40) ? ptr<char>(ptr<u8>(p, 0x40), 0x14) : exe::ptr<char>(0x442c80);
            const u32 id = at<u32>(p, 0x34);
            char* name = player_name_0x42c240(p);
            ptr<GtFont>(g, 0x1648)->Printf(0.0f, F(X(i) * X(10.0f)), exe::ptr<char>(0x442c4c), i, id, name, type);  // 0x43d564
        }
    }
    if (at<u8>(g, 0x12f7)) {
        // "%s (%d/%d) %s" per sound of the sound device (+0x12f0).
        int32_t i = 0;
        for (u8* s = static_cast<u8*>(fn_0x408880(ptr<u8>(g, 0x12f0), nullptr)); s;
             s = static_cast<u8*>(fn_0x408880(ptr<u8>(g, 0x12f0), s)), ++i) {
            char* state = exe::ptr<char>(fn_0x409f70(s) ? 0x442c44 : 0x442c3c);  // "Playing", "Stopped"
            const int32_t a = fn_0x408e50(fn_0x409ff0(s));
            const int32_t b = fn_0x409fc0(s);
            char* name = fn_0x408e40(fn_0x409ff0(s));
            ptr<GtFont>(g, 0x1648)->Printf(0.0f, F(X(i) * X(10.0f)), exe::ptr<char>(0x442c2c), name, b, a, state);
        }
    }
    if (at<u8>(g, 0x12f8) && ptr<u8>(g, 0x12c8)) {
        // "Item %08x - Pos: %.3f %.3f %.3f" per body (+0x0c id): x, z and y
        // each from its own slot 6 call (in the order x, z, y).
        int32_t i = 0;
        for (u8* b = town_next_body_0x42e170(ptr<u8>(g, 0x12c8), nullptr); b; b = town_next_body_0x42e170(ptr<u8>(g, 0x12c8), b), ++i) {
            const u32 id = at<u32>(b, 0xc);
            u32 b1[4], b2[4], b3[4];
            const float* p1 = vcall<float*>(b, 6, static_cast<void*>(b1));
            const float* p2 = vcall<float*>(b, 6, static_cast<void*>(b2));
            const double z = p2[2];
            const float* p3 = vcall<float*>(b, 6, static_cast<void*>(b3));
            ptr<GtFont>(g, 0x1648)->Printf(0.0f, F(X(i) * X(10.0f)), exe::ptr<char>(0x442c0c), id, double(p1[0]), double(p3[1]), z);
        }
    }
    if (at<u8>(g, 0x309)) {
        // The console: "Console Active" at the top left; the lines from the
        // bottom up, 12 pixels apart (0x43d93c), while y + 12 > 0.
        ptr<GtFont>(g, 0x1648)->Print(0.0f, 0.0f, exe::ptr<char>(0x442bfc));
        const X y0 = X(ptr<GtDevice>(g, 0x12e8)->screen_h) - X(12.0f);
        float y = F(y0);
        if (y0 + X(12.0f) > X(0.0f)) {  // fcomp 0x43d520; C0 | C3 out (NaN too)
            for (unsigned off = 0x30c;; off += 4) {
                if (char* s = ptr<char>(g, off)) ptr<GtFont>(g, 0x1648)->Print(0.0f, y, s);
                y = F(X(y) - X(12.0f));
                if (!(X(y) + X(12.0f) > X(0.0f))) break;
            }
        }
    }
    if (at<u8>(g, 0x12f9)) fps_graph<X>(g);
    if (at<i64>(g, clock::kCountdown) > 0) countdown<X>(g);
    if (const int32_t len = at<int32_t>(g, 0x1128)) {
        const int32_t step = at<u8>(g, 0x112c) ? at<int32_t>(g, 0x1124) : len - at<int32_t>(g, 0x1124);
        const int32_t a = int32_t((u32(step) << 8) - u32(step)) / len;  // shl 8; sub; cdq; idiv
        GtDevice* dev = ptr<GtDevice>(g, 0x12e8);
        dev->Fill(CcColorInt{u32(a) << 24}, 0.0f, 0.0f, dev->screen_w, dev->screen_h, GT_ALPHA_BLEND, false);
    }
    if (ptr<u8>(g, 0x70) && config_get_30_0x40f390(ptr<u8>(g, 0x74))) {
        // The wheel's force feedback: 0x4110d0(joystick, side x 0.2 + r, forward x r x
        // 0.1 + side x 0.2, frame seconds), r the car's +0x154 (unidentified),
        // forward and side the car's velocity along its axes (0x4351b0,
        // 0x435200).
        u8* p = ptr<u8>(g, 0x12dc);
        if (p && ptr<u8>(p, 0x44) && at<u32>(g, 0x2a0) != 4) {
            u8* car = ptr<u8>(p, 0x44);
            const float r = at<float>(car, 0x154);
            const float fwd = F(car_forward_speed_0x4351b0<X>(car));
            const X side = car_side_speed_0x435200<X>(ptr<u8>(ptr<u8>(g, 0x12dc), 0x44)) * X(0.20000000298023224f);  // 0x43d924
            const X t = X(fwd) * X(r) * X(0.10000000149011612f);                                                   // 0x43d5d0
            const float b = F(t + side);
            const float a = F(side + X(r));
            joystick_force_0x4110d0<X>(ptr<u8>(g, 0x70), a, b, at<float>(g, 0x10f0));
        }
    }
    // The sound listener: the camera's world position and room, its world
    // rotation (the SRT's first 11 dwords).
    CcPosition lp;
    CcCamera* cam = ptr<CcCamera>(g, 0x12ec);
    cam->GetWorldRelation();
    lp = ptr<CcCamera>(g, 0x12ec)->world.t;
    lp.room = ptr<CcCamera>(g, 0x12ec)->GetRoom();
    CcMatrixRot rot;
    crt::memcpy(static_cast<void*>(&rot), &ptr<CcCamera>(g, 0x12ec)->world, 11 * 4);
    vcall(ptr<u8>(g, 0x12f0), 6, static_cast<void*>(&lp));
    vcall(ptr<u8>(g, 0x12f0), 8, static_cast<void*>(&rot));
    vcall(ptr<u8>(g, 0x12f0), 5, at<u8>(g, 0x161c) ? 0.0f : 1.0f);
    vcall(ptr<u8>(g, 0x12f0), 3);
    if (!at<u8>(g, 0x27)) ptr<GtDevice>(g, 0x12e8)->Present();
    at<u8>(g, 0x27) = 0;
    if (at<u8>(g, 0x21) || !at<u32>(g, 0x8) || !at<u32>(g, 0xc)) return;
    // MCI_STATUS (0x814) MCI_STATUS_ITEM (0x100) of MCI_STATUS_MODE (4), in
    // the listener position's buffer (its first word the unused callback);
    // stopped (MCI_MODE_STOP 0x20d): the track again (0x425150).
    u32 parms[4];
    crt::memcpy(parms, &lp, 16);
    parms[2] = 4;
    if (mci_send(at<u32>(g, 0x8), 0x814, 0x100, parms)) return;
    if (parms[1] != 0x20d) return;
    fn_0x425150(g, at<u32>(g, 0xc));
}

template void frame_render_0x414960<pux::cc::Real>(Game*);

}  // namespace pux::game
