// The game modes (docs/game/pickup-exe.md, "Game modes"; inventory step 8): enter,
// leave and per-frame of modes 1-4, ported from the assembly. Their render
// functions are presentation (another area). Leaving modes 3 and 4 (0x406910,
// 0x4052f0) is in modes.h; Delivery Express's new package 0x406600 in
// package.h. Callees not ported yet: pending/modes.def.
//
//   mode 1 Delivery Express   enter 0x4059a0  leave 0x405ac0  frame 0x405bd0
//   mode 2 Formula Express    enter 0x407440  leave 0x407550  frame 0x407610
//   mode 3 Thunder Race       enter 0x406830  leave 0x406910  frame 0x406960
//   mode 4 attract demo       enter 0x405280  leave 0x4052f0  frame 0x405370
//
// Game fields of the race (i64 in 10 µs ticks unless noted):
//   +0x1110 race clock (mode 1: time left; 2, 4: time run)
//   +0x1120 (i32) the last second announced by the countdown sound, -1 none
//   +0x1124, +0x1128 (i32) end-of-race timers  +0x112c (byte)
//   +0x1130 (i32) Formula Express phase (1-4)  +0x1138 its phase timer
//   +0x1140 Delivery Express: time to the next package
//   +0x1150 Thunder Race: time to the next bomb  +0x1158 (byte)
//   +0x1160 Formula Express: time to the next animated prop
//   +0x1168 (byte) the demo never ends  +0x1174 (i32) packages at most
//   +0x1178 (i32) laps  +0x1288 (float) demo camera timer
//   +0x12a8 (i32) demo camera shot  +0x12b4 (CcCoord3d) demo camera point
//   +0x165c the countdown sound
// Player fields: +0x44 car, +0x48 (i32) mode 1: points; 2: finish time;
// 3: bomb time left, +0x54 (i32) championship points of the race, +0x58
// (i32) bomb time held, +0x5c laps, +0x60 lap time, +0x64 last lap, +0x68
// best lap, +0x6c checkpoints passed, +0x70 next AI point, +0x74 / +0x78
// the car's room and the one before.
//
// The AI think methods (Driver slot 4, float frame time) read the dword
// above their argument (docs/dev/replay.md, "The AI's stray stack read"): in the
// original the frame functions' saved EDI, which is the EDI they were
// entered with (the main loop's, through the tick 0x419130). ai_think hands
// it over: in the substitution build the AI is the original's, called with
// that dword on the stack (gamemodes.cpp); natively the value is kept in
// mode_frame_edi() for the AI port to take as an explicit input.
#pragma once

#include "cc/camera.h"
#include "cc/ph.h"
#include "cc/srtnode.h"
#include "game/crt.h"
#include "game/exe.h"
#include "game/fpu.h"
#include "game/leaf.h"
#include "game/messages.h"
#include "game/modes.h"
#include "game/package.h"
#include "game/pending.h"
#include "game/sys.h"
#include "game/town.h"
#include "game/camera.h"
#include "game/vehicle.h"

namespace pux::pue2::game {

namespace gm {
constexpr unsigned kSettings = 0x68, kNet = 0x298, kHost = 0x10a0, kFrameTicks = 0x10e0, kFrameSeconds = 0x10ec, kClock = 0x1108,
                   kSecond = 0x1118, kEndTimer = 0x111c, kEndDelay = 0x1120, kEndFlag = 0x1124, kPhase = 0x1128,
                   kPhaseTimer = 0x1130, kNextPackage = 0x1138, kNextBomb = 0x1148, kBombFlag = 0x1150, kNextProp = 0x1158,
                   kEndless = 0x1160, kTimeOption = 0x1164, kMaxPackages = 0x116c, kLaps = 0x1170, kDemoTimer = 0x1274,
                   kShot = 0x1290, kCamPoint = 0x129c, kTown = 0x12b0, kLocal = 0x12c4, kCamera = 0x12d0, kBeep = 0x163c;
// A network game (+0x2a4 = 2) on a client (not the host +0x10ac): the
// original's "cmp eax, eax; je" skips.
inline bool net_client(Game* g) { return at<u32>(g, kNet) == 2 && !at<u8>(g, kHost); }
inline u8* town_of(Game* g) { return ptr<u8>(g, kTown); }
// i64 -= i64 (sub; sbb).
inline i64 sub64(i64 a, i64 b) { return i64(uint64_t(a) - uint64_t(b)); }
inline i64 add64(i64 a, i64 b) { return i64(uint64_t(a) + uint64_t(b)); }
// The screen mode of the settings (game +0x74, 0x40eda0): the pairs at
// 0x43c8a0 (w) / 0x43c8a4 (h).
inline int32_t mode_w(Game* g) { return exe::ref<int32_t>(0x43c8a0 + 8 * config_get_24_0x40eda0(ptr<u8>(g, kSettings))); }
inline int32_t mode_h(Game* g) { return exe::ref<int32_t>(0x43c8a4 + 8 * config_get_24_0x40eda0(ptr<u8>(g, kSettings))); }
// fild; fmul qword [0x43c540] (1e-5): ticks to seconds, kept in X for an
// _ftol (natively the product rounded once to float, as the game's 24-bit
// precision gives).
template <class X>
X seconds(i64 ticks);
#ifdef CC_PORTABLE
template <>
inline float seconds<float>(i64 ticks) { return ticks_to_seconds<float>(ticks); }
#else
template <>
inline long double seconds<long double>(i64 ticks) { return static_cast<long double>(ticks) * static_cast<long double>(1e-5); }
#endif
// Each town car's +0x15a set (the "race over" flag the HUD and the cars read).
inline void stop_cars(Game* g) {
    for (u8* c = town_next_car_0x42ced0(town_of(g), nullptr); c; c = town_next_car_0x42ced0(town_of(g), c)) at<u8>(c, 0x15a) = 1;
}
// Restarts at once (0x42b4d0(0.0)) the local player and, unless a network
// client, every computer driver.
template <class X>
void restart_all(Game* g) {
    if (u8* p = ptr<u8>(g, kLocal)) driver_restart<X>(p, 0.0f);
    if (net_client(g)) return;
    for (u8* d = game_next_driver_0x41be50(g, nullptr); d; d = game_next_driver_0x41be50(g, d)) driver_restart<X>(d, 0.0f);
}
// The end of a race: in a network game (on the host) message 0x10 to
// everyone (0x40f780), then CD track 2 (0x4243e0). The caller requests the
// next state.
inline void race_over(Game* g) {
    if (at<u32>(g, kNet) == 2) {
        u8 msg[0x10];
        msg_init(msg, 0, 0x10);
        msg_broadcast_0x40f780(msg, g, 1);
    }
    fn_0x4243e0(g, 2);
}
}  // namespace gm

// The EDI the mode frame functions were entered with (see above): the main
// loop's. Substitution build: kept by the entry thunks (the tick's and each
// mode frame's, src/pxgame); natively a value the AI port replaces with an
// explicit input (4 in every recorded call, docs/dev/replay.md).
u32 mode_frame_edi();
// Driver slot 4 (think) with the frame time (+0x10f4), as the mode frame
// functions call it, the stray dword above the argument being
// mode_frame_edi().
void ai_think(void* driver, Game* g);

// 0x423ba0: the race time limit (i64 ticks) from the option table 0x43c878
// (index +0x116c); for Thunder Race (mode 3) a quarter of it plus 30 s,
// rounded down to whole 30 s (_allshr 2, _allrem).
inline i64 race_time_0x423ba0(Game* g) {
    const i64 t = exe::ref<i64>(0x43c878 + 8 * at<u32>(g, gm::kTimeOption));
    if (at<u32>(g, 0x294) != 3) return t;
    const i64 x = gm::add64(t >> 2, 3000000);
    return gm::sub64(x, x % 3000000);
}

// 0x41b4a0 (game, w, h): the screen mode (states.cpp).
bool game_set_mode_0x41b4a0(Game* g, int32_t w, int32_t h);

// ---- mode 4, the attract demo ----

// 0x405280: entering the demo: the settings' screen mode (0x41b4a0, or the
// game quits), the first driver restarted, +0x161d = 0, the camera timer
// +0x1288 = 5.0, the clock +0x1110 = 0.
template <class X>
void mode4_enter_0x405280(Game* g) {
    if (!game_set_mode_0x41b4a0(g, gm::mode_w(g), gm::mode_h(g))) sys::post_quit(-1);
    driver_restart<X>(game_next_driver_0x41be50(g, nullptr), 0.0f);
    at<u8>(g, 0x1601) = 0;
    at<u32>(g, gm::kDemoTimer) = 0x40a00000;  // 5.0f
    at<i64>(g, gm::kClock) = 0;
}

namespace gm {
// The demo camera's next point: the AI graph node (town +0x11c, 0x40dcf0) of
// the first driver's +0xa8 (or +0xa4 when negative), raised by rand() % 1000
// x 0.01 (0x43c51c).
template <class X>
void demo_point(Game* g) {
    u8* d = game_next_driver_0x41be50(g, nullptr);
    int32_t i = at<int32_t>(d, 0xa8);
    if (i < 0) i = at<int32_t>(d, 0xa4);
    const CcCoord3d* p = aigraph_pos_0x40dcf0(ptr<u8>(town_of(g), 0x11c), i);
    at<CcCoord3d>(g, kCamPoint) = *p;
    const int32_t r = crt::rand() % 1000;
    at<float>(g, kCamPoint + 4) = F(X(r) * X(exe::ref<float>(0x43c51c)) + X(at<float>(g, kCamPoint + 4)));
}
// The line from p to the camera point (PhLine start, end, room; portals
// followed, dynamic objects not): true if the BSP blocks it.
inline bool demo_blocked(Game* g, PhLine& line, const CcPosition& p) {
    line.start = p.pos;
    line.end = at<CcCoord3d>(g, kCamPoint);
    line.room = p.room;
    line.follow = true;
    line.dynamic = false;
    return line.GetBspCollision();
}
// p = the car's position moved by sign x 4 x the third row of its rotation
// (slot 8), each sum rounded to float, through the portals.
template <class X>
void demo_side(void* car, CcPosition& p, u8* pos, int sign) {
    __builtin_memcpy(static_cast<void*>(&p), pos, 0x10);
    alignas(4) u8 rot[sizeof(CcMatrixRot)];
    u8* r = vcall<u8*>(car, 8, rot);
    const X a = X(at<float>(r, 0x18)) * X(4.0f), b = X(at<float>(r, 0x1c)) * X(4.0f);  // 0x43c520
    const float c = F(X(at<float>(r, 0x20)) * X(4.0f));
    CcCoord3d v;
    v.x = F(sign > 0 ? X(at<float>(pos, 0x0)) + a : X(at<float>(pos, 0x0)) - a);
    v.y = F(sign > 0 ? X(at<float>(pos, 0x4)) + b : X(at<float>(pos, 0x4)) - b);
    v.z = F(sign > 0 ? X(at<float>(pos, 0x8)) + X(c) : X(at<float>(pos, 0x8)) - X(c));
    p.SetPosAndTracePortals(v, 0.0f);
}
}  // namespace gm

// 0x405370: the demo's frame. The clock +0x1110 runs; past 80 s (unless
// +0x1168) back to the menus (sub-state 1, state 1). In shot 6 (+0x12a8) the
// camera point must see the first driver's car: blocked from the car, from 4
// units to its one side and to its other, a new point (gm::demo_point). The
// shot timer +0x1288 runs down; at zero it is 5 s again and the shot moves
// on 2 -> 5 -> 3 -> 6 (15 s, a new point) -> 2. Then the first driver thinks.
template <class X>
void mode4_frame_0x405370(Game* g) {
    using namespace gm;
    at<i64>(g, kClock) = add64(at<i64>(g, kClock), at<i64>(g, kFrameTicks));
    if (!at<u8>(g, kEndless) && at<i64>(g, kClock) > 8000000) {
        game_request_sub_0x41ba40(g, 1);
        game_request_state_0x41ba30(g, 1);
        return;
    }
    u8* car = ptr<u8>(game_next_driver_0x41be50(g, nullptr), 0x44);
    alignas(4) u8 pos[0x10];  // a CcPosition: x, y, z, room
    vcall<void*>(car, 6, pos);
    if (at<u32>(g, kShot) == 6) {
        alignas(4) u8 side[0x10];  // a copy of the car's position (the trace starts at the car itself)
        CcPosition& q = *reinterpret_cast<CcPosition*>(side);
        __builtin_memcpy(side, pos, 0x10);
        PhLine line;
        if (demo_blocked(g, line, q)) {
            demo_side<X>(car, q, pos, +1);
            if (demo_blocked(g, line, q)) {
                demo_side<X>(car, q, pos, -1);
                if (demo_blocked(g, line, q)) demo_point<X>(g);
            }
        }
    }
    const X t = X(at<float>(g, kDemoTimer)) - X(at<float>(g, kFrameSeconds));
    at<float>(g, kDemoTimer) = F(t);
    if (t < X(0.0f)) {  // test ah, 5; jp: less only (0x43c518)
        const u32 shot = at<u32>(g, kShot);
        at<u32>(g, kDemoTimer) = 0x40a00000;  // 5.0f
        if (shot == 2) {
            at<u32>(g, kShot) = 5;
        } else if (shot == 5) {
            at<u32>(g, kShot) = 3;
        } else if (shot == 3) {
            at<u32>(g, kDemoTimer) = 0x41700000;  // 15.0f
            at<u32>(g, kShot) = 6;
            demo_point<X>(g);
        } else if (shot == 6) {
            at<u32>(g, kShot) = 2;
        }
    }
    ai_think(game_next_driver_0x41be50(g, nullptr), g);
}

// ---- mode 1, Delivery Express ----

// 0x4059a0: entering Delivery Express: the screen mode, the restarts
// (gm::restart_all); unless a network client, a first package "Aftonbladet"
// (0x44006c) per player (0x406600) and the first random package in
// (rand/32767 x 30 s, 0x43c534, 0x43c530). Then the package bag emptied
// (+0x126c, +0x1270), the clock +0x1110 the race time (0x423ba0), the
// end timers +0x1128, +0x1124 0, no second announced.
template <class X>
void mode1_enter_0x4059a0(Game* g) {
    using namespace gm;
    if (!game_set_mode_0x41b4a0(g, mode_w(g), mode_h(g))) sys::post_quit(-1);
    restart_all<X>(g);
    if (!net_client(g)) {
        for (u8* p = game_next_player_0x41be00(g, nullptr); p; p = game_next_player_0x41be00(g, p))
            delivery_new_package_0x406600<X>(g, exe::str(0x44006c));
        const X r = X(crt::rand());
        at<i64>(g, kNextPackage) = msg_detail::ftol<X>(r * X(exe::ref<float>(0x43c534)) * X(30.0f) * X(100000.0));
    }
    at<u32>(g, 0x125c) = 0;
    at<u32>(g, 0x1260) = 0;
    at<i64>(g, kClock) = race_time_0x423ba0(g);
    at<u32>(g, kEndDelay) = 0;
    at<u32>(g, kEndTimer) = 0;
    at<int32_t>(g, kSecond) = -1;
}

// 0x405ac0: leaving Delivery Express: each player with a car gets +0x54 =
// 10,000 - 10,000 / the car's type +0xf0 -> +0x68 x (car +0x112c / car
// +0x1130, or 0 unless +0x1130 > 0) (_ftol); then by rank (0x41bd70) 300,
// 150, 100 and 0 for the rest. The town unloaded (0x42c920), the camera
// reset, +0x1128 = 0, the display back to 640 x 480 or the game quits.
template <class X>
void mode1_leave_0x405ac0(Game* g) {
    for (u8* p = game_next_player_0x41be00(g, nullptr); p; p = game_next_player_0x41be00(g, p)) {
        u8* car = ptr<u8>(p, 0x44);
        if (!car) continue;
        const float a = at<float>(ptr<u8>(car, 0xf0), 0x68);
        const float t = at<float>(car, 0x1130);
        const X r = X(t) > X(0.0f) ? X(at<float>(car, 0x112c)) / X(t) : X(0.0f);  // and 0x4100; jne: greater only
        at<int32_t>(p, 0x54) = int32_t(0x2710 - u32(msg_detail::ftol<X>(X(10000.0f) / X(a) * r)));  // 0x43c538
    }
    int32_t rank = 0;
    for (u8* p = game_rank_0x41bd70(g); p; p = ptr<u8>(p, 0xc), ++rank)
        at<u32>(p, 0x54) = rank == 0 ? 300 : rank == 1 ? 150 : rank == 2 ? 100 : 0;
    obj_0x42c920(gm::town_of(g));
    ptr<CcCamera>(g, gm::kCamera)->Reset();
    at<u32>(g, gm::kEndDelay) = 0;
    if (!game_set_mode_0x41b4a0(g, 640, 480)) sys::post_quit(-1);
}

// 0x405bd0: Delivery Express's frame. The clock +0x1110 runs down. Half a
// second past zero: a one-second end timer (+0x1128, +0x1124) starts; when it
// runs out (not on a network client) the race is over: clock 0, sub-state 2
// = 5 (results), state 2. Below zero the cars stop (+0x15a). Unless a
// network client: the next package when its timer +0x1140 runs out (while
// the town has fewer than +0x1174; the next in 1-5 s at random), the
// countdown sound for the last 10 s, and every driver thinks.
template <class X>
void mode1_frame_0x405bd0(Game* g) {
    using namespace gm;
    at<i64>(g, kClock) = sub64(at<i64>(g, kClock), at<i64>(g, kFrameTicks));
    if (at<i64>(g, kClock) < -50000) {
        if (!at<u32>(g, kEndDelay)) {
            at<u8>(g, kEndFlag) = 0;
            at<u32>(g, kEndDelay) = 100000;
            at<u32>(g, kEndTimer) = 100000;
        }
        const u32 left = at<u32>(g, kEndTimer) - at<u32>(g, kFrameTicks);
        at<u32>(g, kEndTimer) = left;
        if (left >> 31) {  // jns
            at<u32>(g, kEndTimer) = 0;
            if (!net_client(g)) {
                at<i64>(g, kClock) = 0;
                race_over(g);
                game_request_sub2_0x41ba60(g, 5);
                game_request_state_0x41ba30(g, 2);
                return;
            }
        }
    } else if (at<i64>(g, kClock) < 0) {
        stop_cars(g);
    }
    if (net_client(g)) return;
    at<i64>(g, kNextPackage) = sub64(at<i64>(g, kNextPackage), at<i64>(g, kFrameTicks));
    if (at<i64>(g, kNextPackage) < 0) {
        if (int32_t(town_count_packages_0x42cc90(town_of(g))) < at<int32_t>(g, kMaxPackages)) delivery_new_package_0x406600<X>(g, nullptr);
        const X r = X(crt::rand());
        at<i64>(g, kNextPackage) =
            msg_detail::ftol<X>((r * X(exe::ref<float>(0x43c534)) * X(4.0f) + X(1.0f)) * X(100000.0));  // 0x43c520, 0x43c548
    }
    const int32_t s = int32_t(msg_detail::ftol<X>(seconds<X>(at<i64>(g, kClock))));
    if (s > 0 && s < 11) {
        if (at<int32_t>(g, kSecond) != s) fn_0x409350(ptr<u8>(g, kBeep), 0, 0);
        at<int32_t>(g, kSecond) = s;
    }
    for (u8* d = game_next_driver_0x41be50(g, nullptr); d; d = game_next_driver_0x41be50(g, d)) ai_think(d, g);
}

// ---- mode 3, Thunder Race ----

// 0x406830: entering Thunder Race: the screen mode, the restarts; +0x1130 =
// 1, +0x1138 = 10 s, the first bomb in 5 s (+0x1150), the end timer +0x1124
// = 4 s, +0x1158 = 0, +0x1128 = 0, no second announced.
template <class X>
void mode3_enter_0x406830(Game* g) {
    using namespace gm;
    if (!game_set_mode_0x41b4a0(g, mode_w(g), mode_h(g))) sys::post_quit(-1);
    restart_all<X>(g);
    at<u32>(g, kPhase) = 1;
    at<i64>(g, kPhaseTimer) = 1000000;
    at<i64>(g, kNextBomb) = 500000;
    at<u32>(g, kEndTimer) = 400000;
    at<u8>(g, kBombFlag) = 0;
    at<u32>(g, kEndDelay) = 0;
    at<int32_t>(g, kSecond) = -1;
}

// 0x406960: Thunder Race's frame. The end timer +0x1124 runs while at most
// one player still has a car (or, in a network game, no human has one); below
// 2 s the cars stop; below zero (not on a network client) the race is over:
// clock 0, sub-state +0x288 = 3, state 1. With two cars or more: the bomb.
// Nobody holds it (+0x48 > 0): when +0x1150 runs out (not on a client) a car
// at random (rand() % the town's cars) gets it for the race time (0x423ba0;
// message 0x1d to everyone; the camera follows it if the local player has no
// car), and the next bomb is in 6 s. The holder's +0x48 runs down (+0x58
// counts up); at zero (not on a client) message 0x13 and its car is deleted.
// The countdown sound when the local car (0x4328d0) holds it, for its last
// 10 s. Then (not on a client) every driver thinks.
template <class X>
void mode3_frame_0x406960(Game* g) {
    using namespace gm;
    int32_t n = 0;  // EBP: the humans with a car, then the players with one
    u8* p;
    for (p = game_next_human_0x41be20(g, nullptr); p; p = game_next_human_0x41be20(g, p))
        if (ptr<u8>(p, 0x44)) ++n;
    if (n < 1 && at<u32>(g, kNet) == 2) {
        at<u32>(g, kEndTimer) -= at<u32>(g, kFrameTicks);
    } else {
        n = 0;
        for (p = game_next_player_0x41be00(g, nullptr); p; p = game_next_player_0x41be00(g, p))
            if (ptr<u8>(p, 0x44)) ++n;
        if (!(n > 1)) at<u32>(g, kEndTimer) -= at<u32>(g, kFrameTicks);
    }
    if (!at<u32>(g, kEndDelay) && at<int32_t>(g, kEndTimer) < 200000) {
        at<u32>(g, kEndDelay) = 200000;
        at<u8>(g, kEndFlag) = 0;
        stop_cars(g);
    }
    if (at<int32_t>(g, kEndTimer) < 0) {
        at<u32>(g, kEndTimer) = 0;
        if (!net_client(g)) {
            at<i64>(g, kClock) = 0;
            race_over(g);
            game_request_sub_0x41ba40(g, 3);
            game_request_state_0x41ba30(g, 1);
            return;
        }
    }
    if (!(n > 1)) return;
    u8* holder = nullptr;
    for (p = game_next_player_0x41be00(g, nullptr); p; p = game_next_player_0x41be00(g, p))
        if (at<int32_t>(p, 0x48) > 0) {
            holder = p;
            break;
        }
    if (!holder) {
        at<i64>(g, kNextBomb) = sub64(at<i64>(g, kNextBomb), at<i64>(g, kFrameTicks));
        if (at<i64>(g, kNextBomb) < 0) {
            if (!net_client(g)) {
                const int32_t cars = int32_t(town_count_cars_0x42cc10(town_of(g)));
                int32_t r = crt::rand() % cars;  // cdq; idiv
                u8* car = nullptr;
                bool found = r >= 0;
                while (found) {
                    car = town_next_car_0x42ced0(town_of(g), car);
                    if (!car) {
                        found = false;
                        break;
                    }
                    if (--r < 0) break;  // dec; jns
                }
                if (found) {
                    u8* q = ptr<u8>(car, 0xf4);
                    at<u32>(q, 0x48) = u32(race_time_0x423ba0(g));
                    at<u32>(q, 0x58) = 0;
                    u8 msg[0x18];
                    msg_init(msg, 0, 0x1d);
                    at<u32>(msg, 0xc) = 0x18;
                    at<u32>(msg, 0x10) = at<u32>(car, 0xc);
                    at<u32>(msg, 0x14) = at<u32>(q, 0x48);
                    msg_broadcast_0x40f780(msg, g, 1);
                    if (!ptr<u8>(ptr<u8>(g, kLocal), 0x44)) game_follow_car_0x423b80<pux::cc::Real>(g, car);
                }
            }
            at<i64>(g, kNextBomb) = 600000;
            at<u8>(g, kBombFlag) = 0;
            at<int32_t>(g, kSecond) = -1;
        }
    } else {
        at<u32>(holder, 0x48) -= at<u32>(g, kFrameTicks);
        at<u32>(holder, 0x58) += at<u32>(g, kFrameTicks);
        if (!net_client(g) && at<int32_t>(holder, 0x48) <= 0) {
            u8 msg[0x14];
            msg_init(msg, 0, 0x13);
            at<u32>(msg, 0xc) = 0x14;
            at<u32>(msg, 0x10) = at<u32>(ptr<u8>(holder, 0x44), 0xc);
            msg_broadcast_0x40f780(msg, g, 1);
            if (u8* car = ptr<u8>(holder, 0x44)) vcall<void*>(car, 0, 1);
            at<u32>(holder, 0x48) = 0;
        }
        u8* car = ptr<u8>(holder, 0x44);
        if (car && vehicle_is_player_0x4328d0(car)) {
            const int32_t s = int32_t(msg_detail::ftol<X>(seconds<X>(at<int32_t>(holder, 0x48))));
            if (s < 11) {
                if (at<int32_t>(g, kSecond) != s) fn_0x409350(ptr<u8>(g, kBeep), 0, 0);
                at<int32_t>(g, kSecond) = s;
            }
        }
    }
    if (net_client(g)) return;
    for (u8* d = game_next_driver_0x41be50(g, nullptr); d; d = game_next_driver_0x41be50(g, d)) ai_think(d, g);
}

// ---- mode 2, Formula Express ----

// 0x407440: entering Formula Express: the screen mode; every player's lap
// record cleared (+0x5c, +0x48, +0x60, +0x74, +0x78 = 0; best and last lap
// +0x64, +0x68 = INT_MAX; +0x6c = -1; the next AI point +0x70 the town's
// first, +0x1dc); the restarts; phase 1 for 5 s (+0x1130, +0x1138), the
// clock 0, the first animated prop in 2 s (+0x1160).
template <class X>
void mode2_enter_0x407440(Game* g) {
    using namespace gm;
    if (!game_set_mode_0x41b4a0(g, mode_w(g), mode_h(g))) sys::post_quit(-1);
    for (u8* p = game_next_player_0x41be00(g, nullptr); p; p = game_next_player_0x41be00(g, p)) {
        at<u32>(p, 0x5c) = 0;
        at<u32>(p, 0x48) = 0;
        at<u32>(p, 0x60) = 0;
        at<u32>(p, 0x64) = 0x7fffffff;
        at<u32>(p, 0x68) = 0x7fffffff;
        at<u32>(p, 0x6c) = 0xffffffff;
        at<u32>(p, 0x74) = 0;
        at<u32>(p, 0x70) = at<u32>(town_of(g), 0x1dc);
        at<u32>(p, 0x78) = 0;
    }
    restart_all<X>(g);
    at<u32>(g, kPhase) = 1;
    at<i64>(g, kClock) = 0;
    at<i64>(g, kPhaseTimer) = 500000;
    at<i64>(g, kNextProp) = 200000;
}

// 0x407550: leaving Formula Express: +0x1128 = 0; each player not finished
// gets a finish time +0x48 = the AI points (0x42ce80) x the laps (+0x1178,
// imul) x the clock (_allmul) / its checkpoints +0x6c (_alldiv), or
// 0x24004b18 with none; the town unloaded, the camera reset, 640 x 480.
inline void mode2_leave_0x407550(Game* g) {
    using namespace gm;
    at<u32>(g, kEndDelay) = 0;
    for (u8* p = game_next_player_0x41be00(g, nullptr); p; p = game_next_player_0x41be00(g, p)) {
        if (player_finished_0x42b240(p)) continue;
        if (!at<u32>(p, 0x6c)) {
            at<u32>(p, 0x48) = 0x24004b18;
            continue;
        }
        const i64 a = i64(int32_t(town_count_ai_points_0x42ce80(town_of(g)))) * i64(at<int32_t>(g, kLaps));
        const i64 m = i64(uint64_t(a) * uint64_t(at<i64>(g, kClock)));
        at<u32>(p, 0x48) = u32(m / i64(at<int32_t>(p, 0x6c)));
    }
    obj_0x42c920(town_of(g));
    ptr<CcCamera>(g, kCamera)->Reset();
    if (!game_set_mode_0x41b4a0(g, 640, 480)) sys::post_quit(-1);
}

// 0x407610: Formula Express's frame. Phase +0x1130: 1 the start (its timer
// +0x1138, then 2; the cars held, +0x15a, and nothing else this frame); 2
// racing until every human has finished (0x42b240), then 3 for 4 s; 4 the
// end timer +0x1124 (3 s) and then (not on a client) message 0x10, CD track
// 2, sub-state +0x28c = 6, state 2. Every frame: the clock +0x1110 runs;
// every 6 s (+0x1160) a random animated prop of the town not yet used
// (+0xf4) is triggered (0x42ad70); each car's +0x15a = its player finished.
// Each racing player: its lap time +0x60 runs; past its next AI point
// (+0x70; its car in that point's room or one of its last two), when (car -
// point) . (point +0x14 - point +0x10, x and z) < 0: at the first point
// (town +0x1dc) after the start a lap (+0x5c, best +0x68, last +0x64), then
// the next point (+0x10) and a checkpoint more (+0x6c). Not on a network
// client: finished at +0x1178 laps (0x42b250 with the clock); a computer
// driver (slot 1) thinks.
template <class X>
void mode2_frame_0x407610(Game* g) {
    using namespace gm;
    switch (at<u32>(g, kPhase)) {
    case 1:
        at<i64>(g, kPhaseTimer) = sub64(at<i64>(g, kPhaseTimer), at<i64>(g, kFrameTicks));
        if (at<i64>(g, kPhaseTimer) < 0) at<u32>(g, kPhase) = 2;
        stop_cars(g);
        return;
    case 2: {
        bool all = true;
        for (u8* h = game_next_human_0x41be20(g, nullptr); h; h = game_next_human_0x41be20(g, h))
            all = player_finished_0x42b240(h) && all;  // and bl, al (each tested)
        if (all) {
            at<u32>(g, kPhase) = 3;
            at<i64>(g, kPhaseTimer) = 400000;
        }
        break;
    }
    case 3:
        at<i64>(g, kPhaseTimer) = sub64(at<i64>(g, kPhaseTimer), at<i64>(g, kFrameTicks));
        if (at<i64>(g, kPhaseTimer) < 0) {
            at<u32>(g, kPhase) = 4;
            at<u32>(g, kEndDelay) = 300000;
            at<u32>(g, kEndTimer) = 300000;
            at<u8>(g, kEndFlag) = 0;
        }
        break;
    case 4: {
        const u32 left = at<u32>(g, kEndTimer) - at<u32>(g, kFrameTicks);
        at<u32>(g, kEndTimer) = left;
        if (left >> 31) {
            at<u32>(g, kEndTimer) = 0;
            if (!net_client(g)) {
                race_over(g);
                game_request_sub2_0x41ba60(g, 6);
                game_request_state_0x41ba30(g, 2);
            }
        }
        break;
    }
    default:
        break;
    }
    at<i64>(g, kClock) = add64(at<i64>(g, kClock), at<i64>(g, kFrameTicks));
    at<i64>(g, kNextProp) = sub64(at<i64>(g, kNextProp), at<i64>(g, kFrameTicks));
    if (at<i64>(g, kNextProp) < 0) {
        at<i64>(g, kNextProp) = 600000;
        const int32_t props = int32_t(town_count_0x42ccd0(town_of(g)));
        if (props > 0) {
            int32_t r = crt::rand() % props;
            u8* a = town_next_0x42cf30(town_of(g), nullptr);
            while (a && at<u8>(a, 0xf4)) a = town_next_0x42cf30(town_of(g), a);
            for (; r; ) {
                if (!a) break;
                a = town_next_0x42cf30(town_of(g), a);
                if (a && !at<u8>(a, 0xf4)) --r;
            }
            if (!r && a) prop_show_0x42ad70(a);
        }
    }
    for (u8* c = town_next_car_0x42ced0(town_of(g), nullptr); c; c = town_next_car_0x42ced0(town_of(g), c))
        at<u8>(c, 0x15a) = player_finished_0x42b240(ptr<u8>(c, 0xf4)) ? 1 : 0;
    for (u8* p = game_next_player_0x41be00(g, nullptr); p; p = game_next_player_0x41be00(g, p)) {
        if (!ptr<u8>(p, 0x44) || player_finished_0x42b240(p)) continue;
        at<u32>(p, 0x60) += at<u32>(g, kFrameTicks);
        alignas(4) u8 pos[0x10];  // a CcPosition: x, y, z, room
        vcall<void*>(ptr<u8>(p, 0x44), 6, pos);
        const u32 room = at<u32>(pos, 0xc);
        const u32 here = leaf_detail::bits(marker_room_0x430010(ptr<u8>(p, 0x70)));
        if (here == room || here == at<u32>(p, 0x74) || here == at<u32>(p, 0x78)) {
            u8* m = ptr<u8>(p, 0x70);
            const CcCoord3d* a = marker_pos_0x4300a0(ptr<u8>(m, 0x10));
            const CcCoord3d* b = marker_pos_0x4300a0(ptr<u8>(m, 0x14));
            const float dx = F(X(b->x) - X(a->x));
            const float dz = F(X(b->z) - X(a->z));
            const CcCoord3d* c = marker_pos_0x4300a0(m);
            const X px = X(at<float>(pos, 0x0)) - X(c->x);
            const X pz = X(at<float>(pos, 0x8)) - X(c->z);
            const X dot = X(dz) * pz + px * X(dx);
            if (dot < X(0.0f)) {  // test ah, 5; jp: less only (0x43c518)
                if (at<u32>(p, 0x70) == at<u32>(town_of(g), 0x1dc) && at<int32_t>(p, 0x6c) > 0) {
                    ++at<u32>(p, 0x5c);
                    const int32_t lap = at<int32_t>(p, 0x60);
                    if (lap < at<int32_t>(p, 0x68)) at<int32_t>(p, 0x68) = lap;
                    at<int32_t>(p, 0x64) = lap;
                    at<u32>(p, 0x60) = 0;
                }
                at<u32>(p, 0x70) = at<u32>(m, 0x10);
                ++at<u32>(p, 0x6c);
            }
        }
        if (at<u32>(p, 0x74) != room) {
            at<u32>(p, 0x78) = at<u32>(p, 0x74);
            at<u32>(p, 0x74) = room;
        }
        if (net_client(g)) continue;
        if (!player_finished_0x42b240(p) && at<int32_t>(p, 0x5c) >= at<int32_t>(g, kLaps))
            player_set_48_0x42b250(p, at<u32>(g, kClock));
        if (u8* d = vcall<u8*>(p, 1)) ai_think(d, g);
    }
}

}  // namespace pux::pue2::game
