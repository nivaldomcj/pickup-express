// The state machine's glue (docs/game/pickup-exe.md, "The state machine,
// completed"; inventory step 9), ported from the assembly: entering, leaving
// and running states 1 (menus), 2 (screens between races) and 3 (the race),
// whose dispatcher is the frame tick 0x419130 (frame.h), and the screen mode
// 0x41b4a0. The menus are another area's: called through pending/modes.def.
//
// Game fields: +0x294 state, +0x298 / +0x29c its sub-states (1 / 2), +0x2a0
// game mode, +0x2a4 player mode (2 network, 3 ?), +0x94 the active menu
// (+0x98..+0xd0 the menus), +0x10ac network host, +0x12c4 the language
// table, +0x12dc the local player, +0x1228 the championship's difficulty.
#pragma once

#include "cc/gtdevice.h"
#include "cc/gtimage.h"
#include "cc/gttexture.h"
#include "game/content.h"
#include "game/gamemodes.h"
#include "game/lang.h"
#include "game/leaf.h"
#include "game/messages.h"
#include "game/pending.h"
#include "game/player.h"
#include "game/ai.h"
#include "game/camera.h"
#include "game/menu.h"

namespace pux::pue2::game {

namespace st {
constexpr unsigned kMenu = 0x94, kState = 0x294, kSub = 0x298, kSub2 = 0x29c, kMode = 0x2a0, kNet = 0x2a4, kHost = 0x10ac,
                   kLang = 0x12c4, kLocal = 0x12dc;
// "Connecting" (state 2, sub-state 4) or a network client: the test the
// original repeats inline.
inline bool joining(Game* g) {
    return (at<u32>(g, kState) == 2 && at<u32>(g, kSub2) == 4) || (at<u32>(g, kNet) == 2 && !at<u8>(g, kHost));
}
// The menu at `off` made active: 0x428c10 (+0x44 = 1, +0x48 = +0x4c = 0),
// then 0x428c00 (+0x50 = 0).
inline void open_menu(Game* g, unsigned off) {
    set_ptr(g, kMenu, ptr<u8>(g, off));
    menu_activate_0x428c10(ptr<u8>(g, kMenu));
    obj_0x428c00(ptr<u8>(g, kMenu));
}
// The active menu deactivated (+0x44 = 0) and dropped.
inline void close_menu(Game* g) {
    at<u8>(ptr<u8>(g, kMenu), 0x44) = 0;
    at<u32>(g, kMenu) = 0;
}
// A GtImage the game holds at `off` destroyed, freed and its slot cleared.
inline void free_image(Game* g, unsigned off) {
    if (GtImage* p = ptr<GtImage>(g, off)) p->GtImage::~GtImage(), ::operator delete(p);
    at<u32>(g, off) = 0;
}
// 0x40f190 (settings, format, ...): cdecl, unlocks an item (another area's;
// states.cpp); `arg` for a format with a %s.
void unlock(void* settings, const char* fmt, const char* arg = nullptr);
// The CD audio stopped, as 0x419730 inlines it: with music (+0x20) on a
// drive (+0x21 clear, the device +0x8), MCI_STOP (mciSendCommandA), the
// track +0xc = 0, playing +0x18 = 0 (states.cpp).
void cd_stop(Game* g);
// 0x40ec10 (settings, format, ...) as the original calls it (cdecl).
inline bool locked(void* settings, const char* fmt, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    const bool r = config_is_locked_0x40ec10(settings, fmt, ap);
    __builtin_va_end(ap);
    return r;
}
// The active menu's item named by language string `id` (0x429390, not
// searching submenus).
inline u8* item_named(Game* g, u32 id) {
    return static_cast<u8*>(menuitem_find_0x429390(ptr<u8>(g, kMenu), lang_get_0x411850(ptr<u8>(g, kLang), id), 0));
}
// Is the menu item's text (+0x1c) language string `id`.
inline bool item_is(Game* g, u8* item, u32 id) { return !crt::stricmp(ptr<const char>(item, 0x1c), lang_get_0x411850(ptr<u8>(g, kLang), id)); }
// A float of the game moved toward 0 by the frame time, stopping at 0.
template <class X>
void settle(Game* g, unsigned off) {
    const X v = X(at<float>(g, off));
    if (v > X(0.0f)) {  // and 0x4100; jne: greater only
        const X t = v - X(at<float>(g, gm::kFrameSeconds));
        at<float>(g, off) = F(t);
        if (t < X(0.0f)) at<u32>(g, off) = 0;
    } else if (v < X(0.0f)) {  // test ah, 5; jp: less only
        const X t = X(at<float>(g, gm::kFrameSeconds)) + v;
        at<float>(g, off) = F(t);
        if (t > X(0.0f)) at<u32>(g, off) = 0;
    }
}
// mixerGetControlDetailsA(mixer 0, the control +0x1c, one channel, 4 bytes)
// into *value: 0 on success (states.cpp).
u32 mixer_value(Game* g, u32* value);
// 0x41a190 (message, a, type): msg_init with the size 0x50 (a town's name
// at +0x10).
inline void* msg_init_0x41a190(void* msg, u32 a, u32 type) {
    msg_init(msg, a, type);
    at<u32>(msg, 0xc) = 0x50;
    return msg;
}
// The town named like `t` (+0x154) made the game's (+0x12c8) and announced
// (message 0xf with its name; 0x40f780); nothing if none has that name.
inline void announce_town(Game* g, const char* name) {
    u8* t = game_next_town_0x41beb0(g, nullptr);
    while (t && crt::stricmp(ptr<const char>(t, 0x154), name)) t = game_next_town_0x41beb0(g, t);
    if (!t) return;
    u8 msg[0x50];
    set_ptr(g, 0x12c8, t);
    msg_init_0x41a190(msg, 0, 0xf);
    const char* s = ptr<const char>(ptr<u8>(g, 0x12c8), 0x154);
    char* d = reinterpret_cast<char*>(msg + 0x10);
    while ((*d++ = *s++)) {
    }
    msg_broadcast_0x40f780(msg, g, 1);
}
}  // namespace st

// 0x41a540: state 1's frame (states.h, below).
template <class X>
void state1_frame_0x41a540(Game* g);

// 0x41a1c0: entering state 3 (the race). The menu: +0xb8 when connecting or
// a network client, +0xbc in player mode 3, else +0xb4. The camera shot
// +0x12a8 = 2, +0x12ac..+0x12ae = 0, the zoom +0x12b0 = 35.0. Every player:
// +0x1a = 0, +0x20 = -1.0, no restart (+0x2c, +0x2d); a computer driver
// (slot 1) reset (its slot 3). Then the mode's enter function.
template <class X>
void state3_enter_0x41a1c0(Game* g) {
    using namespace st;
    if (joining(g)) {
        at<u32>(g, kMenu) = at<u32>(g, 0xb8);
    } else if (at<u32>(g, kNet) == 3) {
        at<u32>(g, kMenu) = at<u32>(g, 0xbc);
    } else {
        at<u32>(g, kMenu) = at<u32>(g, 0xb4);
    }
    at<u32>(g, 0x12a8) = 2;
    at<u8>(g, 0x12ac) = 0;
    at<u8>(g, 0x12ad) = 0;
    at<u8>(g, 0x12ae) = 0;
    at<u32>(g, 0x12b0) = 0x420c0000;  // 35.0f
    for (u8* p = game_next_player_0x41be00(g, nullptr); p; p = game_next_player_0x41be00(g, p)) {
        at<u8>(p, 0x1a) = 0;
        at<u32>(p, 0x20) = 0xbf800000;  // -1.0f
        at<u8>(p, 0x2c) = 0;
        at<u8>(p, 0x2d) = 0;
        if (u8* d = vcall<u8*>(p, 1)) vcall(d, 3);
    }
    switch (at<u32>(g, kMode)) {
    case 1: mode1_enter_0x4059a0<X>(g); break;
    case 2: mode2_enter_0x407440<X>(g); break;
    case 3: mode3_enter_0x406830<X>(g); break;
    case 4: mode4_enter_0x405280<X>(g); break;
    default: break;
    }
}

// 0x41a320: leaving state 2, by sub-state +0x29c: 5 (results) each player's
// money +0x4c += its points +0x54; 8 (championship won) the unlocks of the
// difficulty +0x1228 ("Easy", "Medium", "Hard"); 11-13 the menu dropped; 14
// and 15 also the images +0x11b8 / +0x11bc freed.
template <class X>
void state2_leave_0x41a320(Game* g) {
    using namespace st;
    switch (at<u32>(g, kSub2)) {
    case 5:
        for (u8* p = game_next_player_0x41be00(g, nullptr); p; p = game_next_player_0x41be00(g, p))
            at<float>(p, 0x4c) = F(X(at<int32_t>(p, 0x54)) + X(at<float>(p, 0x4c)));
        return;
    case 8: {
        void* cfg = ptr<u8>(g, 0x74);
        const char* level = ptr<const char>(g, 0x1228);
        // The unlock lists' strings: "Championship: Medium", "Gamemode: Stuntrace", ...
        static const u32 easy[] = {0x4428a8, 0x4417f8, 0x4417e4};
        static const u32 medium[] = {0x442894, 0x442934, 0x44291c, 0x4417f8, 0x4417e4, 0x4417e4};
        static const u32 hard[] = {0x442934, 0x44291c, 0x442908, 0x4428f4, 0x4428d8, 0x4428c0, 0x4417f8, 0x4417e4, 0x441ac4};
        const u32* list = nullptr;
        unsigned n = 0;
        if (!crt::stricmp(level, exe::str(0x442d9c))) list = easy, n = 3;          // "Easy"
        else if (!crt::stricmp(level, exe::str(0x441c88))) list = medium, n = 6;   // "Medium"
        else if (!crt::stricmp(level, exe::str(0x441c78))) list = hard, n = 9;     // "Hard"
        for (unsigned i = 0; i < n; ++i) unlock(cfg, exe::str(list[i]));
        return;
    }
    case 11:
    case 12:
    case 13: close_menu(g); return;
    case 14: free_image(g, 0x11b8), close_menu(g); return;
    case 15: free_image(g, 0x11bc), close_menu(g); return;
    default: return;
    }
}

// 0x41b2c0: state 2's frame, by sub-state +0x29c: 1 the local player's
// state (message 0xa: id, +0x20 or 0.0 when below) to the host and everyone;
// 3 (loaded) when everyone is ready (network host: every human's +0x1a;
// message 0xe), the town's CD track and state 3; a network client waits; 4
// (connecting) after 5 s back to the menus (sub-state 1, state 1); 5 the
// time +0x1148 runs; 9 +0x58 rises at 25 per second; 10 the help text
// scrolls (+0x5c, by the keys +0x64 / +0x65, the static speed 0x443b18),
// kept between 0 and (lines +0x60 - 33) x 15.
template <class X>
void state2_frame_0x41b2c0(Game* g) {
    using namespace st;
    switch (at<u32>(g, kSub2)) {
    case 1: {
        u8 msg[0x18];
        msg_init(msg, 0, 0xa);
        u8* p = ptr<u8>(g, kLocal);
        at<u32>(msg, 0xc) = 0x18;
        at<u32>(msg, 0x10) = at<u32>(p, 0x34);
        // fcomp [0x43c518]; test ah, 5; jp: below zero 0.0, else the value (through the FPU)
        at<float>(msg, 0x14) = X(at<float>(p, 0x20)) < X(0.0f) ? 0.0f : F(X(at<float>(p, 0x20)));
        msg_send_host_0x40f8c0(msg, g, 0);
        msg_broadcast_0x40f780(msg, g, 0);
        return;
    }
    case 3: {
        if (at<u32>(g, kState) == 2 && at<u32>(g, kSub2) == 4) return;
        if (at<u32>(g, kNet) == 2) {
            if (!at<u8>(g, kHost)) return;
            u8 ready = 1;
            for (u8* p = game_next_player_0x41be00(g, nullptr); p; p = game_next_player_0x41be00(g, p))
                if (!at<u8>(p, 0x18)) ready &= at<u8>(p, 0x1a);
            if (!ready) return;
            u8 msg[0x10];
            msg_init(msg, 0, 0xe);
            msg_broadcast_0x40f780(msg, g, 1);
        }
        if (const u32 track = at<u32>(ptr<u8>(g, 0x12c8), 0x134)) fn_0x4243e0(g, track);
        at<u32>(g, 0x284) = 3;
        return;
    }
    case 4:
        if (at<i64>(g, 0x10e0) > gm::add64(at<i64>(g, 0x10f8), 500000)) {
            at<u32>(g, 0x288) = 1;
            at<u32>(g, 0x284) = 1;
        }
        return;
    case 5: at<i64>(g, 0x1148) = gm::add64(at<i64>(g, 0x1148), at<i64>(g, gm::kFrameTicks)); return;
    case 9: at<float>(g, 0x58) = F(X(at<float>(g, gm::kFrameSeconds)) * X(25.0f) + X(at<float>(g, 0x58))); return;  // 0x43c570
    case 10: {
        int32_t& speed = exe::ref<int32_t>(0x443b18);
        int32_t v = speed;
        if (at<u8>(g, 0x64)) v -= 20;
        else if (at<u8>(g, 0x65)) v += 20;
        if (v > 10) speed = v - 10;
        else if (v < -10) speed = v + 10;
        else speed = 0;
        const X y = X(speed) * X(at<float>(g, gm::kFrameSeconds)) + X(at<float>(g, 0x5c));
        const float yf = F(y);
        at<float>(g, 0x5c) = yf;
        if (y < X(0.0f)) {  // test ah, 5; jp: less only (0x43c518)
            at<u32>(g, 0x5c) = 0;
            speed = 0;
            return;
        }
        const X end = X(int32_t(at<u32>(g, 0x60) - 0x21)) * X(15.0f);  // 0x43c6bc
        if (X(yf) > end) {  // and 0x4100; jne: greater only
            at<float>(g, 0x5c) = F(end);
            speed = 0;
        }
        return;
    }
    default: return;
    }
}

// 0x4193e0: entering state 1 (the menus), by sub-state +0x298 (states.cpp).
void state1_enter_0x4193e0(Game* g);

namespace st {
// The towns the game mode can use (0x41b7b3, 0x41a92c): its flag (+0x145
// Delivery, +0x146 Formula, +0x147 Thunder), not hidden (+0x144) unless the
// game's +0x12c3, and with a picture (+0x178's texture).
inline bool town_usable(Game* g, u8* t) {
    const u32 mode = at<u32>(g, kMode);
    if (mode == 1 && !at<u8>(t, 0x145)) return false;
    if (mode == 2 && !at<u8>(t, 0x146)) return false;
    if (mode == 3 && !at<u8>(t, 0x147)) return false;
    if (!at<u8>(g, 0x12c3) && at<u8>(t, 0x144)) return false;
    return ptr<GtTextureReference>(t, 0x178)->GetTexture() != nullptr;
}
// The network host's lobby (state 1, sub-state 3, the menu open): "start"
// (lang 0x24) enabled (+0x19 = 0) when every human is ready (+0x1a) with a
// loaded vehicle type (+0x40, 0x4313d0), there are two humans or more, and
// the town and the local vehicle are not locked; then the game's info
// (0x1258, the mode, the humans, "%s's Game", the town) to both host links
// (0x401060).
void host_lobby(Game* g);
}  // namespace st

// 0x41a540: state 1's frame, by sub-state +0x298.
//   1 (title): +0x127c settles to 0; past 40 s idle (+0x1288) the attract
//     demo: a random Delivery town (+0x145) announced (message 0xf), player
//     mode 0, the AI drivers (0x41c190) and a DemoAI (0xc0: 0x40bbb0,
//     0x40bc50) made, the camera on the first player's car (0x438cd0), mode
//     4, sub-state +0x28c = 1, state 2 (+0x1168 cleared before 300 s);
//     before that the title menu reopened if closed.
//   2 (server list): back to sub-state 1 when the menu closes; "Polling
//     Servers" every second (+0x10f8); servers silent for 10 s dropped.
//   3 (game setup): +0x1278, +0x1280, +0x1284 settle to 0; +0x54 falls to
//     -80. The menu closed: the network links shut (slot 5), every player
//     deleted, back to sub-state 1. Open: +0x12a0 runs when set; the host's
//     lobby, a client's or the single player's "start" items enabled.
//   Others (and 1, 2): +0x54 rises to 0.
// Then the selected item's arrows (+0x161f / +0x1620: a previous / next
// item; +0x1621 / +0x1622 the left / right arrows by the item: towns,
// values, drivers and players, the two volumes, the on/off choices).
template <class X>
void state1_frame_0x41a540(Game* g) {
    using namespace st;
    const u32 sub = at<u32>(g, kSub);
    const X dt = X(at<float>(g, gm::kFrameSeconds));
    if (sub == 3) {
        settle<X>(g, 0x1278);
        settle<X>(g, 0x1280);
        settle<X>(g, 0x1284);
        if (X(at<float>(g, 0x54)) > X(-80.0f))  // 0x43d990; and 0x4100; jne: greater only
            at<float>(g, 0x54) = F(X(at<float>(g, 0x54)) - (X(at<float>(g, 0x54)) + X(85.0f)) * dt * X(5.0f));  // 0x43d98c, 0x43c580
        if (X(at<float>(g, 0x54)) < X(-80.0f)) at<u32>(g, 0x54) = 0xc2a00000;  // test ah, 5; jp: less only; -80.0f
    } else {
        if (sub == 1) settle<X>(g, 0x127c);
        if (X(at<float>(g, 0x54)) < X(0.0f))
            at<float>(g, 0x54) = F(X(at<float>(g, 0x54)) - (X(at<float>(g, 0x54)) - X(5.0f)) * dt * X(5.0f));
        if (X(at<float>(g, 0x54)) > X(0.0f)) at<u32>(g, 0x54) = 0;
    }
    switch (sub) {
    case 1: {
        const X t = dt + X(at<float>(g, gm::kDemoTimer));
        at<float>(g, gm::kDemoTimer) = F(t);
        if (!(t > X(40.0f))) {  // 0x43c978; and 0x4100; jne
            if (!at<u8>(ptr<u8>(g, kMenu), 0x44)) menu_activate_0x428c10(ptr<u8>(g, kMenu));
            break;
        }
        if (t < X(300.0f)) at<u8>(g, gm::kEndless) = 0;  // 0x43c974; test ah, 5; jp
        int32_t n = 0;
        for (u8* t2 = game_next_town_0x41beb0(g, nullptr); t2; t2 = game_next_town_0x41beb0(g, t2))
            if (at<u8>(t2, 0x145)) ++n;
        if (!n) break;
        int32_t k = crt::rand() % n;
        if (k < 0) break;
        u8* town = nullptr;
        do {
            do town = game_next_town_0x41beb0(g, town);
            while (town && !at<u8>(town, 0x145));
        } while (--k >= 0);  // dec; jns (past the end the walk starts again)
        if (!town) break;
        announce_town(g, ptr<const char>(town, 0x154));
        at<u32>(g, st::kNet) = 0;
        at<u32>(g, 0x1170) = 0;
        game_create_drivers_0x41c190(g);
        void* mem = ::operator new(0xc0);
        u8* demo = mem ? static_cast<u8*>(demoai_ctor_0x40bbb0(mem, g)) : nullptr;
        demoai_setup_0x40bc50(demo);
        at<u8>(demo, 0x1d) = 0;
        if (u8* car = ptr<u8>(ptr<u8>(g, 0x1230), 0x44)) {
            set_ptr(g, 0x12e0, car);
            car_camera_0x438cd0<pux::cc::Real>(car, 1);
        }
        at<u32>(g, 0x290) = 4;
        at<u32>(g, 0x28c) = 1;
        at<u32>(g, 0x284) = 2;
        return;
    }
    case 2: {
        if (!at<u8>(ptr<u8>(g, kMenu), 0x44)) {
            at<u32>(g, 0x288) = 1;
            at<u32>(g, 0x284) = at<u32>(g, kState);
            break;
        }
        if (at<i64>(g, 0x10e0) > gm::add64(at<i64>(g, 0x10f8), 100000)) {
            sys::log(g, exe::str(0x441c08));  // "Polling Servers"
            vcall(ptr<u8>(g, 0x10b4), 6, u32(0x4dbc));
            at<i64>(g, 0x10f8) = at<i64>(g, 0x10e0);
        }
        for (u8* s = ptr<u8>(g, 0x1254); s;) {
            u8* next = ptr<u8>(s, 0x0);
            if (at<i64>(g, 0x10e0) > gm::add64(at<i64>(s, 0x10), 1000000)) server_dtor_0x4287e0(s), ::operator delete(s);
            s = next;
        }
        break;
    }
    case 3: {
        if (!at<u8>(ptr<u8>(g, kMenu), 0x44)) {
            if (at<u32>(g, kNet) == 2 && at<u8>(g, kHost)) {
                vcall(ptr<u8>(g, 0x10b4), 5);
                vcall(ptr<u8>(g, 0x10b0), 5);
            } else if (joining(g)) {
                vcall(ptr<u8>(g, 0x10b4), 5);
            }
            while (u8* p = ptr<u8>(g, 0x1230)) vcall<void*>(p, 0, 1);
            at<u32>(g, 0x288) = 1;
            at<u32>(g, 0x284) = at<u32>(g, kState);
            break;
        }
        if (ptr<u8>(g, 0x128c) && at<i64>(g, 0x12a0) != -1) at<i64>(g, 0x12a0) = gm::add64(at<i64>(g, 0x12a0), at<i64>(g, gm::kFrameTicks));
        void* cfg = ptr<u8>(g, 0x74);
        if (at<u32>(g, kNet) == 2 && at<u8>(g, kHost)) {
            host_lobby(g);
        } else if (joining(g)) {
            if (u8* item = item_named(g, 0x25)) {
                const bool ok = !locked(cfg, exe::str(0x441ac4), player_vehicle_name_0x42b2d0(ptr<u8>(g, kLocal))) &&
                                vehicletype_loaded_0x4313d0(ptr<u8>(ptr<u8>(g, kLocal), 0x40));
                at<u8>(item, 0x19) = ok ? 0 : 1;
            }
            u8* a = item_named(g, 0x11);
            u8* b = item_named(g, 0x13);
            u8* c = item_named(g, 0x12);
            if (a && b && c) {
                const u8 v = at<u8>(ptr<u8>(g, kLocal), 0x1a) ? 1 : 0;
                at<u8>(a, 0x19) = v, at<u8>(b, 0x19) = v, at<u8>(c, 0x19) = v;
            }
        } else if (u8* item = item_named(g, 0x24)) {
            u8* town = ptr<u8>(g, 0x12c8);
            bool off = town && locked(cfg, exe::str(0x441aec), ptr<const char>(town, 0x154));  // "Town: %s"
            if (!off) off = locked(cfg, exe::str(0x441ac4), player_vehicle_name_0x42b2d0(ptr<u8>(g, kLocal)));  // "Vehicle: %s"
            if (!off) off = !vehicletype_loaded_0x4313d0(ptr<u8>(ptr<u8>(g, kLocal), 0x40));
            at<u8>(item, 0x19) = off ? 1 : 0;
        }
        break;
    }
    default:
        break;
    }
    u8* menu = ptr<u8>(g, kMenu);
    if (!menu) return;
    u8* item = ptr<u8>(menu, 0x50);
    if (!item) return;
    at<u8>(g, 0x161f) = menu_prev_0x4290e0(menu, item, 0) != nullptr;
    at<u8>(g, 0x1620) = menu_next_0x429130(ptr<u8>(g, kMenu), item, 0) != nullptr;
    if (item_is(g, item, 0x14)) {  // the town
        int32_t n = 0;
        for (u8* t = game_next_town_0x41beb0(g, nullptr); t; t = game_next_town_0x41beb0(g, t))
            if (town_usable(g, t)) ++n;
        at<u8>(g, 0x1621) = at<u8>(g, 0x1622) = n > 1;
        return;
    }
    if (item_is(g, item, 0x2f) || item_is(g, item, 0x30) || item_is(g, item, 0x31)) {  // a value
        u8* v = ptr<u8>(item, 0x30);
        at<u8>(g, 0x1621) = at<int32_t>(v, 0x20) > 0;
        at<u8>(g, 0x1622) = int32_t(at<u32>(v, 0x20) + 4) < at<int32_t>(v, 0x24);
        return;
    }
    if (item_is(g, item, 0x19)) {  // the computer drivers
        int32_t n = 0;
        for (u8* d = game_next_driver_0x41be50(g, nullptr); d; d = game_next_driver_0x41be50(g, d)) ++n;
        at<u8>(g, 0x1621) = at<u32>(g, kNet) == 2 ? n > 0 : n > 1;
        at<u8>(g, 0x1622) = int32_t(game_count_players_0x41bed0(g)) < 6;
        return;
    }
    X level;
    if (item_is(g, item, 0x70)) {  // the sound volume (+0x12f0's +0xc)
        level = X(at<float>(ptr<u8>(g, 0x12f0), 0xc));
    } else if (item_is(g, item, 0x71)) {  // the CD volume, from the mixer
        u32 value = 0;
        if (at<u8>(g, 0x21) || mixer_value(g, &value)) {
            at<u8>(g, 0x1622) = 1;
            at<u8>(g, 0x1621) = 0;  // 0.0 > 0.0
            return;
        }
        level = X(i64(value)) * X(exe::ref<float>(0x43c910));  // fild qword: 0..65535 / 65535
    } else {  // an on/off choice
        bool any = false;
        static const u32 ids[] = {0x13, 0x12, 0x2a, 0x15, 0x16, 0x17, 0x2b};
        for (u32 id : ids) any = item_is(g, item, id) || any;
        at<u8>(g, 0x1622) = at<u8>(g, 0x1621) = any;
        return;
    }
    at<u8>(g, 0x1622) = level < X(1.0f);  // 0x43c548; test ah, 5; jp
    at<u8>(g, 0x1621) = level > X(0.0f);  // and 0x4100; jne
}

namespace st {
inline GtDevice* device(Game* g) { return ptr<GtDevice>(g, 0x12e8); }
// The loading screen's background: the picture +0x11b0 written to the
// screen at (0, 211), the town's picture (+0x178) at (26, 234), and the
// caption (lang `id`) in the font +0x1654 at (26, 225).
inline void loading_screen(Game* g, u32 id) {
    device(g)->WriteScreen(ptr<GtImage>(g, 0x11b0), 0, 0xd3);
    u8* town = ptr<u8>(g, 0x12c8);
    if (ptr<GtTextureReference>(town, 0x178)->GetTexture())
        device(g)->Blit(ptr<GtTextureReference>(ptr<u8>(g, 0x12c8), 0x178)->GetTexture(), 26.0f, 234.0f, false);
    u8* font = ptr<u8>(g, 0x1654);
    at<u32>(font, 0x10) = 0;
    at<u32>(font, 0x14) = 1;
    ptr<GtFont>(g, 0x1654)->Print(26.0f, 225.0f, lang_get_0x411850(ptr<u8>(g, kLang), id));
}
// A GtImage (0x50) loaded from `file` in the screen's format into the game's
// `off`, unless there is one; dropped if it does not load.
inline void load_image(Game* g, unsigned off, u32 file) {
    if (at<u32>(g, off)) return;
    set_ptr(g, off, cc_new<GtImage>());  // new (0x50), GtImage::GtImage
    const GT_FMT f = device(g)->GetScreenFormat();
    if (ptr<GtImage>(g, off)->LoadAs(const_cast<char*>(exe::str(file)), f, false, true)) return;
    free_image(g, off);
}
}  // namespace st

// 0x419730: entering state 2 (the screens between races), by sub-state
// +0x29c:
//   1 (loading a race): the CD stopped; a championship (player mode 3) moves
//     to its next race (+0x1228: +0x20 the index, +0x28 the races, 0x30
//     each: the town's name, +0x20 the time option, +0x24, +0x28 the
//     packages): the town unlocked and announced (message 0xf), the time
//     option (0-4) announced (message 0xc), +0x1170, +0x1174, +0x24 = 0, the
//     AI drivers (0x41c190), the points cleared; otherwise +0x1174 = the
//     players. Two frames of the loading screen (lang 0x3b, or 0x3c for the
//     demo; a championship's players' portraits, the local one framed, and
//     names). The humans not ready (+0x1a = 0, +0x20 = -1.0); the town loaded
//     (0x423dc0; failing: the menus, sub-state 1 for the demo, else 3).
//     Loaded: the local player ready; a championship goes on to sub-state
//     +0x28c = 2, a network game to 3, else the town's CD track and state 3.
//   2 two frames of "100%" (lang 0x4c, a bar), 3 two frames of lang 0x3d and
//     message 0xb to the host; 5 +0x1148 = 0; 6 the local player's +0x50 +=
//     +0x4c; 7 the debug lines and, single player in modes 1-2, the first
//     usable town (+0x12cc; it waits forever for one); 9 +0x58 = -25.0; 10
//     the help text at the top; 11-13 the menus +0xc0, +0xc4, +0xc8 (13: the
//     points cleared); 14, 15 the menus +0xcc, +0xd0 and the pictures
//     "Menu\quit.gti", "Menu\info-gfun.gti" (+0x11b8, +0x11bc).
template <class X>
void state2_enter_0x419730(Game* g) {
    using namespace st;
    switch (at<u32>(g, kSub2)) {
    case 1: {
        cd_stop(g);
        if (at<u32>(g, kNet) == 3) {
            u8* champ = ptr<u8>(g, 0x1228);
            u8* race = exe::ptr<u8>(at<u32>(champ, 0x28)) + at<int32_t>(champ, 0x20) * 0x30;  // the races: an address in .data
            unlock(ptr<u8>(g, 0x74), exe::str(0x441aec), reinterpret_cast<const char*>(race));  // "Town: %s"
            announce_town(g, reinterpret_cast<const char*>(race));
            int32_t opt = at<int32_t>(race, 0x20);
            if (opt >= 5) opt = 0;
            else if (opt < 0) opt = 4;
            if (u32(opt) != at<u32>(g, 0x116c)) {
                at<int32_t>(g, 0x116c) = opt;
                u8 msg[0x14];
                msg_init(msg, 0, 0xc);
                at<u32>(msg, 0x10) = at<u32>(g, 0x116c);
                at<u32>(msg, 0xc) = 0x14;
                msg_broadcast_0x40f780(msg, g, 1);
            }
            at<u32>(g, 0x1170) = at<u32>(race, 0x24);
            at<u32>(g, 0x1174) = at<u32>(race, 0x28);
            at<u8>(g, 0x24) = 0;
            game_create_drivers_0x41c190(g);
            for (u8* p = game_next_player_0x41be00(g, nullptr); p; p = game_next_player_0x41be00(g, p)) {
                at<u32>(p, 0x4c) = 0;
                at<u32>(p, 0x48) = 0;
            }
        } else {
            at<u32>(g, 0x1174) = game_count_players_0x41bed0(g);
        }
        for (int frame = 2; frame; --frame) {
            device(g)->Clear();
            loading_screen(g, at<u32>(g, kMode) == 4 ? 0x3c : 0x3b);
            if (at<u32>(g, kNet) == 3) {
                const int32_t n = int32_t(game_count_players_0x41bed0(g));
                float x = F(X(device(g)->screen_w) * X(0.5f) - X(n) * X(74.0f) * X(0.5f));  // 0x43c524, 0x43c970
                for (u8* p = game_next_player_0x41be00(g, nullptr); p; p = game_next_player_0x41be00(g, p)) {
                    GtTexture* face = ptr<GtTextureReference>(ptr<u8>(p, 0x3c), 0x18)->GetTexture();
                    if (p == ptr<u8>(g, kLocal)) {
                        device(g)->Fill(CcColorInt{0xffffffffu}, F(X(x) - X(2.0f)), 98.0f, 68.0f, 68.0f, false);  // 0x43c758
                        device(g)->Fill(CcColorInt{0}, x, 100.0f, 64.0f, 64.0f, false);
                    }
                    if (face) device(g)->Blit(face, x, 100.0f, false);
                    u8* font = ptr<u8>(g, 0x164c);
                    at<u32>(font, 0x10) = 1;
                    at<u32>(font, 0x14) = 0;
                    ptr<GtFont>(g, 0x164c)->Print(F(X(x) + X(32.0f)), 170.0f, player_name_0x42b2a0(p));  // 0x43c54c
                    x = F(X(x) + X(74.0f));
                }
            }
            device(g)->Present();
        }
        for (u8* h = game_next_human_0x41be20(g, nullptr); h; h = game_next_human_0x41be20(g, h)) {
            at<u8>(h, 0x1a) = 0;
            at<u32>(h, 0x20) = 0xbf800000;  // -1.0f
        }
        if (!game_load_town_0x423dc0<X>(g)) {
            at<u32>(g, 0x288) = at<u32>(g, kMode) == 4 ? 1 : 3;
            at<u32>(g, 0x284) = at<u32>(g, kState);
            at<u32>(g, 0x284) = 1;
            return;
        }
        if (u8* p = ptr<u8>(g, kLocal)) at<u8>(p, 0x1a) = 1;
        if (at<u32>(g, kNet) == 3) {
            at<u32>(g, 0x28c) = 2;
            at<u32>(g, 0x284) = at<u32>(g, kState);
        } else if (at<u32>(g, kNet) == 2) {
            at<u32>(g, 0x28c) = 3;
            at<u32>(g, 0x284) = at<u32>(g, kState);
        } else {
            if (const u32 track = at<u32>(ptr<u8>(g, 0x12c8), 0x134)) fn_0x4243e0(g, track);
            at<u32>(g, 0x284) = 3;
        }
        return;
    }
    case 2:
        for (int frame = 2; frame; --frame) {
            loading_screen(g, 0x4c);
            const float w = F(X(device(g)->screen_w) - X(255.0f));  // 0x43c56c
            device(g)->Fill(CcColorInt{0xff2e4851u}, 255.0f, 250.0f, w, 16.0f, GT_ALPHA_BLEND, false);
            u8* font = ptr<u8>(g, 0x164c);
            at<u32>(font, 0x10) = 0;
            at<u32>(font, 0x14) = 1;
            ptr<GtFont>(g, 0x164c)->Printf(258.0f, 258.0f, const_cast<char*>(exe::str(0x441c4c)));  // "100%%"
            device(g)->Present();
        }
        return;
    case 3: {
        for (int frame = 2; frame; --frame) {
            loading_screen(g, 0x3d);
            device(g)->Present();
        }
        u8 msg[0x10];
        msg_init(msg, 0, 0xb);
        msg_send_host_0x40f8c0(msg, g, 1);
        return;
    }
    case 5: at<i64>(g, 0x1148) = 0; return;
    case 6:
        if (u8* p = ptr<u8>(g, kLocal)) at<float>(p, 0x50) = F(X(at<float>(p, 0x4c)) + X(at<float>(p, 0x50)));
        return;
    case 7: {
        crt::output_debug_string(exe::str(0x441c3c));  // "running yes\n"
        char line[0x100];
        at<u32>(g, 0x12cc) = 0;
        at<u32>(g, 0x12d0) = 0;
        at<u32>(g, 0x12d4) = 1;
        at<u32>(g, 0x12d8) = 3;
        crt::sprintf(line, exe::str(0x441c18), at<u32>(g, kNet), at<u32>(g, kMode));  // "playermode: %ld, game-mode: %ld\n"
        crt::output_debug_string(line);
        if (at<u32>(g, kNet) != 0 || (at<u32>(g, kMode) != 1 && at<u32>(g, kMode) != 2)) return;
        u8* t = nullptr;
        do t = game_next_town_0x41beb0(g, t);  // past the end it starts again
        while (!t || !town_usable(g, t));
        set_ptr(g, 0x12cc, t);
        at<u32>(g, 0x12d4) = 1;
        at<u32>(g, 0x12d8) = 3;
        return;
    }
    case 9: at<u32>(g, 0x58) = 0xc1c80000; return;  // -25.0f
    case 10:
        at<u8>(g, 0x64) = 0;
        at<u8>(g, 0x65) = 0;
        at<u32>(g, 0x5c) = 0;
        return;
    case 11: open_menu(g, 0xc0); return;
    case 12: open_menu(g, 0xc4); return;
    case 13:
        for (u8* p = game_next_player_0x41be00(g, nullptr); p; p = game_next_player_0x41be00(g, p)) {
            at<u32>(p, 0x4c) = 0;
            at<u32>(p, 0x50) = 0;
            at<u32>(p, 0x48) = 0;
        }
        open_menu(g, 0xc8);
        return;
    case 14:
        open_menu(g, 0xcc);
        load_image(g, 0x11b8, 0x441c68);  // "Menu\quit.gti"
        return;
    case 15:
        open_menu(g, 0xd0);
        load_image(g, 0x11bc, 0x441c54);  // "Menu\info-gfun.gti"
        return;
    default: return;
    }
}

}  // namespace pux::pue2::game
