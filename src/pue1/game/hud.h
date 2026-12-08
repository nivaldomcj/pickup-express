// The in-race overlay (HUD) of Pickup.exe, ported from the assembly
// (docs/game/pickup-exe.md, "Frame rendering, HUD & frontend screens"): the
// town's overlay 0x42d590 (mini-map with the packages, drop and fuel points
// and the cars' arrows; the message box) and its helpers, drawn after the
// scene (the gauges are the car's slot 4, vehicle.h) through the
// game's device (+0x12e8) and fonts. Callees not ported yet:
// pending/present.def.
#pragma once

#include "cc/camera.h"
#include "cc/gtdevice.h"
#include "cc/gttexture.h"
#include "game/crt.h"
#include "game/exe.h"
#include "game/fpu.h"
#include "game/lang.h"
#include "game/leaf.h"
#include "game/messages.h"
#include "game/package.h"
#include "game/pending.h"
#include "game/vehicle.h"

// GtFont's measures (src/cc/gtfont.cpp): exports returning their ST(0)
// unrounded (as src/game/menu.h declares them).
extern "C" pux::cc::Real __cdecl gtfont_string_width(GtFont* f, char* fmt, ...) CC_MSVC_NAME("?GetStringWidth@GtFont@@QAAMPADZZ");
extern "C" pux::cc::Real __cdecl gtfont_string_height(GtFont* f, char* fmt, ...) CC_MSVC_NAME("?GetStringHeight@GtFont@@QAAMPADZZ");

namespace pux::pue1::game {

// 0x416cb0 (one word, value): stores the value into the word at the
// object (a CcColorInt built in place; 8 callers).
inline void* word_set_0x416cb0(void* o, u32 v) {
    at<u32>(o, 0) = v;
    return o;
}

// 0x416c60: a CcColorFltA (r +0, g +4, b +8, a +0xc, 0..1) to ARGB. As the
// compiler left it: alpha, red and green scaled by -255.0 (0x43c918, a
// double) and truncated (_ftol), packed by shifts, then subtracted from blue
// x 255.0 (0x43c560): b - ((((-a) << 8) + -r) << 8 + -g) << 8.
template <class X>
inline u32 colour_argb_0x416c60(void* c) {
    using msg_detail::ftol;
    u32 v = u32(ftol<X>(X(at<float>(c, 0xc)) * X(-255.0)));
    v = (v << 8) + u32(ftol<X>(X(at<float>(c, 0x0)) * X(-255.0)));
    v = (v << 8) + u32(ftol<X>(X(at<float>(c, 0x4)) * X(-255.0)));
    v <<= 8;
    return u32(ftol<X>(X(at<float>(c, 0x8)) * X(255.0))) - v;
}

// ---- the town's overlay (0x42d590) and its helpers ----
//
// The town's fields they read (town.h has the rest):
//   +0x4c f32 game time (the Task's)  +0x78 i32 the message (1-6, below)
//   +0x7c i32 its time left (10 us ticks; faded over the last 50,000)
//   +0x80..+0xcf five rectangles (x, y, w, h) in the points texture: +0x80
//   the player's car arrow, +0x90 another car's, +0xa0 a package, +0xb0 a
//   drop point, +0xc0 a fuel point
//   +0x124 / +0x128 f32 the map's offset (x, y)  +0x12c / +0x130 f32 its
//   scale  +0x138 / +0x139 u8 negate the scale  +0x13a u8 swap the axes
//   (world x on the screen's x; else world z)  (the .tcfg's, tcfg.md)
//   +0x168 the map (GtTextureReference)  +0x16c the points texture
//   +0x184 cars (next +0xe8)  +0x18c packages (next +0xe8)  +0x1c4 fuel
//   points (next +0x08, node +0x04)
// The game's: +0x74 settings (0x40f330: < 1 the small layout), +0x161d u8
// HUD shown, +0x12c4 language table, +0x12c8 the current town, +0x12e0 the
// local car, +0x12e8 device, +0x164c / +0x1650 fonts (large, small).
// A car: +0xf4 its player (+0x18 u8 no name tag, +0x48 i32 (> 0: Thunder
// Race, the others shown), +0x4c f32 money, +0x58 i32 (x 2e-6: the others'
// opacity, Thunder Race)), +0x160 u8 bit 0 the map shown (Delivery
// Express), +0x1128 f32 fuel, +0xfc its packages (0x437090 walks them,
// 0x437070 counts them); vtable slot 6 the position (CcPosition), slot 8
// the rotation (CcMatrixRot). A package: +0x48 f32 age (the Task's),
// +0xf8 its car (0: lying), +0x10c its drop point (+0x04 node), +0x114 its
// type (+0x11 u8 a pickup target, +0x24 its icon, GtTextureReference).

namespace hud_detail {

template <class X>
inline X fabs(X v) {
    if constexpr (sizeof(X) == sizeof(float)) return __builtin_fabsf(v);
    else return __builtin_fabsl(v);
}
// The lists' inlined step (p ? p->next : head).
inline u8* step(void* owner, unsigned head, u8* p, unsigned next) { return p ? ptr<u8>(p, next) : ptr<u8>(owner, head); }
inline GtDevice* device(Game* g) { return ptr<GtDevice>(g, 0x12d8); }
// 0x437090 (car, p): the car's next package after p (its list +0xfc, next +0xf0).
inline u8* car_next_package(void* car, void* p) { return static_cast<u8*>(vehicle_next_package_0x437090(car, p)); }
inline char* text(Game* g, u32 id) { return lang_get_0x411de0(ptr<u8>(g, 0x12b8), id); }
inline CcColorInt colour(u32 v) {
    CcColorInt c;
    c.value = v;
    return c;
}
// ftol(v x 255.0 (0x43c554)) << 24 | 0xffffff: white at that opacity.
template <class X>
inline u32 white(float v) {
    return (u32(msg_detail::ftol<X>(X(v) * X(255.0f))) << 24) | 0xffffffu;
}
// The icon's scale: 64 / its larger side (0x43cb28), each side read again.
inline int32_t larger_side(GtTexture* t) {
    const int32_t h = t->GetOriginalHeight(0);
    const int32_t w = t->GetOriginalWidth(0);
    return w > h ? t->GetOriginalWidth(0) : t->GetOriginalHeight(0);
}
// The message's targets on the map (the original's stack array at +0xe8 of
// its frame: past 23 entries it overwrote its own saved registers; here
// kMaxPoints, the rest dropped).
constexpr int32_t kMaxPoints = 64;
inline void add_point(float (*pts)[2], int32_t n, const float* p) {
    if (n < kMaxPoints) pts[n][0] = p[0], pts[n][1] = p[1];
}

}  // namespace hud_detail

// 0x42eab0 (town, out, p): a world point on the mini-map's screen (out x,
// y; returned). The map's coordinate pair is (p.x, p.z) with the axes
// swapped (+0x13a), else (p.z, p.x); each times its scale (+0x12c, +0x130;
// negated by +0x138, +0x139) plus its offset (+0x124, +0x128); halved with
// the small layout (the game's +0x54 < 1 in PUE1, 0x43c50c); then moved by the screen's
// size less the map texture's (+0x168), when it has one: the map sits in
// the bottom right corner.
template <class X>
inline float* town_map_point_0x42eab0(void* t, float* out, const float* p) {
    using Fp = pux::cc::Fpu<X>;
    X a;
    float b;
    if (at<u8>(t, 0x13a)) {
        a = X(p[0]);
        b = p[2];
    } else {
        b = p[0];
        a = X(p[2]);
    }
    X sx = X(at<float>(t, 0x12c));
    if (at<u8>(t, 0x138)) sx = Fp::neg(sx);
    a = a * sx;
    X sy = X(at<float>(t, 0x130));
    if (at<u8>(t, 0x139)) sy = Fp::neg(sy);
    sy = sy * X(b);
    Game* g = ptr<Game>(t, 0x118);
    float x = F(a + X(at<float>(t, 0x124)));
    float y = F(sy + X(at<float>(t, 0x128)));
    if (int32_t(at<u32>(g, 0x54)) < 1) {  // PUE1: the game's +0x54 (PT-BR: the settings' +0x24, 0x40f330)
        x = F(X(x) * X(0.5f));  // 0x43c50c
        y = F(X(y) * X(0.5f));
    }
    if (GtTexture* map = ptr<GtTextureReference>(t, 0x168)->GetTexture()) {
        GtDevice* d = hud_detail::device(ptr<Game>(t, 0x118));
        const int32_t w = map->GetOriginalWidth(0);
        GtDevice* d2 = hud_detail::device(ptr<Game>(t, 0x118));
        x = F((X(d->screen_w) - X(w)) + X(x));
        const int32_t h = map->GetOriginalHeight(0);
        y = F((X(d2->screen_h) - X(h)) + X(y));
    }
    out[0] = x;
    out[1] = y;
    return out;
}

// 0x42d590 (town): the in-race overlay, for the game's current town only,
// with the HUD shown (game +0x161d), the map and points textures loaded and
// at least one car. The map (shown: always, but in Delivery Express only
// while the local car's +0x160 bit 0 is set) is drawn in the bottom right
// corner (Blit); "others" (the other cars' arrows) in Thunder Race only
// while the local player's +0x48 > 0, at opacity its +0x58 x 2e-6 (at most
// 1), and only with the map.
//  1. With the map: each lying package that is not a pickup target: older
//     than 1.5 s, its point on the map (rectangle +0xa0, 0.4 of its size,
//     0x43c920); younger, its icon (64 px on the larger side) in a column
//     at the screen's right edge (from the map's top, going up), the last
//     0.5 s of it (1.0 < age <= 1.5) moving from the column to its map point
//     and shrinking. Then the local car's undelivered packages' drop points
//     (+0xb0), pulsing for the first 5 s after the pickup (size x 1 + 2
//     |sin(5 t)|). With the local car's fuel below 10, every fuel point
//     (+0xc0), its opacity |sin(5 x game time)|, size (1 + that) / 2.
//  2. Each car: an arrow on its map point (the local car's +0x80 with the
//     map, the others' +0x90 with the others shown), turned to the car's
//     heading (atan2 of its forward vector's map components, negated), and
//     the player's name (small font) beside it unless it is the local
//     player's own car (0x432a30) or the player's +0x18 is set.
//  3. The message (+0x78, while +0x7c > 0): a text (language ids below)
//     at the map's top left corner + 10, in a translucent box (alpha 127
//     / 255), with lines from the box's corner to its targets on the map:
//       1  lying pickup targets: 0x5d several, 0x5e one, none: nothing
//          (no lines)
//       2  the local car: 0x5f
//       3  the other cars (not 0x432a30): 0x60 several, 0x61 one
//       4  lying packages not pickup targets, aged 2 s or more: 0x62
//          several, 0x63 one, 0x64 none
//       5  the drop points of the local car's packages (not targets): 0x65
//          several, 0x66 one
//       6  with the local car's fuel below 10, the fuel points: fuel 0
//          and money below 0.5: 0x67 / 0x68 / 0x69 by its packages (several,
//          one, none); fuel 0: 0x6a / 0x6b; else 0x6c / 0x6d (several fuel
//          points or not)
//     The large font (+0x164c), the small one with the small layout; in
//     the last 0.5 s the text and box fade and shrink (scale 1 - (50,000 -
//     left) x 2e-5).
template <class X>
void town_overlay_0x42d590(void* t) {
    using namespace hud_detail;
    using Fp = pux::cc::Fpu<X>;
    using msg_detail::ftol;
    Game* g = ptr<Game>(t, 0x118);
    if (ptr<void>(g, 0x12bc) != t) return;
    if (!at<u8>(g, 0x160d)) return;
    GtTexture* map = ptr<GtTextureReference>(t, 0x168)->GetTexture();
    GtTexture* points = ptr<GtTextureReference>(t, 0x16c)->GetTexture();
    if (!map || !points) return;
    u32 ncars = 0;
    for (u8* c = nullptr; (c = step(t, 0x184, c, 0xe8));) ++ncars;
    if (!ncars) return;

    g = ptr<Game>(t, 0x118);
    u8 show_map = 1, others = 1;
    float opacity = 1.0f;
    if (u8* car = ptr<u8>(g, 0x12d4)) {
        const u32 mode = at<u32>(g, 0x2a0);
        if (mode == 1) show_map = at<u8>(car, 0x160) & 1;
        if (mode == 3) {
            u8* drv = ptr<u8>(car, 0xf4);
            others = at<int32_t>(drv, 0x48) > 0;
            if (others) {
                const X v = X(at<int32_t>(drv, 0x58)) * X(2e-6f);  // 0x43cb30
                opacity = F(v);
                if (v > X(1.0f)) opacity = 1.0f;  // fcomp 0x43c530; and 0x4100
            }
        }
    }
    const u8 map_on = show_map & 1;
    others &= show_map;
    GtDevice* dev = device(g);
    const int32_t mw = map->GetOriginalWidth(0);
    const float mx = F(X(dev->screen_w) - X(mw));
    dev = device(ptr<Game>(t, 0x118));
    const int32_t mh = map->GetOriginalHeight(0);
    const float my = F(X(dev->screen_h) - X(mh));
    if (show_map) device(ptr<Game>(t, 0x118))->Blit(map, mx, my, false);

    if (map_on) {
        // 1a. Lying packages.
        const float right = F(X(device(ptr<Game>(t, 0x118))->screen_w) - X(2.0f));  // 0x43c740
        float column = F(X(my) - X(2.0f));
        for (u8* p = nullptr; (p = step(t, 0x18c, p, 0xe8));) {
            if (at<u32>(p, 0xf8)) continue;
            if (at<u8>(ptr<u8>(p, 0x114), 0x11)) continue;
            u32 buf[4];
            const float* pos = vcall<float*>(p, 6, static_cast<void*>(buf));
            float pt[2];
            town_map_point_0x42eab0<X>(t, pt, pos);
            const float u0 = at<float>(t, 0xa0), px = pt[0];
            const float u1 = F(X(u0) + X(at<float>(t, 0xa8)));
            const float v0 = at<float>(t, 0xa4), py = pt[1];
            const float v1 = F(X(v0) + X(at<float>(t, 0xac)));
            const float age = at<float>(p, 0x48);
            if (age > 1.5f) {  // fcomp 0x43cb2c; and 0x4100
                const float w = F((X(u1) - X(u0)) * X(0.4f));  // 0x43c920
                const float h = F((X(v1) - X(v0)) * X(0.4f));
                const float y = F(X(pt[1]) - X(h) * X(0.5f));
                const float x = F(X(pt[0]) - X(w) * X(0.5f));
                device(ptr<Game>(t, 0x118))->BlitStretch(points, x, y, w, h, u0, v0, u1, v1, false);
                continue;
            }
            GtTextureReference* icon = ptr<GtTextureReference>(ptr<u8>(p, 0x114), 0x24);
            if (age > 1.0f) {  // fcomp 0x43c530; and 0x4100
                GtTexture* it = icon->GetTexture();
                const int32_t side = larger_side(it);
                const float k = F(X(64.0f) / X(side));
                const float s = F((X(1.5f) - X(age)) + (X(1.5f) - X(age)));  // fsubr; fadd st, st
                const int32_t w2 = it->GetOriginalWidth(0);
                const float w = F(X(w2) * X(k));
                const int32_t h2 = it->GetOriginalHeight(0);
                const X hk = X(h2) * X(k);
                const X cx = X(right) - X(w) * X(0.5f);
                const float rest = F(X(1.0f) - X(s));
                const float x = F((X(px) - cx) * X(rest) + cx);
                const X cy = X(column) - hk * X(0.5f);
                const float y = F((X(py) - cy) * X(rest) + cy);
                const int32_t w3 = it->GetOriginalWidth(0);
                const float sw = F(X(w3) * X(s) * X(k));
                const int32_t h3 = it->GetOriginalHeight(0);
                const float sh = F(X(h3) * X(s) * X(k));
                const float by = F(X(y) - X(sh) * X(0.5f));
                const float bx = F(X(x) - X(sw) * X(0.5f));
                device(ptr<Game>(t, 0x118))->BlitStretch(it, bx, by, sw, sh, false);
                column = F(X(column) - (X(sh) + X(2.0f)));
            } else {
                GtTexture* it = icon->GetTexture();
                const int32_t side = larger_side(it);
                const float k = F(X(64.0f) / X(side));
                const int32_t w2 = it->GetOriginalWidth(0);
                const float w = F(X(w2) * X(k));
                const int32_t h2 = it->GetOriginalHeight(0);
                const float h = F(X(h2) * X(k));
                const float y = F(X(column) - X(h));
                const float x = F(X(right) - X(w));
                device(ptr<Game>(t, 0x118))->BlitStretch(it, x, y, w, h, false);
                column = F(X(column) - X(66.0f));  // 0x43cb24
            }
        }
        // 1b. The local car's packages' drop points; 1c. the fuel points.
        if (u8* car = ptr<u8>(ptr<Game>(t, 0x118), 0x12d4)) {
            for (u8* p = car_next_package(car, nullptr); p; p = car_next_package(car, p)) {
                if (at<u8>(ptr<u8>(p, 0x114), 0x11)) continue;
                if (package_since_delivery_0x42a350<X>(p) > X(0.0f)) continue;  // fcomp 0x43c500; and 0x4100; je
                float pos[3] = {0.0f, 0.0f, 0.0f};
                if (u8* node = ptr<u8>(ptr<u8>(p, 0x10c), 0x4)) {
                    pos[0] = pux::cc::vfield<float>(node, 0x84);
                    pos[1] = pux::cc::vfield<float>(node, 0x88);
                    pos[2] = pux::cc::vfield<float>(node, 0x8c);
                }
                float pt[2];
                town_map_point_0x42eab0<X>(t, pt, pos);
                const float u0 = at<float>(t, 0xb0), x = pt[0];
                const float u1 = F(X(u0) + X(at<float>(t, 0xb8)));
                const float v0 = at<float>(t, 0xb4), y = pt[1];
                const float v1 = F(X(v0) + X(at<float>(t, 0xbc)));
                if (!(package_since_pickup_0x42a320<X>(p) >= X(5.0f))) {  // PUE1: below or NaN; PT-BR fcomp 0x43c568; test ah, 5; jp
                    const X a = fabs(Fp::sin(package_since_pickup_0x42a320<X>(p) * X(5.0f)));
                    const X s = (a + a) + X(1.0f);
                    const float w = F((X(u1) - X(u0)) * s);
                    const float h = F((X(v1) - X(v0)) * s);
                    const float by = F(X(y) - X(w));
                    device(ptr<Game>(t, 0x118))->BlitStretch(points, x, by, w, h, u0, v0, u1, v1, false);
                } else {
                    const float by = F(X(y) - (X(v1) - X(v0)));
                    device(ptr<Game>(t, 0x118))->Blit(points, x, by, u0, v0, u1, v1, false);
                }
            }
            if (!(at<float>(car, 0x1128) >= 10.0f)) {  // PUE1: below or NaN; PT-BR fcomp 0x43c544; test ah, 5; jp
                const X a = fabs(Fp::sin(X(at<float>(t, 0x4c)) * X(5.0f)));
                const float u0 = at<float>(t, 0xc0), v0 = at<float>(t, 0xc4);
                const float size = F((X(1.0f) + a) * X(0.5f));
                const float blink = F(a);
                const float u1 = F(X(u0) + X(at<float>(t, 0xc8)));
                const float v1 = F(X(v0) + X(at<float>(t, 0xcc)));
                for (u8* f = nullptr; (f = step(t, 0x1c4, f, 0x8));) {
                    package_detail::Spot spot;
                    CcSrtNode* node = ptr<CcSrtNode>(f, 0x4);
                    if (!node) continue;
                    spot.pos = pux::cc::field<CcCoord3d>(node, 0x84);
                    spot.pos.room = node->GetRoom();
                    for (unsigned i = 0; i < 0x2c; i += 4) at<u32>(spot.rest, i) = pux::cc::field<u32>(node, 0x58 + i);
                    at<u32>(spot.rest, 0x2c) = 0, at<u32>(spot.rest, 0x30) = 0, at<u32>(spot.rest, 0x34) = 0;
                    float pt[2];
                    town_map_point_0x42eab0<X>(t, pt, &spot.pos.pos.x);
                    if (fpu::eq_or_unordered(blink, 1.0f)) {  // PUE1: equal or NaN; PT-BR fcomp 0x43c530; test ah, 0x44; jp
                        const float h = F((X(v1) - X(v0)) * X(size));
                        const float w = F((X(u1) - X(u0)) * X(size));
                        const float y = F(X(pt[1]) - X(h) * X(0.5f));
                        const float x = F(X(pt[0]) - X(w) * X(0.5f));
                        device(ptr<Game>(t, 0x118))->BlitStretch(points, x, y, w, h, u0, v0, u1, v1, false);
                    } else {
                        const u32 c = white<X>(blink);
                        const float h = F((X(v1) - X(v0)) * X(size));
                        const float w = F((X(u1) - X(u0)) * X(size));
                        const float y = F(X(pt[1]) - X(h) * X(0.5f));
                        const float x = F(X(pt[0]) - X(w) * X(0.5f));
                        device(ptr<Game>(t, 0x118))->BlitStretch(points, x, y, w, h, u0, v0, u1, v1, colour(c), false);
                    }
                }
            }
        }
    }

    // 2. The cars' arrows and name tags.
    for (u8* c = nullptr; (c = step(t, 0x184, c, 0xe8));) {
        u32 buf[4];
        const float* pos = vcall<float*>(c, 6, static_cast<void*>(buf));
        float pt[2];
        town_map_point_0x42eab0<X>(t, pt, pos);
        float alpha = opacity;
        const float px = pt[0], py = pt[1];
        u8* drv = ptr<u8>(c, 0xf4);
        float u0, v0, u1, v1;
        if (vehicle_is_player_0x432a30(c)) {
            if (!map_on) continue;
            u0 = at<float>(t, 0x80);
            v0 = at<float>(t, 0x84);
            u1 = F(X(u0) + X(at<float>(t, 0x88)));
            alpha = 1.0f;
            v1 = F(X(v0) + X(at<float>(t, 0x8c)));
        } else {
            if (!others) continue;
            u0 = at<float>(t, 0x90);
            v0 = at<float>(t, 0x94);
            u1 = F(X(u0) + X(at<float>(t, 0x98)));
            v1 = F(X(v0) + X(at<float>(t, 0x9c)));
        }
        u32 rbuf[11];
        const float* rot = vcall<float*>(c, 8, static_cast<void*>(rbuf));
        float d0 = rot[6], d1 = rot[7];
        const float d2 = rot[8];
        X b;
        if (at<u8>(t, 0x13a)) {
            if (at<u8>(t, 0x139)) d1 = F(Fp::neg(X(d2)));
            else d1 = d2;
            b = X(d0);
            if (at<u8>(t, 0x138)) b = Fp::neg(b);
            d0 = d1;
        } else {
            if (at<u8>(t, 0x139)) d0 = F(Fp::neg(X(d0)));
            b = X(d2);
            if (at<u8>(t, 0x138)) b = Fp::neg(b);
        }
        X a = X(d0);
        const X len2 = a * a + b * b;
        if (!fpu::eq_or_unordered(len2, X(1.0f))) {  // PUE1: equal or NaN skips; PT-BR fcom 0x43c530; test ah, 0x44; jnp
            const X inv = X(1.0f) / Fp::sqrt(len2);
            a = a * inv;
            b = b * inv;
        }
        float ty, hw;
        if (fpu::eq_or_unordered(alpha, 1.0f)) {  // PUE1: equal or NaN; PT-BR fcomp 0x43c530; test ah, 0x44; jp
            ty = F(X(py) - (X(v1) - X(v0)) * X(0.5f));
            hw = F((X(u1) - X(u0)) * X(0.5f));
            const float angle = F(Fp::atan2(Fp::neg(b), Fp::neg(a)));
            const float tx = F(X(px) - X(hw));
            device(ptr<Game>(t, 0x118))->BlitRotate(points, tx, ty, u0, v0, u1, v1, angle, false);
        } else {
            const u32 col = white<X>(alpha);
            ty = F(X(py) - (X(v1) - X(v0)) * X(0.5f));
            hw = F((X(u1) - X(u0)) * X(0.5f));
            const float angle = F(Fp::atan2(Fp::neg(b), Fp::neg(a)));
            const float tx = F(X(px) - X(hw));
            device(ptr<Game>(t, 0x118))->BlitRotate(points, tx, ty, u0, v0, u1, v1, angle, colour(col), false);
        }
        if (!player_is_local_0x42b430(drv) || vehicle_is_player_0x432a30(c)) {
            if (player_is_local_0x42b430(drv)) continue;
        }
        if (at<u8>(drv, 0x18)) continue;
        ptr<GtFont>(ptr<Game>(t, 0x118), 0x1640)->SetColor(colour(white<X>(alpha)));
        char* name = player_name_0x42b4f0(drv);
        const X h = X(gtfont_string_height(ptr<GtFont>(ptr<Game>(t, 0x118), 0x1640), player_name_0x42b4f0(drv)));
        const float y = F(X(int32_t(ftol<X>(X(ty) - h * X(0.5f)))));
        const float x = F(X(int32_t(ftol<X>(X(px) + X(hw)))));
        ptr<GtFont>(ptr<Game>(t, 0x118), 0x1640)->Print(x, y, name);
    }

    // 3. The message.
    const int32_t kind = at<int32_t>(t, 0x78);
    if (!kind) return;
    char* msg = nullptr;
    int32_t n = 0;
    float pts[kMaxPoints][2];
    switch (kind) {
    case 1: {
        for (u8* p = nullptr; (p = step(t, 0x18c, p, 0xe8));) {
            if (at<u32>(p, 0xf8)) continue;
            if (!at<u8>(ptr<u8>(p, 0x114), 0x11)) continue;
            u32 buf[4];
            float pt[2];
            add_point(pts, n, town_map_point_0x42eab0<X>(t, pt, vcall<float*>(p, 6, static_cast<void*>(buf))));
            ++n;
        }
        if (n > 1) msg = text(ptr<Game>(t, 0x118), 0x5b);
        else if (n == 1) msg = text(ptr<Game>(t, 0x118), 0x5c);
        n = 0;
        break;
    }
    case 2:
        if (u8* car = ptr<u8>(ptr<Game>(t, 0x118), 0x12d4)) {
            u32 buf[4];
            float pt[2];
            add_point(pts, 0, town_map_point_0x42eab0<X>(t, pt, vcall<float*>(car, 6, static_cast<void*>(buf))));
            n = 1;
        }
        msg = text(ptr<Game>(t, 0x118), 0x5d);
        break;
    case 3:
        for (u8* c = nullptr; (c = step(t, 0x184, c, 0xe8));) {
            if (vehicle_is_player_0x432a30(c)) continue;
            u32 buf[4];
            float pt[2];
            add_point(pts, n, town_map_point_0x42eab0<X>(t, pt, vcall<float*>(c, 6, static_cast<void*>(buf))));
            ++n;
        }
        if (n > 1) msg = text(ptr<Game>(t, 0x118), 0x5e);
        else if (n == 1) msg = text(ptr<Game>(t, 0x118), 0x5f);
        else return;
        break;
    case 4:
        for (u8* p = nullptr; (p = step(t, 0x18c, p, 0xe8));) {
            if (at<u32>(p, 0xf8)) continue;
            if (at<u8>(ptr<u8>(p, 0x114), 0x11)) continue;
            if (!(at<float>(p, 0x48) >= 2.0f)) continue;  // PUE1: test ah, 1; jne: below or NaN; PT-BR fcomp 0x43c740; test ah, 5; jnp
            u32 buf[4];
            float pt[2];
            add_point(pts, n, town_map_point_0x42eab0<X>(t, pt, vcall<float*>(p, 6, static_cast<void*>(buf))));
            ++n;
        }
        if (n > 1) msg = text(ptr<Game>(t, 0x118), 0x60);
        else if (n == 1) msg = text(ptr<Game>(t, 0x118), 0x61);
        else msg = text(ptr<Game>(t, 0x118), 0x62);
        break;
    case 5: {
        u8* car = ptr<u8>(ptr<Game>(t, 0x118), 0x12d4);
        if (!car) return;
        u8* p = car_next_package(car, nullptr);
        if (!p) return;
        for (; p; p = car_next_package(ptr<u8>(ptr<Game>(t, 0x118), 0x12d4), p)) {
            if (at<u8>(ptr<u8>(p, 0x114), 0x11)) continue;
            u8* drop = ptr<u8>(p, 0x10c);
            if (!drop) continue;
            float pos[3] = {0.0f, 0.0f, 0.0f};
            if (u8* node = ptr<u8>(drop, 0x4)) {
                pos[0] = pux::cc::vfield<float>(node, 0x84);
                pos[1] = pux::cc::vfield<float>(node, 0x88);
                pos[2] = pux::cc::vfield<float>(node, 0x8c);
            }
            float pt[2];
            add_point(pts, n, town_map_point_0x42eab0<X>(t, pt, pos));
            ++n;
        }
        if (n > 1) msg = text(ptr<Game>(t, 0x118), 0x63);
        else if (n == 1) msg = text(ptr<Game>(t, 0x118), 0x64);
        else return;
        break;
    }
    case 6: {
        u8* car = ptr<u8>(ptr<Game>(t, 0x118), 0x12d4);
        if (!car) return;
        if (at<float>(car, 0x1128) >= 10.0f) return;  // PUE1: below or NaN goes on; PT-BR fcomp 0x43c544; test ah, 5; jp
        for (u8* f = nullptr; (f = step(t, 0x1c4, f, 0x8));) {
            package_detail::Spot spot;
            CcSrtNode* node = ptr<CcSrtNode>(f, 0x4);
            if (!node) continue;
            spot.pos = pux::cc::field<CcCoord3d>(node, 0x84);
            spot.pos.room = node->GetRoom();
            for (unsigned i = 0; i < 0x2c; i += 4) at<u32>(spot.rest, i) = pux::cc::field<u32>(node, 0x58 + i);
            at<u32>(spot.rest, 0x2c) = 0, at<u32>(spot.rest, 0x30) = 0, at<u32>(spot.rest, 0x34) = 0;
            float pt[2];
            add_point(pts, n, town_map_point_0x42eab0<X>(t, pt, &spot.pos.pos.x));
            ++n;
        }
        u32 id;
        if (fpu::eq_or_unordered(at<float>(car, 0x1128), 0.0f)) {  // PUE1: equal or NaN; PT-BR fcomp 0x43c500; test ah, 0x44; jp
            if (!(at<float>(ptr<u8>(car, 0xf4), 0x4c) >= 0.5f)) {  // PUE1: below or NaN; PT-BR fcomp 0x43c50c; test ah, 5; jp
                if (vehicle_package_count_0x437070(car) > 1) id = 0x65;
                else if (vehicle_package_count_0x437070(car) == 1) id = 0x66;
                else id = 0x67;
            } else {
                id = n > 1 ? 0x68 : 0x69;
            }
        } else {
            id = n > 1 ? 0x6a : 0x6b;
        }
        msg = text(ptr<Game>(t, 0x118), id);
        break;
    }
    default:
        return;
    }
    if (!msg) return;

    g = ptr<Game>(t, 0x118);
    GtFont* font = ptr<GtFont>(g, 0x163c);
    if (int32_t(at<u32>(g, 0x54)) < 1) font = ptr<GtFont>(ptr<Game>(t, 0x118), 0x1640);
    const float left = F(X(mx) + X(10.0f));  // 0x43c544
    const float top = F(X(my) + X(10.0f));
    float w = F(X(gtfont_string_width(font, msg)));
    const X h = X(gtfont_string_height(font, msg));
    const int32_t time = at<int32_t>(t, 0x7c);
    float scale = 1.0f, fade = 1.0f;
    if (time <= 0) return;
    if (time < 50000) {
        const i64 d = i64(50000) - i64(time);
        const X v = X(1.0f) - X(d) * X(2e-5f);  // 0x43c574, 0x43c530
        scale = F(v);
        fade = F(v);
    }
    w = F(X(scale) * X(w));
    const float hs = F(X(scale) * h);
    GtVertex a, b;
    const X off = X(scale) * X(4.0f);  // 0x43c508
    const X ax = X(left) - off;
    a.projected = 0;
    a.a = 0.49803922f;  // 0x3efefeff: 127 / 255
    a.r = 1.0f, a.g = 1.0f, a.b = 1.0f;
    a.z = 0.0f;
    const float tx = F(ax);
    a.sx = F(ax);
    a.rhw = 1.0f;
    b.projected = 0;
    b.a = 0.49803922f;
    b.r = 1.0f, b.g = 1.0f, b.b = 1.0f;
    const X ay = X(top) - off;
    const float ty = F(ay);
    a.sy = F(ay);
    b.z = 0.0f;
    b.rhw = 1.0f;
    GtBatchMaterial m;
    m.gouraud = 0;
    m.alpha = GT_ALPHA_BLEND;
    m.texture = nullptr;
    m.unknown_c = 0;
    device(ptr<Game>(t, 0x118))->Begin(&m, 2, 2);  // lines
    for (int32_t i = 0; i < n; ++i) {
        b.sx = pts[i < kMaxPoints ? i : kMaxPoints - 1][0];
        b.sy = pts[i < kMaxPoints ? i : kMaxPoints - 1][1];
        device(ptr<Game>(t, 0x118))->DrawLine(&a, &b);
    }
    device(ptr<Game>(t, 0x118))->End();
    const X pad = X(scale) * X(8.0f);  // 0x43c940
    const float bh = F(X(hs) + pad);
    const float bw = F(X(w) + pad);
    const float by = F(X(top) - X(bh));
    const float bx = F(X(left) - X(bw));
    CcColorInt box;
    word_set_0x416cb0(&box, u32(ftol<X>(X(fade) * X(127.0f))) << 24);  // 0x43c77c
    device(ptr<Game>(t, 0x118))->Fill(box, bx, by, bw, bh, GT_ALPHA_BLEND, false);
    font->SetColor(colour(white<X>(fade)));
    if (!fpu::eq_or_unordered(scale, 1.0f)) font->subpixel = true;  // PUE1: equal or NaN skips; PT-BR fcomp 0x43c530; test ah, 0x44; jnp
    font->halign = GTFONTALIGN(2);
    font->valign = GTFONTALIGN(2);
    font->scale = scale;
    font->Print(tx, ty, msg);
}

}  // namespace pux::pue1::game
