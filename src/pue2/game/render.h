// The game's frame render and each game mode's render function, ported
// from the assembly (docs/game/pickup-exe.md, "Frame rendering, HUD & frontend
// screens", "Game modes"; docs/engine/engine-cc.md, the frame: render lists, then
// the HUD). The menus and frontend screens are another area's (pending).
// Callees not ported yet: pending/present.def.
#pragma once

#include "cc/camera.h"
#include "cc/gtdevice.h"
#include "cc/gttexture.h"
#include "game/camera.h"
#include "game/crt.h"
#include "game/exe.h"
#include "game/fpu.h"
#include "game/hud.h"
#include "game/lang.h"
#include "game/leaf.h"
#include "game/messages.h"
#include "game/package.h"
#include "game/pending.h"
#include "game/vehicle.h"

namespace pux::pue2::game {

// ---- the game modes' render functions (0x4057f0, 0x405e10, 0x406ce0, 0x407a90) ----
//
// Each draws the scene through the game's camera (+0x12ec) and device
// (+0x12e8), then the mode's HUD text with the game's fonts. Game fields
// they read: +0x74 settings (0x40eda0: the HUD layout, < 1 small, >= 1
// large with portraits), +0x94 frontend object (+0x44 byte: shown),
// +0x10e0 i64 game time (10 µs ticks), +0x10f0 f32 seconds, +0x1110 i64
// race clock, +0x1130 countdown state (1 counting), +0x1138 i64 countdown
// ticks, +0x1150 i64 ticks (Thunder Race), +0x1158 byte (alarm sound
// played), +0x1178 laps, +0x11e4 / +0x11e8 / +0x11ec / +0x11f0 / +0x11f4
// HUD images (GtTextureReference), +0x12ae byte backdrop off, +0x12c4
// language table, +0x12c8 town, +0x12e0 the local car, +0x161d byte HUD
// shown, +0x164c / +0x1654 / +0x1658 fonts (GtFont), +0x1680 a sound.
// A player (the game's list +0x1230, next +0x04; or a ranking's, next
// +0x0c): +0x3c portrait (+0x14 its GtTextureReference), +0x44 car (0:
// out), +0x48 i32 race result ticks (Thunder Race: bomb time left), +0x4c
// f32 money, +0x58 i32, +0x5c laps done, +0x60 lap time, +0x64 best lap
// (0x7fffffff: none), +0x68 race time (Formula Express). A car: +0xf0
// vehicle record (+0x48 package capacity), +0xf4 its player, +0xfc carried
// packages (0x436d70 counts them, 0x436d90 walks them), +0x12c i32 turbo,
// +0x160 byte carrying, +0x1248 its model node. The town: +0x58 backdrop
// node, +0x64 room of the direction markers, +0x70 / +0x74 direction
// marker instances, +0x170 turbo image.

namespace render_detail {

// The sequence each mode's render starts with (inlined in the original):
// no backdrop (town +0x58), or the backdrop off (+0x12ae: hidden), and the
// device clears; otherwise the backdrop shown at the camera's world
// position (no clear). Then the camera renders the scene with the world
// room (docs/engine/engine-scene.md, "Per-frame flow").
inline void scene(Game* g, bool world) {
    u8* town = ptr<u8>(g, 0x12b0);
    if (CcSrtNode* b = ptr<CcSrtNode>(town, 0x58)) {
        if (at<u8>(g, 0x1296)) {
            b->Hide(true);
            ptr<GtDevice>(g, 0x12cc)->Clear();
        } else {
            CcCamera* cam = ptr<CcCamera>(g, 0x12d0);
            cam->GetWorldRelation();
            b->Unhide(true);
            b = ptr<CcSrtNode>(ptr<u8>(g, 0x12b0), 0x58);
            b->pos = ptr<CcCamera>(g, 0x12d0)->world.t;
            ptr<CcSrtNode>(ptr<u8>(g, 0x12b0), 0x58)->NotifyChange();
        }
    } else {
        ptr<GtDevice>(g, 0x12cc)->Clear();
    }
    ptr<CcCamera>(g, 0x12d0)->SetDevice(ptr<GtDevice>(g, 0x12cc));
    ptr<CcCamera>(g, 0x12d0)->Render(world);
}

// The inlined divisions of an i32 tick count (magic multiplications, signed,
// truncating): hundredths (t / 1000 % 100), seconds (t / 100000 % 60),
// minutes (t / 6000000 % 24).
inline int32_t hundredths(int32_t t) { return t / 1000 % 100; }
inline int32_t seconds(int32_t t) { return t / 100000 % 60; }
inline int32_t minutes(int32_t t) { return t / 6000000 % 24; }

inline GtFont* font(Game* g, unsigned off) { return ptr<GtFont>(g, off); }
inline void align(GtFont* f, int h, int v) {
    f->halign = GTFONTALIGN(h);
    f->valign = GTFONTALIGN(v);
}
inline char* text(Game* g, u32 id) { return lang_get_0x411850(ptr<u8>(g, 0x12ac), id); }
inline char* fmt(u32 addr) { return exe::ptr<char>(addr); }

// The position slot 6 of a body writes (CcPosition, 0x10).
inline const float* body_pos(void* o, u32* out) { return vcall<float*>(o, 6, static_cast<void*>(out)); }

// sqrt((dz dz + dy dy) + dx dx) of b - a, unrounded (fsqrt in ST(0)).
template <class X>
inline X dist(const float* b, const float* a) {
    const X dx = X(b[0]) - X(a[0]);
    const X dy = X(b[1]) - X(a[1]);
    const X dz = X(b[2]) - X(a[2]);
    return pux::cc::Fpu<X>::sqrt((dz * dz + dy * dy) + dx * dx);
}

// The pulsing colour of a running bomb timer (Thunder Race): 0xffff0000
// with blue and green |sin(seconds x 5)| x 255 (0x43c580, 0x43c578: a
// double), truncated.
template <class X>
inline u32 pulse(Game* g) {
    using Fp = pux::cc::Fpu<X>;
    X v = Fp::trig_mul(X(255.0), Fp::sin_t(X(at<float>(g, 0x10e8)) * X(5.0f)));
    if (v < X(0)) v = -v;  // fabs
    const u8 b = u8(msg_detail::ftol<X>(v));
    return 0xffff0000u | (u32(b) << 8) | b;
}

}  // namespace render_detail

// 0x4057f0 (game): mode 4 (attract demo): the scene; while the game time in
// ms (0x43b4b0 _alldiv by 100) modulo 1000 (0x43b3f0 _allrem) is below
// 500, text 0x7d centred at the top (font +0x1654); with the large layout,
// the image +0x11f4 at the bottom right corner.
template <class X>
void mode4_render_0x4057f0(Game* g) {
    using namespace render_detail;
    scene(g, true);
    const i64 ms = at<i64>(g, 0x10d8) / 100;
    if (ms % 1000 < 500) {
        GtFont* f = font(g, 0x1634);
        align(f, 1, 0);
        char* s = text(g, 0x7b);
        f->Print(F(X(ptr<GtDevice>(g, 0x12cc)->screen_w) * X(0.5f)), 0.0f, s);  // 0x43c524
    }
    if (!ptr<GtTextureReference>(g, 0x11e8)) return;
    if (int32_t(config_get_24_0x40eda0(ptr<u8>(g, 0x68))) < 1) return;
    GtTexture* t = ptr<GtTextureReference>(g, 0x11e8)->GetTexture();
    if (!t) return;
    const int32_t w = t->GetOriginalWidth(0);
    GtDevice* d = ptr<GtDevice>(g, 0x12cc);
    const int32_t x = d->mode_w - w;
    const int32_t h = t->GetOriginalHeight(0);
    const int32_t y = d->mode_h - h;
    d->Blit(t, float(x), float(y), false);
}

// 0x405e10 (game): mode 1 (Delivery Express): the scene, the direction
// marker towards the nearest target, the ranking with money, the race
// clock and the local driver's money.
//   Target (with a local car +0x12e0 and the HUD +0x161d): not carrying
//   (car +0x160 == 0), the nearest package lying free (+0xf8 == 0) whose
//   type +0x114 has +0x11 set, from the car's model node; carrying, while
//   the car has room (0x436d70 < the record's +0x48), the nearest free
//   package whose type has +0x11 clear, and then the drop point (+0x10c)
//   of each carried package (type +0x11 clear, not delivered: 0x42a100 <=
//   0). Distances sqrt((dz dz + dy dy) + dx dx), taken when strictly
//   smaller (from FLT_MAX). The marker (town +0x70 when not carrying and
//   set, else +0x74): 0.45 up and 1 ahead of the camera, turned about y
//   by atan2(dx, dz) towards the target, drawn alone in the marker room
//   (town +0x64) with the camera's FOV 70, the camera's room restored.
template <class X>
void mode1_render_0x405e10(Game* g) {
    using namespace render_detail;
    scene(g, true);
    u8* town = ptr<u8>(g, 0x12b0);
    if (CcSrtNode* n = ptr<CcSrtNode>(town, 0x70)) n->Hide(true);
    if (CcSrtNode* n = ptr<CcSrtNode>(ptr<u8>(g, 0x12b0), 0x74)) n->Hide(true);
    if (u8* car = ptr<u8>(g, 0x12c8)) {
        if (!at<u8>(g, 0x1601)) return;
        town = ptr<u8>(g, 0x12b0);
        CcSrtNode* marker = ptr<CcSrtNode>(town, 0x74);
        float best = 3.40282346638528859812e+38f;  // 0x7f7fffff
        float target[3];
        u32 buf[4], buf2[4], buf3[4];
        bool search = true;
        if (!at<u8>(car, 0x160)) {
            if (CcSrtNode* n = ptr<CcSrtNode>(town, 0x70)) marker = n;
            u8* p = town_next_package_0x42cf90(town, nullptr);
            if (!p) search = false;  // straight to the ranking (the same outcome)
            for (; p; p = town_next_package_0x42cf90(ptr<u8>(g, 0x12b0), p)) {
                if (at<u32>(p, 0xf8)) continue;
                if (!at<u8>(ptr<u8>(p, 0x114), 0x11)) continue;
                const float* from = &ptr<CcSrtNode>(ptr<u8>(g, 0x12c8), 0x1248)->world.t.x;
                const float* q = body_pos(p, buf);
                const X d = dist<X>(q, from);
                const float df = F(d);
                if (!(d < X(best))) continue;  // fcomp; test ah, 5; jp
                const float* r = body_pos(p, buf2);
                target[0] = r[0], target[1] = r[1], target[2] = r[2];
                best = df;
            }
        } else {
            if (vehicle_package_count_0x436d70(car) < at<int32_t>(ptr<u8>(ptr<u8>(g, 0x12c8), 0xf0), 0x48)) {
                for (u8* p = town_next_package_0x42cf90(ptr<u8>(g, 0x12b0), nullptr); p;
                     p = town_next_package_0x42cf90(ptr<u8>(g, 0x12b0), p)) {
                    if (at<u32>(p, 0xf8)) continue;
                    if (at<u8>(ptr<u8>(p, 0x114), 0x11)) continue;
                    const float* c = body_pos(ptr<u8>(g, 0x12c8), buf2);
                    const float* q = body_pos(p, buf);
                    const X d = dist<X>(q, c);
                    const float df = F(d);
                    if (!(d < X(best))) continue;
                    const float* r = body_pos(p, buf3);
                    target[0] = r[0], target[1] = r[1], target[2] = r[2];
                    best = df;
                }
            }
            if (vehicle_package_count_0x436d70(ptr<u8>(g, 0x12c8)) > 0) {
                for (u8* q = static_cast<u8*>(vehicle_next_package_0x436d90(ptr<u8>(g, 0x12c8), nullptr)); q;
                     q = static_cast<u8*>(vehicle_next_package_0x436d90(ptr<u8>(g, 0x12c8), q))) {
                    if (at<u8>(ptr<u8>(q, 0x114), 0x11)) continue;
                    if (package_since_delivery_0x42a100<X>(q) > X(0.0f)) continue;  // 0x43c518; fcomp; and 0x4100
                    const float* c = body_pos(ptr<u8>(g, 0x12c8), buf3);
                    const float cp[3] = {c[0], c[1], c[2]};
                    const float* m = &marker_pos_0x4300a0(ptr<u8>(q, 0x10c))->x;
                    const X d = dist<X>(m, cp);
                    const float df = F(d);
                    if (!(d < X(best))) continue;
                    m = &marker_pos_0x4300a0(ptr<u8>(q, 0x10c))->x;
                    target[0] = m[0], target[1] = m[1], target[2] = m[2];
                    best = df;
                }
            }
        }
        // fcomp FLT_MAX (0x43c568); test ah, 0x44; jnp: skipped only when equal.
        if (search && !(X(best) == X(3.40282346638528859812e+38f)) && marker) {
            const float* c = body_pos(ptr<u8>(g, 0x12c8), buf3);
            const float dx = F(X(target[0]) - X(c[0]));
            const float dz = F(X(target[2]) - X(c[2]));
            CcCamera* cam = ptr<CcCamera>(g, 0x12d0);
            cam->GetWorldRelation();
            ptr<CcCamera>(g, 0x12d0)->SetFov(70.0f);  // 0x428c0000
            marker->SetMatrixRotation();
            marker->pos.x = 0.0f;
            marker->pos.y = 0.45f;  // 0x3ee66666
            marker->pos.z = 1.0f;
            const float* m = ptr<CcCamera>(g, 0x12d0)->world.m;
            const X px = X(marker->pos.x), py = X(marker->pos.y), pz = X(marker->pos.z);
            const X ny = (X(m[7]) * pz + X(m[4]) * py) + X(m[1]) * px;
            const X nz = (X(m[8]) * pz + X(m[5]) * py) + X(m[2]) * px;
            const X nx = (X(m[6]) * pz + X(m[3]) * py) + px * X(m[0]);
            marker->pos.x = F(nx);
            marker->pos.y = F(ny);
            marker->pos.z = F(nz);
            const CcCoord3d& t = ptr<CcCamera>(g, 0x12d0)->world.t;
            marker->pos.x = F(X(t.x) + X(marker->pos.x));
            marker->pos.y = F(X(t.y) + X(marker->pos.y));
            marker->pos.z = F(X(t.z) + X(marker->pos.z));
            marker->rot.Reset();
            marker->rot.RotateByYAxis(F(pux::cc::Fpu<X>::atan2(X(dx), X(dz))));
            marker->NotifyChange();
            marker->Unhide(true);
            CcRoom* room = ptr<CcCamera>(g, 0x12d0)->GetRoom();
            ptr<CcCamera>(g, 0x12d0)->SetRoom(ptr<CcRoom>(ptr<u8>(g, 0x12b0), 0x64));
            ptr<CcCamera>(g, 0x12d0)->Render(false);
            ptr<CcCamera>(g, 0x12d0)->SetRoom(room);
        }
    }
    if (!at<u8>(g, 0x1601)) return;
    // The ranking by money (0x41ba80): name and money, small (font +0x164c,
    // x 2, rows of 27 from 47) or large (portrait at x 2, text at x 36,
    // rows of 34 from 51).
    int32_t i = 0;
    for (u8* p = game_rank_0x41ba80(g); p; p = ptr<u8>(p, 0xc), ++i) {
        GtFont* f = font(g, 0x162c);
        if (int32_t(config_get_24_0x40eda0(ptr<u8>(g, 0x68))) < 1) {
            const float y = F(X(i) * X(27.0f) + X(47.0f));  // 0x43c564, 0x43c560
            char* name = player_name_0x42b2a0(p);
            f->Printf(2.0f, F(X(y) - X(10.0f)), name);  // 0x43c55c; the name as the format
            const int32_t money = int32_t(msg_detail::ftol<X>(X(at<float>(p, 0x4c))));
            font(g, 0x162c)->Printf(2.0f, y, fmt(0x440084), money);  // "%d"
        } else {
            const float y = F(X(i) * X(34.0f) + X(51.0f));  // 0x43c558, 0x43c554
            if (u8* portrait = ptr<u8>(p, 0x3c)) {
                const float py = F(X(y) - X(16.0f));  // 0x43c550
                GtTexture* t = ptr<GtTextureReference>(portrait, 0x14)->GetTexture();
                ptr<GtDevice>(g, 0x12cc)->Blit(t, 2.0f, py, false);
            }
            char* name = player_name_0x42b2a0(p);
            font(g, 0x162c)->Printf(36.0f, F(X(y) - X(10.0f)), name);
            const int32_t money = int32_t(msg_detail::ftol<X>(X(at<float>(p, 0x4c))));
            font(g, 0x162c)->Printf(36.0f, y, fmt(0x440084), money);
        }
    }
    // The race clock (+0x1110, at least 0) at the top right, "%02d:%02d"
    // (minutes modulo 24, seconds), over the image +0x11e4; the local
    // driver's money over the image +0x11e8 at the top left.
    GtFont* f = font(g, 0x1638);
    if (int32_t(config_get_24_0x40eda0(ptr<u8>(g, 0x68))) < 1) f = font(g, 0x162c);
    i64 t = at<i64>(g, 0x1108);
    if (t < 0) t = 0;
    if (GtTexture* tex = ptr<GtTextureReference>(g, 0x11d8)->GetTexture()) {
        GtDevice* d = ptr<GtDevice>(g, 0x12cc);
        d->Blit(tex, F(X(d->screen_w) - X(32.0f)), 0.0f, false);  // 0x43c54c
    }
    align(f, 2, 1);
    const int32_t secs = int32_t(t / 100000 % 60);     // 0x43b4b0, 0x43b3f0
    const int32_t mins = int32_t(t / 6000000 % 24);
    f->Printf(F(X(ptr<GtDevice>(g, 0x12cc)->mode_w) - X(32.0f)), 16.0f, fmt(0x440078), mins, secs);
    if (u8* car = ptr<u8>(g, 0x12c8)) {
        u8* driver = ptr<u8>(car, 0xf4);
        if (GtTexture* tex = ptr<GtTextureReference>(g, 0x11dc)->GetTexture()) ptr<GtDevice>(g, 0x12cc)->Blit(tex, 0.0f, 0.0f, false);
        align(f, 0, 1);
        const int32_t money = int32_t(msg_detail::ftol<X>(X(at<float>(driver, 0x4c))));
        f->Printf(32.0f, 16.0f, fmt(0x440084), money);
    }
}

// 0x406ce0 (game): mode 3 (Thunder Race): the scene, the players with their
// bomb time "%s (%02d:%02d)" (pulsing while it runs, grey when out), the
// winner (text 0x33) when one player is left, the holder of the bomb (text
// 0x36 for the local player, 0x34 with a name) while +0x58 < 500000, text
// 0x35 for the first 3 s, the local driver's bomb time over the image
// +0x11ec, and under 1 s left the alarm (sound +0x1680, once: +0x1158) and
// the image +0x11f0 centred, its size and alpha by (1 - t)^3.
template <class X>
void mode3_render_0x406ce0(Game* g) {
    using namespace render_detail;
    scene(g, true);
    if (!at<u8>(g, 0x1601)) return;
    int32_t i = 0;
    u8* p = game_next_player_0x41be00(g, nullptr);
    for (; p; ++i, p = game_next_player_0x41be00(g, p)) {
        const bool small = int32_t(config_get_24_0x40eda0(ptr<u8>(g, 0x68))) < 1;
        float y;
        float x;
        if (small) {
            y = F(X(i) * X(29.0f) + X(19.0f));  // 0x43c588, 0x43c584
            x = 2.0f;
        } else {
            y = F(X(i) * X(34.0f) + X(19.0f));  // 0x43c558
            if (u8* portrait = ptr<u8>(p, 0x3c)) {
                const float py = F(X(y) - X(16.0f));  // 0x43c550
                GtTexture* t = ptr<GtTextureReference>(portrait, 0x14)->GetTexture();
                ptr<GtDevice>(g, 0x12cc)->Blit(t, 2.0f, py, false);
            }
            x = 36.0f;
        }
        if (at<int32_t>(p, 0x48) > 0) {
            font(g, 0x162c)->SetColor(CcColorInt{pulse<X>(g)});
            const int32_t t = at<int32_t>(p, 0x48);
            const int32_t secs = seconds(t);
            const int32_t mins = minutes(t);
            char* name = player_name_0x42b2a0(p);
            font(g, 0x162c)->Printf(x, F(X(y) - X(10.0f)), fmt(0x440088), name, mins, secs);  // 0x43c55c
        } else {
            if (!at<u32>(p, 0x44)) font(g, 0x162c)->SetColor(CcColorInt{0xff7f7f7fu});
            char* name = player_name_0x42b2a0(p);
            font(g, 0x162c)->Print(x, F(X(y) - X(10.0f)), name);
        }
    }
    // The players still in (+0x44): one left wins.
    int32_t n = 0;
    u8* last = nullptr;
    for (p = game_next_player_0x41be00(g, nullptr); p; p = game_next_player_0x41be00(g, p))
        if (at<u32>(p, 0x44)) last = p, ++n;
    if (n == 1 && last) {
        GtFont* f = font(g, 0x1634);
        f->scale = 1.5f;  // 0x3fc00000
        align(font(g, 0x1634), 1, 1);
        GtDevice* d = ptr<GtDevice>(g, 0x12cc);
        char* name = player_name_0x42b2a0(last);
        char* s = text(g, 0x31);
        const float cy = F(X(d->screen_h) * X(0.5f));  // 0x43c524
        const float cx = F(X(d->screen_w) * X(0.5f));
        font(g, 0x1634)->Printf(cx, cy, s, name);
    }
    // The first player with a bomb time (+0x48 > 0).
    u8* holder = game_next_player_0x41be00(g, nullptr);
    while (holder && !(at<int32_t>(holder, 0x48) > 0)) holder = game_next_player_0x41be00(g, holder);
    if (holder && at<int32_t>(holder, 0x58) < 500000) {
        GtFont* f = font(g, 0x1634);
        if (int32_t(config_get_24_0x40eda0(ptr<u8>(g, 0x68))) < 1) f = font(g, 0x162c);
        align(f, 1, 1);
        const bool local = player_is_local_0x42b1e0(holder);
        GtDevice* d = ptr<GtDevice>(g, 0x12cc);
        if (local) {
            char* s = text(g, 0x34);
            const float cy = F(X(d->screen_h) * X(0.5f));
            const float cx = F(X(d->screen_w) * X(0.5f));
            f->Printf(cx, cy, s);
        } else {
            char* name = player_name_0x42b2a0(holder);
            char* s = text(g, 0x32);
            const float cy = F(X(d->screen_h) * X(0.5f));
            const float cx = F(X(d->screen_w) * X(0.5f));
            f->Printf(cx, cy, s, name);
        }
    }
    GtFont* f = font(g, 0x1634);
    if (int32_t(config_get_24_0x40eda0(ptr<u8>(g, 0x68))) < 1) f = font(g, 0x162c);
    if (n > 1 && !holder) {
        // fild qword +0x1150; fmul 1e-5 (0x43c540); below 3.0 (0x43c574).
        if (X(ticks_to_seconds<X>(at<i64>(g, 0x1148))) < X(3.0f)) {
            align(f, 1, 1);
            GtDevice* d = ptr<GtDevice>(g, 0x12cc);
            char* s = text(g, 0x33);
            const float cy = F(X(d->screen_h) * X(0.5f));
            const float cx = F(X(d->screen_w) * X(0.5f));
            f->Printf(cx, cy, s);
            return;
        }
    }
    if (u8* car = ptr<u8>(g, 0x12c8)) {
        const int32_t left = at<int32_t>(ptr<u8>(car, 0xf4), 0x48);
        if (left > 0) {
            i64 t = left;
            if (t < 0) t = 0;
            align(f, 2, 1);
            const int32_t secs = int32_t(t / 100000 % 60);  // 0x43b4b0, 0x43b3f0
            const int32_t mins = int32_t(t / 6000000 % 24);
            f->Printf(F(X(ptr<GtDevice>(g, 0x12cc)->mode_w) - X(32.0f)), 16.0f, fmt(0x440078), mins, secs);  // 0x43c54c
            if (GtTexture* tex = ptr<GtTextureReference>(g, 0x11e0)->GetTexture()) {
                GtDevice* d = ptr<GtDevice>(g, 0x12cc);
                d->Blit(tex, F(X(d->screen_w) - X(32.0f)), 0.0f, false);
            }
        }
    }
    if (!holder) return;
    if (at<int32_t>(holder, 0x48) >= 100000) return;
    if (!at<u8>(g, 0x1150)) {
        fn_0x409390(ptr<u8>(g, 0x1660), 1.0f, 1.0f, 0);
        at<u8>(g, 0x1150) = 1;
    }
    // 1 - t x 1e-5 (fild; fmul qword 0x43c540; fsubr 0x43c548), cubed.
    const X a = X(1.0f) - X(ticks_to_seconds<X>(i64(at<int32_t>(holder, 0x48))));
    const float k = F((a * a) * a);
    const float size = F(X(k) * X(25.0f));  // 0x43c570
    GtTexture* t = ptr<GtTextureReference>(g, 0x11e4)->GetTexture();
    if (!t) return;
    const int32_t w = t->GetOriginalWidth(0);
    const float ws = F(X(w) * X(size));
    const int32_t h = t->GetOriginalHeight(0);
    const float hs = F(X(h) * X(size));
    const u32 alpha = u32(msg_detail::ftol<X>(X(k) * X(255.0f))) << 24;  // 0x43c56c
    GtDevice* d = ptr<GtDevice>(g, 0x12cc);
    const float y = F(X(d->screen_h) * X(0.5f) - X(hs) * X(0.5f));
    const float x = F(X(d->screen_w) * X(0.5f) - X(ws) * X(0.5f));
    d->BlitStretch(t, x, y, ws, hs, CcColorInt{alpha | 0xffffffu}, false);
}

// 0x407a90 (game): mode 2 (Formula Express): the scene, the race order
// (0x41bba0) with "%02d:%02d:%02d" for the finished or "%s (%d/%d)" (text
// 0x50, lap, laps +0x1178), the local driver's lap ("%s %d %02d:%02d:%02d",
// text 0x52, or text 0x55 when finished), best lap (text 0x53) and race
// time (text 0x54), the race time or the clock +0x1110 in the middle with
// the local position (the race order index of the car 0x4328d0 holds,
// counted from 1) of the players (0x41bed0), the turbo image (town
// +0x170, alpha from car +0x12c) at the bottom middle, the winner (text
// 0x33, 0x41bb10) or the laps to go (text 0x59 last lap, 0x58), and the
// countdown digit (+0x1130 == 1) fading and growing each second.
template <class X>
void mode2_render_0x407a90(Game* g) {
    using namespace render_detail;
    scene(g, true);
    int32_t mark = 0;  // [esp+0x18]
    if (at<u8>(g, 0x1601)) {
        int32_t i = 0;
        for (u8* p = game_race_order_0x41bba0<X>(g); p; p = ptr<u8>(p, 0xc), ++i) {
            const bool small = int32_t(config_get_24_0x40eda0(ptr<u8>(g, 0x68))) < 1;
            float y, x;
            if (small) {
                y = F(X(i) * X(29.0f) + X(19.0f));  // 0x43c588, 0x43c584
                x = 2.0f;
                char* name = player_name_0x42b2a0(p);
                font(g, 0x162c)->Printf(x, F(X(y) - X(10.0f)), name);  // 0x43c55c; the name as the format
            } else {
                y = F(X(i) * X(34.0f) + X(19.0f));  // 0x43c558
                if (u8* portrait = ptr<u8>(p, 0x3c)) {
                    const float py = F(X(y) - X(16.0f));  // 0x43c550
                    GtTexture* t = ptr<GtTextureReference>(portrait, 0x14)->GetTexture();
                    ptr<GtDevice>(g, 0x12cc)->Blit(t, 2.0f, py, false);
                }
                x = 36.0f;
                char* name = player_name_0x42b2a0(p);
                font(g, 0x162c)->Printf(x, F(X(y) - X(10.0f)), name);
            }
            if (player_finished_0x42b240(p)) {
                const int32_t t = at<int32_t>(p, 0x48);
                const int32_t cs = hundredths(t), secs = seconds(t), mins = minutes(t);
                font(g, 0x162c)->Printf(x, y, fmt(0x4400f0), mins, secs, cs);
            } else {
                const int32_t laps = at<int32_t>(g, 0x1170);
                const int32_t lap = at<int32_t>(p, 0x5c) + 1;
                char* s = text(g, 0x4e);
                font(g, 0x162c)->Printf(x, y, fmt(0x4400e4), s, lap, laps);
            }
            if (u8* car = ptr<u8>(p, 0x44))
                if (vehicle_is_player_0x4328d0(car)) mark = i;
        }
    }
    if (at<u8>(g, 0x1601) && ptr<u8>(g, 0x12c8)) {
        u8* d = ptr<u8>(ptr<u8>(g, 0x12c8), 0xf4);
        if (int32_t(config_get_24_0x40eda0(ptr<u8>(g, 0x68))) >= 1) {
            char buf[0x100];  // the original's is 0x20 bytes on the stack
            if (player_finished_0x42b240(d)) {
                crt::strcpy(buf, text(g, 0x53));
            } else {
                const int32_t t = at<int32_t>(d, 0x60);
                const int32_t cs = hundredths(t), secs = seconds(t), mins = minutes(t);
                const int32_t lap = at<int32_t>(d, 0x5c) + 1;
                char* s = text(g, 0x50);
                crt::sprintf(buf, fmt(0x4400cc), s, lap, mins, secs, cs);
            }
            GtFont* f = font(g, 0x162c);
            align(f, 2, 1);
            font(g, 0x162c)->Printf(float(ptr<GtDevice>(g, 0x12cc)->mode_w), 16.0f, buf);  // buf as the format
            // Best lap (+0x64) at y 36, race time (+0x68) at y 56: "--:--:--"
            // while 0x7fffffff.
            const unsigned fields[2] = {0x64, 0x68};
            const u32 ids[2] = {0x51, 0x52};  // PUE2's ids (PT-BR 0x53, 0x54)
            const float ys[2] = {36.0f, 56.0f};  // 0x42100000, 0x42600000
            for (int k = 0; k < 2; ++k) {
                const int32_t t = at<int32_t>(d, fields[k]);
                align(font(g, 0x162c), 2, 1);
                if (t == 0x7fffffff) {
                    char* s = text(g, ids[k]);
                    font(g, 0x162c)->Printf(float(ptr<GtDevice>(g, 0x12cc)->mode_w), ys[k], fmt(0x4400c0), s);
                } else {
                    const int32_t cs = hundredths(t), secs = seconds(t), mins = minutes(t);
                    char* s = text(g, ids[k]);
                    font(g, 0x162c)->Printf(float(ptr<GtDevice>(g, 0x12cc)->mode_w), ys[k], fmt(0x4400ac), s, mins, secs, cs);
                }
            }
        }
        // The race time when finished, else the clock (+0x1110's low word).
        const int32_t t = player_finished_0x42b240(d) ? at<int32_t>(d, 0x48) : at<int32_t>(g, 0x1108);
        const bool small = int32_t(config_get_24_0x40eda0(ptr<u8>(g, 0x68))) < 1;
        align(font(g, 0x1634), 1, 1);
        const int32_t cs = hundredths(t), secs = seconds(t), mins = minutes(t);
        if (small) {
            const float x = float(ptr<GtDevice>(g, 0x12cc)->mode_w >> 1);
            font(g, 0x1634)->Printf(x, 16.0f, fmt(0x4400f0), mins, secs, cs);
            align(font(g, 0x1634), 1, 1);
            const u32 n = game_count_players_0x41bed0(g);
            const float x2 = float(ptr<GtDevice>(g, 0x12cc)->mode_w >> 1);
            font(g, 0x1634)->Printf(x2, 36.0f, fmt(0x4400a4), mark + 1, n);
        } else {
            char* s = text(g, 0x43);
            const float x = float(ptr<GtDevice>(g, 0x12cc)->mode_w >> 1);
            font(g, 0x1634)->Printf(x, 16.0f, fmt(0x4400ac), s, mins, secs, cs);
            align(font(g, 0x1634), 1, 1);
            const u32 n = game_count_players_0x41bed0(g);
            char* s2 = text(g, 0x54);
            const float x2 = float(ptr<GtDevice>(g, 0x12cc)->mode_w >> 1);
            font(g, 0x1634)->Printf(x2, 36.0f, fmt(0x440098), s2, mark + 1, n);
        }
        // The turbo image: alpha 0x80 + the low byte of +0x12c / 2 (its
        // ones' complement when negative as a byte).
        const int32_t turbo = at<int32_t>(ptr<u8>(g, 0x12c8), 0x12c);
        if (turbo > 0) {
            u8 a = u8(turbo >> 1);
            if (a & 0x80) a = u8(~a);
            a = u8(a + 0x80);
            const u32 colour = 0xffffffu | (u32(a) << 24);
            if (GtTextureReference* ref = ptr<GtTextureReference>(ptr<u8>(g, 0x12b0), 0x170)) {
                if (GtTexture* tex = ref->GetTexture()) {
                    GtDevice* dev = ptr<GtDevice>(g, 0x12cc);
                    const int32_t h = tex->GetOriginalHeight(0);
                    const int32_t yi = int32_t(msg_detail::ftol<X>(X(dev->screen_h) - X(h)));
                    const float y = float(yi);
                    const int32_t w = tex->GetOriginalWidth(0);
                    const int32_t xi = int32_t(msg_detail::ftol<X>(X(dev->screen_w) - X(w))) / 2;  // cdq; sub; sar
                    ptr<GtDevice>(g, 0x12cc)->Blit(tex, float(xi), y, CcColorInt{colour}, false);
                }
            }
        }
    }
    // The frontend object +0x94 (hidden during the countdown state 4).
    bool shown = false;
    if (u8* fe = ptr<u8>(g, 0x88)) {
        if (at<u32>(g, 0x1128) == 4) at<u8>(fe, 0x44) = 0;
        shown = at<u8>(ptr<u8>(g, 0x88), 0x44) != 0;
    }
    if (u8* car = ptr<u8>(g, 0x12c8); car && !shown) {
        u8* d = ptr<u8>(car, 0xf4);
        GtDevice* dev = ptr<GtDevice>(g, 0x12cc);
        if (player_finished_0x42b240(d)) {
            if (u8* w = game_rank_0x41bb10(g)) {
                align(font(g, 0x1634), 1, 1);
                dev = ptr<GtDevice>(g, 0x12cc);
                char* name = player_name_0x42b2a0(w);
                char* s = text(g, 0x31);
                const float cy = F(X(dev->screen_h) * X(0.5f));  // 0x43c524
                const float cx = F(X(dev->screen_w) * X(0.5f));
                font(g, 0x1634)->Printf(cx, cy, s, name);
            }
        } else if (at<int32_t>(d, 0x60) < 200000 && at<int32_t>(d, 0x5c) > 0) {
            align(font(g, 0x1634), 1, 1);
            const int32_t lap = at<int32_t>(d, 0x5c);
            const int32_t laps = at<int32_t>(g, 0x1170);
            dev = ptr<GtDevice>(g, 0x12cc);
            if (lap + 1 == laps) {
                char* s = text(g, 0x57);
                const float cy = F(X(dev->screen_h) * X(0.5f));
                const float cx = F(X(dev->screen_w) * X(0.5f));
                font(g, 0x1634)->Printf(cx, cy, s);
            } else {
                char* s = text(g, 0x56);
                const float cy = F(X(dev->screen_h) * X(0.5f));
                const float cx = F(X(dev->screen_w) * X(0.5f));
                font(g, 0x1634)->Printf(cx, cy, s, laps - lap);
            }
        }
    }
    if (at<u32>(g, 0x1128) != 1) return;
    // The countdown: "%d" of +0x1138 / 100000 in the middle, its alpha
    // 255 - ((300000 - t) % 100000) x 0.00255 (0x43c590, 0x43c56c) and its
    // scale 1 + (t % 100000) x 2e-5 (0x43c58c, 0x43c548).
    const i64 t = at<i64>(g, 0x1130);
    const i64 r = static_cast<i64>(uint64_t(300000) - uint64_t(t)) % 100000;  // 0x43b3f0 _allrem
    const u32 alpha = u32(msg_detail::ftol<X>(X(255.0f) - X(r) * X(0x1.4e3bcep-9f))) << 24;  // 0x43c590, 0x43c56c
    align(font(g, 0x1634), 1, 1);
    font(g, 0x1634)->SetColor(CcColorInt{alpha | 0xffffffu});
    const i64 r2 = at<i64>(g, 0x1130) % 100000;
    font(g, 0x1634)->scale = F(X(r2) * X(0x1.4f8b58p-16f) + X(1.0f));  // 0x43c58c, 0x43c548
    const i64 q = at<i64>(g, 0x1130) / 100000;  // 0x43b4b0 _alldiv
    GtDevice* dev = ptr<GtDevice>(g, 0x12cc);
    const float cy = F(X(dev->screen_h) * X(0.5f));
    const float cx = F(X(dev->screen_w) * X(0.5f));
    // "%d" with the 64-bit quotient pushed whole (edx, eax): the low word is printed.
    font(g, 0x1634)->Printf(cx, cy, fmt(0x440084), q);
}

// ---- the frame (render.cpp) ----

// 0x4141a0: renders a frame (per state: the scene and HUD, menus, console,
// debug overlays), then presents it. Defined in render.cpp for the build's
// value type (pux::cc::Real).
template <class X>
void frame_render_0x4141a0(Game* g);

}  // namespace pux::pue2::game
