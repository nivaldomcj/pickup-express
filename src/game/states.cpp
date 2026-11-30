// The state machine's glue without x87 templates (states.h).
#include "game/states.h"

#include "cc/camera.h"
#include "cc/gtdevice.h"
#include "game/ai.h"
#include "game/menu.h"
#include "game/game.h"
#include "game/settings.h"

namespace pux::game {

[[noreturn]] void not_ported(unsigned addr, const char* name);  // pending.cpp

namespace st {
void unlock(void* settings, const char* fmt, const char* arg) {
#ifdef PUX_SUBST
    if (arg) orig<void(PUX_CDECL*)(void*, const char*, ...)>(0x40f480)(settings, fmt, arg);
    else orig<void(PUX_CDECL*)(void*, const char*, ...)>(0x40f480)(settings, fmt);
#else
    if (arg) config_unlockf(settings, fmt, arg);  // settings.cpp
    else config_unlockf(settings, fmt);
#endif
}

void cd_stop(Game* g) {
    if (!at<u8>(g, 0x20) || at<u8>(g, 0x21) || !at<u32>(g, 0x8)) return;
#ifdef PUX_SUBST
    u32 params[4];  // MCI_GENERIC_PARMS, not filled (the original passes its stack as it is)
    (**reinterpret_cast<u32(__stdcall**)(u32, u32, u32, void*)>(0x43d424))(at<u32>(g, 0x8), 0x808, 0, params);  // MCI_STOP
#endif
    // Natively no CD audio yet (the platform layer, step 11): only the state.
    at<u32>(g, 0xc) = 0;
    at<u8>(g, 0x18) = 0;
}
u32 mixer_value(Game* g, u32* value) {
    // MIXERCONTROLDETAILS: cbStruct, dwControlID, cChannels, cMultipleItems, cbDetails, paDetails
    u32 d[6] = {0x18, at<u32>(g, 0x1c), 1, 0, 4, 0};
    *value = 0;
    d[5] = leaf_detail::bits(value);
#ifdef PUX_SUBST
    return (**reinterpret_cast<u32(__stdcall**)(u32, void*, u32)>(0x43d428))(0, d, 0);  // mixerGetControlDetailsA
#else
    (void)d;
    return 1;  // natively no mixer yet (the platform layer, step 11): as a failing call
#endif
}

void host_lobby(Game* g) {
    u8 ready = 1, loaded = 1;
    for (u8* h = game_next_human_0x41c850(g, nullptr); h; h = game_next_human_0x41c850(g, h)) {
        ready &= at<u8>(h, 0x1a);
        if (u8* vt = ptr<u8>(h, 0x40)) loaded &= vehicletype_loaded_0x432920(vt) ? 1 : 0;
        else loaded = 0;
    }
    int32_t humans = 0;
    for (u8* h = game_next_human_0x41c850(g, nullptr); h; h = game_next_human_0x41c850(g, h)) ++humans;
    if (humans < 2) ready = 0;
    void* cfg = ptr<u8>(g, 0x74);
    if (u8* item = item_named(g, 0x24)) {
        bool off = true;
        if (ready && loaded) {
            u8* town = ptr<u8>(g, 0x12c8);
            off = (town && locked(cfg, exe::str(0x442d5c), ptr<const char>(town, 0x154))) ||  // "Town: %s"
                  locked(cfg, exe::str(0x442db0), player_character_name_0x42c270(ptr<u8>(g, kLocal)));  // "Vehicle: %s"
        }
        at<u8>(item, 0x19) = off ? 1 : 0;
    }
    // The game's info (0x401060 copies +0x0..+0x12 and the strings at +0x13,
    // +0x33, +0x53; the original leaves +0x13 as it finds the stack: empty here).
    u8 info[0x100] = {};
    for (unsigned i = 0; i < 0x10; ++i) info[i] = at<u8>(g, 0x1258 + i);
    info[0x10] = 0;
    info[0x11] = at<u8>(g, kMode);
    info[0x12] = u8(humans);
    crt::sprintf(reinterpret_cast<char*>(info + 0x33), exe::str(0x442da4), player_name_0x42c240(ptr<u8>(g, kLocal)));  // "%s's Game"
    crt::sprintf(reinterpret_cast<char*>(info + 0x53), ptr<const char>(ptr<u8>(g, 0x12c8), 0x14c));
    fn_0x401060(ptr<u8>(g, 0x10b8), info);
    fn_0x401060(ptr<u8>(g, 0x10b0), info);
}
}  // namespace st

// 0x41beb0 (game, w, h): the screen mode. The device (+0x12e8; none: false)
// is set to w x h with the window flag +0x38; failing, with the flag
// toggled; failing again, the flag toggled back and the device's previous
// size; failing, false. Then the game's +0x3c / +0x40 the size, +0x44 / +0x48
// as floats, +0x4c / +0x50 their scales to 640 x 480 (0x43d998, 0x43d994);
// the camera (+0x12ec) windowed to the device's clip window and centred in
// it; the HUD's rectangles in 640 x 480 (+0xd4..+0x280, immediates); and the
// game's images converted to the screen's format.
bool game_set_mode_0x41beb0(Game* g, int32_t w, int32_t h) {
    using X = pux::cc::Real;
    GtDevice* dev = ptr<GtDevice>(g, 0x12e8);
    if (!dev) return false;
    const int32_t old_h = dev->mode_h, old_w = dev->mode_w;
    if (!dev->SetMode(w, h, at<u8>(g, 0x38) != 0)) {
        at<u8>(g, 0x38) = !at<u8>(g, 0x38);
        if (!ptr<GtDevice>(g, 0x12e8)->SetMode(w, h, at<u8>(g, 0x38) != 0)) {
            at<u8>(g, 0x38) = !at<u8>(g, 0x38);
            if (!ptr<GtDevice>(g, 0x12e8)->SetMode(old_w, old_h, at<u8>(g, 0x38) != 0)) return false;
        }
    }
    dev = ptr<GtDevice>(g, 0x12e8);
    at<int32_t>(g, 0x3c) = dev->mode_w;
    at<int32_t>(g, 0x40) = dev->mode_h;
    const X fw = X(at<int32_t>(g, 0x3c)), fh = X(at<int32_t>(g, 0x40));
    at<float>(g, 0x44) = F(fw);
    at<float>(g, 0x48) = F(fh);
    at<float>(g, 0x4c) = F(fw * X(exe::ref<float>(0x43d998)));
    at<float>(g, 0x50) = F(fh * X(exe::ref<float>(0x43d994)));
    if (CcCamera* cam = ptr<CcCamera>(g, 0x12ec)) {
        cam->SetWindow(dev->clip_x0, dev->clip_y0, dev->clip_x1, dev->clip_y1);
        const float cy = F((X(dev->clip_y1) - X(dev->clip_y0)) * X(0.5f) + X(dev->clip_y0));  // 0x43d52c
        const float cx = F((X(dev->clip_x1) - X(dev->clip_x0)) * X(0.5f) + X(dev->clip_x0));
        cam->SetCentre(cx, cy);
    }
    // Two rectangles (x, y, w, h), then one more and eight columns of three.
    const auto rect = [g](unsigned off, float x, float y, float rw, float rh) {
        at<float>(g, off) = x, at<float>(g, off + 4) = y, at<float>(g, off + 8) = rw, at<float>(g, off + 12) = rh;
    };
    rect(0xd4, 29.0f, 183.0f, 276.0f, 277.0f);
    rect(0xe4, 340.0f, 203.0f, 276.0f, 277.0f);
    rect(0xf4, 475.0f, 75.0f, 138.0f, 101.0f);
    for (unsigned i = 0; i < 8; ++i) {
        const float x = float(31 + 74 * int32_t(i));
        rect(0x104 + i * 0x30, x, 75.0f, 64.0f, 71.0f);
        rect(0x114 + i * 0x30, x, 146.0f, 64.0f, 12.0f);
        rect(0x124 + i * 0x30, x, 162.0f, 64.0f, 12.0f);
    }
    static const unsigned images[] = {0x119c, 0x11a0, 0x11a4, 0x11bc, 0x11a8, 0x11ac, 0x11b0, 0x11b4, 0x11b8, 0x1294};
    for (unsigned off : images) {
        GtImage* im = ptr<GtImage>(g, off);
        if (!im) continue;
        const GT_FMT f = ptr<GtDevice>(g, 0x12e8)->GetScreenFormat();
        im->Convert(f, true);
    }
    return true;
}

// 0x419c30: entering state 1 (the menus), by sub-state +0x298:
//   1 the title (menu +0x98), the demo timer +0x1288 = 0;
//   2 the network game list: the found servers (+0x1254, 0x4297f0) and the
//     menu +0x9c's items after the first deleted; the menu opened; the
//     client link (+0x10b4) slot 4, "Polling Servers" logged, its slot 6
//     (0x4dbc); +0x10f8 = the game time;
//   3 back from a race: a network host's links (+0x10b0, +0x10b8) slot 4
//     (5); when joining, the local player shared (0x42c4f0); unless player
//     mode 3 the AI drivers made (0x41cbc0); the menu (+0xac when joining,
//     its first item named by the game mode, lang 0x1d / 0x1f / 0x1e; +0xb0
//     in player mode 3; else +0xa0, +0xa8, +0xa4 by mode) opened, +0x2a8 = 1,
//     its item lang 0x32 enabled unless a network game (+0x1a); every
//     player's +0x48, +0x4c, +0x50 = 0; the local player's +0x1a (not when
//     joining) shared; +0x30a = 0; the 32 records at +0x70c (0x4c each:
//     -1, two empty strings) and the string +0x108c emptied.
void state1_enter_0x419c30(Game* g) {
    using namespace st;
    switch (at<u32>(g, kSub)) {
    case 1:
        at<u32>(g, 0x1288) = 0;
        at<u32>(g, kMenu) = at<u32>(g, 0x98);
        menu_activate_0x429c10(ptr<u8>(g, kMenu));
        return;
    case 2: {
        while (u8* s = ptr<u8>(g, 0x1254)) server_dtor_0x4297f0(s), ::operator delete(s);
        for (;;) {
            u8* menu = ptr<u8>(g, 0x9c);
            u8* first = static_cast<u8*>(menu_next_0x42a130(menu, nullptr, 0));
            u8* item = static_cast<u8*>(menu_next_0x42a130(ptr<u8>(g, 0x9c), first, 0));
            if (!item) break;
            vcall<void*>(item, 0, 1);
        }
        at<u32>(g, kMenu) = at<u32>(g, 0x9c);
        obj_0x429c00(ptr<u8>(g, kMenu));
        menu_activate_0x429c10(ptr<u8>(g, kMenu));
        vcall(ptr<u8>(g, 0x10b4), 4);
        sys::log(g, exe::str(0x442d10));  // "Polling Servers"
        vcall(ptr<u8>(g, 0x10b4), 6, u32(0x4dbc));
        at<i64>(g, 0x10f8) = at<i64>(g, 0x10e0);
        return;
    }
    case 3:
        break;
    default:
        return;
    }
    if (at<u32>(g, kNet) == 2 && at<u8>(g, kHost)) {
        vcall(ptr<u8>(g, 0x10b0), 4, u32(5));
        vcall(ptr<u8>(g, 0x10b8), 4, u32(5));
    }
    if (joining(g))
        if (u8* p = ptr<u8>(g, kLocal)) player_broadcast(p);
    if (at<u32>(g, kNet) != 3) game_create_drivers_0x41cbc0(g);
    if (joining(g)) {
        at<u32>(g, kMenu) = at<u32>(g, 0xac);
        if (u8* item = static_cast<u8*>(menu_next_0x42a130(ptr<u8>(g, 0xac), nullptr, 1))) {
            u32 id = 0;
            switch (at<u32>(g, kMode)) {
            case 1: id = 0x1d; break;
            case 2: id = 0x1f; break;
            case 3: id = 0x1e; break;
            default: break;
            }
            if (id) menuitem_set_text_0x42a2f0(item, lang_get_0x411b50(ptr<u8>(g, kLang), id));
        }
    } else if (at<u32>(g, kNet) == 3) {
        at<u32>(g, kMenu) = at<u32>(g, 0xb0);
    } else if (at<u32>(g, kMode) == 1) {
        at<u32>(g, kMenu) = at<u32>(g, 0xa0);
    } else if (at<u32>(g, kMode) == 2) {
        at<u32>(g, kMenu) = at<u32>(g, 0xa8);
    } else {
        at<u32>(g, kMenu) = at<u32>(g, 0xa4);
    }
    menu_activate_0x429c10(ptr<u8>(g, kMenu));
    obj_0x429c00(ptr<u8>(g, kMenu));
    at<u8>(g, 0x2a8) = 1;
    if (u8* item = static_cast<u8*>(menuitem_find_0x42a3a0(ptr<u8>(g, kMenu), lang_get_0x411b50(ptr<u8>(g, kLang), 0x32), 0)))
        at<u8>(item, 0x1a) = at<u32>(g, kNet) == 2 ? 0 : 1;
    for (u8* p = game_next_player_0x41c830(g, nullptr); p; p = game_next_player_0x41c830(g, p)) {
        at<u32>(p, 0x4c) = 0;
        at<u32>(p, 0x50) = 0;
        at<u32>(p, 0x48) = 0;
    }
    at<u8>(ptr<u8>(g, kLocal), 0x1a) = joining(g) ? 0 : 1;
    player_broadcast(ptr<u8>(g, kLocal));
    at<u8>(g, 0x30a) = 0;
    const char* empty = exe::str(0x443b10);  // ""
    const auto copy = [](char* d, const char* s) {
        while ((*d++ = *s++)) {
        }
    };
    for (unsigned i = 0; i < 32; ++i) {
        at<int32_t>(g, 0x70c + i * 0x4c) = -1;
        copy(&at<char>(g, 0x710 + i * 0x4c), empty);
        copy(&at<char>(g, 0x718 + i * 0x4c), empty);
    }
    copy(&at<char>(g, 0x108c), empty);
}

}  // namespace pux::game
