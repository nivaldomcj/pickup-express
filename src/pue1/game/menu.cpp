// The game's side of the menus (menu.h): the building of every menu
// (0x424850), the menu action handler (0x420010) and the loading-progress
// callback (0x41fea0), and natively the menu classes' vtables.
#include "game/menu.h"

#include "game/frame.h"
#include "game/player.h"  // (the handler: players, messages)
#include "game/ai.h"
#include "game/render.h"
#include "game/game.h"
#include "game/content.h"
#include "game/settings.h"

namespace pux::pue1::game {

// PUE1's screen mode in the game object (PT-BR keeps the index in the settings'
// +0x24): the index into 0x43c888's width/height pairs and that mode's size.
constexpr unsigned kScreenMode = 0x54, kScreenW = 0x58, kScreenH = 0x5c;

// ---- native vtables ------------------------------------------------------------
#ifndef PUX_SUBST
namespace {
template <class F>
void* fp(F f) {
    return ::pux::pue1::game::slot(f);  // checked: thiscall in the 32-bit builds
}
}  // namespace
namespace vt {
void* const kMenu[6] = {fp(&menu_delete_0x428bf0),     fp(&ret_this_0x42acf0),       fp(&menuitem_parent_0x429830),
                        fp(&ret_this_0x42acf0),        fp(&ret_this_0x42acf0),       fp(&menuitem_draw_0x4297b0)};
void* const kMenuItem[6] = {fp(&menuitem_delete_0x429460), fp(&ret_this_0x42acf0),   fp(&menuitem_parent_0x429830),
                            fp(&ret_this_0x42acf0),        fp(&ret_this_0x42acf0),   fp(&menuitem_draw_0x4297b0)};
void* const kMenuText[6] = {fp(&menuitem_delete_0x429460), fp(&ret_this_0x42acf0),   fp(&menuitem_parent_0x429830),
                            fp(&ret_this_0x42acf0),        fp(&ret_this_0x42acf0),   fp(&menutext_draw_0x429730)};
void* const kMenuSub[6] = {fp(&menuitem_delete_0x429460), fp(&menuitem_first_0x4297a0), fp(&menuitem_parent_0x429830),
                           fp(&ret_this_0x42acf0),        fp(&ret_this_0x42acf0),         fp(&menuitem_draw_0x4297b0)};
void* const kMenuBack[6] = {fp(&menuitem_delete_0x429460), fp(&menuitem_parent_0x429830), fp(&menuitem_parent_0x429830),
                            fp(&ret_this_0x42acf0),        fp(&ret_this_0x42acf0),        fp(&menuitem_draw_0x4297b0)};
void* const kMenuValue[6] = {fp(&menuvalue_delete_0x429880), fp(&ret_this_0x42acf0),   fp(&menuitem_parent_0x429830),
                             fp(&ret_this_0x42acf0),         fp(&ret_this_0x42acf0),   fp(&menuvalue_draw_0x4298c0)};
}  // namespace vt
#endif

// ---- the window messages (0x41fea0's inlined pump) -----------------------------
namespace menu_detail {
// MSG (0x1c): +0x04 the message.
struct Msg {
    u32 words[7];
};
#ifdef PUX_SUBST
// Through Pickup.exe's import slots: PeekMessageA 0x43c3fc, TranslateMessage
// 0x43c3f4, DispatchMessageA 0x43c3c8.
inline int peek(Msg* m) { return (**reinterpret_cast<int(__stdcall**)(Msg*, void*, u32, u32, u32)>(0x43c3fc))(m, nullptr, 0, 0, 1); }
inline void translate(Msg* m) { (**reinterpret_cast<int(__stdcall**)(Msg*)>(0x43c3f4))(m); }
inline void dispatch(Msg* m) { (**reinterpret_cast<long(__stdcall**)(Msg*)>(0x43c3c8))(m); }
#elif defined(PUX_STANDALONE)
// The real ones (sys.h; sys::Msg is the same MSG).
inline int peek(Msg* m) { return sys::peek_message(reinterpret_cast<sys::Msg*>(m)); }
inline void translate(Msg* m) { sys::translate_message(reinterpret_cast<sys::Msg*>(m)); }
inline void dispatch(Msg* m) { sys::dispatch_message(reinterpret_cast<sys::Msg*>(m)); }
#else
// Natively there are no window messages in the game: the native main loop
// takes the platform's events itself.
inline int peek(Msg*) { return 0; }
inline void translate(Msg*) {}
inline void dispatch(Msg*) {}
#endif
}  // namespace menu_detail

// 0x41fea0 (this = the game + 4; percent, text): the local player (game
// +0x12dc) gets the percent (+0x20) and its redraw flag (+0x1c) when the
// whole part changes (_ftol of both) and a copy of a new text (+0x24;
// _stricmp; the old one freed). The redraw flags +0x1c of the players
// (+0x1230) not shared over the network (+0x18) are taken and cleared; state
// 2 with mode 4 always redraws. The window messages are pumped (WM_QUIT
// posted again); then on a redraw the frame tick (0x419630) and the render
// (0x4146a0), which draws each player's +0x20 as a loading bar.
template <class X>
void PUX_THISCALL loading_progress_0x41fea0(void* self, float percent, const char* text) {
    Game* g = reinterpret_cast<Game*>(static_cast<u8*>(self) - 4);
    if (u8* o = ptr<u8>(g, game::kLocalPlayer)) {
        const int32_t a = static_cast<int32_t>(static_cast<i64>(X(percent)));  // _ftol (0x43b960)
        const int32_t b = static_cast<int32_t>(static_cast<i64>(X(at<float>(o, 0x20))));
        if (b != a) {
            at<float>(o, 0x20) = percent;
            at<u8>(ptr<u8>(g, game::kLocalPlayer), 0x1c) = 1;
        }
        char* old = ptr<char>(ptr<u8>(g, game::kLocalPlayer), 0x24);
        if (!(old && text && crt::stricmp(old, text) == 0)) {
            if (char* s = ptr<char>(ptr<u8>(g, game::kLocalPlayer), 0x24)) crt::free(s);
            char* dup = text ? crt::strdup(text) : nullptr;
            set_ptr(ptr<u8>(g, game::kLocalPlayer), 0x24, dup);
        }
    }
    u8 redraw = 0;
    for (u8* d = ptr<u8>(g, frame::kDrivers); d; d = ptr<u8>(d, 0x4)) {  // the players
        if (at<u8>(d, 0x18)) continue;
        const u8 f = at<u8>(d, 0x1c);
        at<u8>(d, 0x1c) = 0;
        redraw |= f;
    }
    if (at<u32>(g, frame::kState) == 2 && at<u32>(g, frame::kMode) == 4) redraw = 1;
    menu_detail::Msg msg;
    bool alive = true;
    int got = menu_detail::peek(&msg);
    while (got) {
        if (msg.words[1] == 0x12) {  // WM_QUIT
            alive = false;
        } else {
            menu_detail::translate(&msg);
            menu_detail::dispatch(&msg);
        }
        got = menu_detail::peek(&msg);
    }
    if (!alive) sys::post_quit(got);  // (0: PeekMessage's last result)
    if (redraw) {
        // The original calls 0x419630 (with EDI = this, which the AI's stray
        // read would see; no mode frame runs while loading).
        frame_tick<X>(g);
        frame_render_0x4146a0<pux::cc::Real>(g);
    }
}
template void loading_progress_0x41fea0<pux::cc::Real>(void*, float, const char*);

// ---- the menus (0x424850) ----------------------------------------------------------
// BUILD-SECTION
namespace build_detail {
using R = pux::cc::Real;
constexpr u32 kTitle = 0xff69aaa2u;  // the titles' colour
inline char* L(Game* g, u32 id) { return lang_get_0x411de0(ptr<void>(g, game::kLang), id); }
// Each: operator new, the language string, the constructor (or null when
// new fails), as the original's sequences.
inline void text(Game* g, void* parent, u32 id, u32 colour = kTitle) {
    if (void* p = ::operator new(0x48)) menutext_ctor_0x429650<R>(p, parent, L(g, id), colour);
}
inline void* item(Game* g, void* parent, u32 id) {
    void* p = ::operator new(mitem::kSize);
    return p ? menuitem_ctor_0x4293b0(p, parent, L(g, id)) : nullptr;
}
inline void* sub(Game* g, void* parent, u32 id) {
    void* p = ::operator new(mitem::kSize);
    return p ? menusub_ctor_0x429780(p, parent, L(g, id)) : nullptr;
}
inline void* back(Game* g, void* parent, u32 id) {
    void* p = ::operator new(mitem::kSize);
    return p ? menuback_ctor_0x429810(p, parent, L(g, id)) : nullptr;
}
inline void* value(Game* g, void* parent, u32 id) {
    void* p = ::operator new(0x48);
    return p ? menuvalue_ctor_0x429840(p, parent, L(g, id), nullptr) : nullptr;
}
// The item tells the game of its actions (a null item: the original's write
// through null).
inline void* set(void* it, Game* g, u32 action, u32 data = 0) {
    menuitem_set_target_0x4295c0(it, g, action, data);
    return it;
}
// The game's menu at field off deleted (slot 0) and made again (the game's
// device +0x12e8 and sound device +0x12f0, the name at the exe's address).
inline u8* new_menu(Game* g, unsigned off, u32 name) {
    if (u8* old = ptr<u8>(g, off)) vcall<void*>(old, mitem::kSlotDelete, 1u);
    void* p = ::operator new(menu::kSize);
    if (p) p = menu_ctor_0x428ad0<R>(p, ptr<GtDevice>(g, game::kDevice), ptr<void>(g, game::kSound), exe::str(name));
    set_ptr(g, off, p);
    return static_cast<u8*>(p);
}
// The confirmation every game menu ends with: a submenu (its text id) with
// a title (7), an item (8: action, data 0) and back (9).
inline void confirm(Game* g, void* parent, u32 id, u32 action) {
    void* s = sub(g, parent, id);
    text(g, s, 7);
    set(item(g, s, 8), g, action);
    back(g, s, 9);
}
// The three in-race menus (server, client, championship): a title (0),
// back (0xb), the items 0x70, 0x71 and 0x76 (actions 0x28, 0x29, 0x24, data
// 1), and the confirmation submenu 5 (action 6).
inline void ingame(Game* g, unsigned off, u32 name) {
    new_menu(g, off, name);
    text(g, ptr<u8>(g, off), 0);
    back(g, ptr<u8>(g, off), 0xb);
    set(item(g, ptr<u8>(g, off), 0x6e), g, 0x28, 1);
    set(item(g, ptr<u8>(g, off), 0x6f), g, 0x29, 1);
    set(item(g, ptr<u8>(g, off), 0x74), g, 0x24, 1);
    confirm(g, ptr<u8>(g, off), 5, 6);
}
}  // namespace build_detail

// 0x424850: every menu of the game deleted (when there) and made again, the
// texts from the language file (titles in 0xff69aaa2 unless said). The
// action ids are those of the menu action handler (0x420010).
//   Main (+0x98): title 0; submenu 0x1b { title; submenu 0x1d (action 8) {
//     title; submenu 0x20 (9) { title; submenu 0xe (9) { title; items 0x2f,
//     0x30, 0x31 (action 0xc, data "Easy", "Medium", "Hard"); back 0xa };
//     item 0xf (0x1e); back 0xa }; item 0x21 (0xb); back 0xa }; items 0x1e
//     (0xf), 0x1f (0x11); back 0xa }; submenu 0x1c { title; item 3 (0x21);
//     submenu 2 { title; items 0x1d (0xd), 0x1e (0x10), 0x1f (0x12); back
//     0xa }; back 0xa }; submenu 0x27 { title; submenus 0x20 (0xa), 0x1d
//     (0xe), 0x1f (0x13); back 0xa }; submenu 0x26 { title; items 0x2b
//     (0x23), 0x76 (0x24), 0x70 (0x28), 0x71 (0x29), 0x72 (0x2a); back 0xa };
//     items 0x28 (0x25), 0x29 (0x26); with any sponsor (+0x1248) a value item
//     0x2a (0x27); submenu 6 { title 7; item 8 (3); back 9 }
//   Server / Client / Championship in-race (+0xb4, +0xb8, +0xbc): title 0,
//     back 0xb, items 0x70 (0x28), 0x71 (0x29), 0x76 (0x24) with data 1,
//     confirmation submenu 5 (6)
//   Express / Bomb / Stunt (+0xa0, +0xa4, +0xa8; titles 0x1d, 0x1e, 0x1f):
//     item 0x11 (no action); value items 0x12 (0x15), 0x13 (0x16), 0x14
//     (0x17), then 0x15 (0x18) / 0x16 (0x18) / 0x17 (0x19), and 0x19 (0x1a);
//     item 0x32 hidden (0x22); item 0x24 (0x1c); confirmation submenu 0xa (5)
//   Client (+0xac, title 0x1c): item 0x11; items 0x12 (0x15), 0x13 (0x16),
//     0x25 (0x1b), 0x32 (0x22); confirmation submenu 0xa (5)
//   Championship (+0xb0, title 0x20): item 0x11; value items 0x12 (0x15),
//     0x13 (0x16); item 0x24 (0x1c); confirmation submenu 0xa (5)
//   Retry (+0xc0, title 0xd): item 8 (0x1d), back 9 (7)
//   Save (+0xc4): item 0x10 (0x1f), back 0xb (0x20), back 5 (7)
//   Continue (+0xc8, title 0x74): item 0xb (0x2b), back 5 (7)
//   Server (+0x9c): title 0x1a in 0xffff0000 (the servers found are added
//     by 0x428970)
//   Quit (+0xcc, centred): items 0x7a (2), 0x81 (1)
//   Globalfun (+0xd0, centred): items 8 (0x2d), 9 (0x2e)
void menus_build_0x424850(Game* g) {
    using namespace build_detail;
    // ---- Main
    u8* m = new_menu(g, game::kMainMenu, 0x441ef4);  // "Main menu"
    text(g, m, 0);
    void* single = sub(g, ptr<u8>(g, game::kMainMenu), 0x1b);
    text(g, single, 0x1b);
    void* champ = sub(g, single, 0x1d);
    set(champ, g, 8);
    text(g, champ, 0x1d);
    void* c1 = sub(g, champ, 0x20);
    set(c1, g, 9);
    text(g, c1, 0x20);
    void* lvl = sub(g, c1, 0xe);
    set(lvl, g, 9);
    text(g, lvl, 0xe);
    set(item(g, lvl, 0x2d), g, 0xc, pux::cc::ptr_bits(exe::ptr<u8>(0x441578)));  // "Easy"
    set(item(g, lvl, 0x2e), g, 0xc, pux::cc::ptr_bits(exe::ptr<u8>(0x4415a4)));  // "Medium"
    set(item(g, lvl, 0x2f), g, 0xc, pux::cc::ptr_bits(exe::ptr<u8>(0x4415d0)));  // "Hard"
    back(g, lvl, 0xa);
    set(item(g, c1, 0xf), g, 0x1e);
    back(g, c1, 0xa);
    set(item(g, champ, 0x21), g, 0xb);
    back(g, champ, 0xa);
    set(item(g, single, 0x1e), g, 0xf);
    set(item(g, single, 0x1f), g, 0x11);
    back(g, single, 0xa);
    void* multi = sub(g, ptr<u8>(g, game::kMainMenu), 0x1c);
    text(g, multi, 0x1c);
    set(item(g, multi, 3), g, 0x21);
    void* host = sub(g, multi, 2);
    text(g, host, 2);
    set(item(g, host, 0x1d), g, 0xd);
    set(item(g, host, 0x1e), g, 0x10);
    set(item(g, host, 0x1f), g, 0x12);
    back(g, host, 0xa);
    back(g, multi, 0xa);
    void* rec = sub(g, ptr<u8>(g, game::kMainMenu), 0x27);
    text(g, rec, 0x27);
    set(sub(g, rec, 0x20), g, 0xa);
    set(sub(g, rec, 0x1d), g, 0xe);
    set(sub(g, rec, 0x1f), g, 0x13);
    back(g, rec, 0xa);
    void* opt = sub(g, ptr<u8>(g, game::kMainMenu), 0x26);
    text(g, opt, 0x26);
    set(item(g, opt, 0x29), g, 0x23);
    set(item(g, opt, 0x74), g, 0x24);
    set(item(g, opt, 0x6e), g, 0x28);
    set(item(g, opt, 0x6f), g, 0x29);
    set(item(g, opt, 0x70), g, 0x2a);
    back(g, opt, 0xa);
    set(item(g, ptr<u8>(g, game::kMainMenu), 0x28), g, 0x25);
    set(item(g, ptr<u8>(g, game::kMainMenu), 0x28), g, 0x26);
    int32_t sponsors = 0;
    for (u8* s = ptr<u8>(g, game::kSponsors); s; s = ptr<u8>(s, 0x0)) ++sponsors;
    if (sponsors > 0) set(value(g, ptr<u8>(g, game::kMainMenu), 0x2a), g, 0x27);
    void* quit = sub(g, ptr<u8>(g, game::kMainMenu), 6);
    text(g, quit, 7);
    set(item(g, quit, 8), g, 3);
    back(g, quit, 9);
    // ---- in-race menus
    ingame(g, game::kServerIngame, 0x441ee0);  // "Server Ingame menu"
    ingame(g, game::kClientIngame, 0x441ecc);  // "Client Ingame menu"
    ingame(g, game::kChampIngame, 0x441eb0);   // "Championship Ingame menu"
    // ---- Express, Bomb, Stunt
    const struct {
        unsigned off;
        u32 name, title, fifth, fifth_action;
    } modes[3] = {{game::kExpressMenu, 0x441ea0, 0x1d, 0x15, 0x18},  // "Express menu"
                  {game::kBombMenu, 0x441e94, 0x1e, 0x16, 0x18},     // "Bomb menu"
                  {game::kStuntMenu, 0x441e88, 0x1f, 0x17, 0x19}};   // "Stunt menu"
    for (const auto& md : modes) {
        u8* mm = new_menu(g, md.off, md.name);
        text(g, mm, md.title);
        item(g, ptr<u8>(g, md.off), 0x11);
        set(value(g, ptr<u8>(g, md.off), 0x12), g, 0x15);
        set(value(g, ptr<u8>(g, md.off), 0x13), g, 0x16);
        set(value(g, ptr<u8>(g, md.off), 0x14), g, 0x17);
        set(value(g, ptr<u8>(g, md.off), md.fifth), g, md.fifth_action);
        set(value(g, ptr<u8>(g, md.off), 0x19), g, 0x1a);
        u8* hidden = static_cast<u8*>(item(g, ptr<u8>(g, md.off), 0x30));
        at<u8>(hidden, mitem::kHidden) = 1;
        set(hidden, g, 0x22);
        set(item(g, ptr<u8>(g, md.off), 0x24), g, 0x1c);
        confirm(g, ptr<u8>(g, md.off), 0xa, 5);
    }
    // ---- Client
    new_menu(g, game::kClientMenu, 0x441e7c);  // "Client menu"
    text(g, ptr<u8>(g, game::kClientMenu), 0x1c);
    item(g, ptr<u8>(g, game::kClientMenu), 0x11);
    set(item(g, ptr<u8>(g, game::kClientMenu), 0x12), g, 0x15);
    set(item(g, ptr<u8>(g, game::kClientMenu), 0x13), g, 0x16);
    set(item(g, ptr<u8>(g, game::kClientMenu), 0x25), g, 0x1b);
    set(item(g, ptr<u8>(g, game::kClientMenu), 0x30), g, 0x22);
    confirm(g, ptr<u8>(g, game::kClientMenu), 0xa, 5);
    // ---- Championship
    new_menu(g, game::kChampMenu, 0x441e68);  // "Championship menu"
    text(g, ptr<u8>(g, game::kChampMenu), 0x20);
    item(g, ptr<u8>(g, game::kChampMenu), 0x11);
    set(value(g, ptr<u8>(g, game::kChampMenu), 0x12), g, 0x15);
    set(value(g, ptr<u8>(g, game::kChampMenu), 0x13), g, 0x16);
    set(item(g, ptr<u8>(g, game::kChampMenu), 0x24), g, 0x1c);
    confirm(g, ptr<u8>(g, game::kChampMenu), 0xa, 5);
    // ---- Retry, Save, Continue
    new_menu(g, game::kRetryMenu, 0x441e5c);  // "Retry menu"
    text(g, ptr<u8>(g, game::kRetryMenu), 0xd);
    set(item(g, ptr<u8>(g, game::kRetryMenu), 8), g, 0x1d);
    set(back(g, ptr<u8>(g, game::kRetryMenu), 9), g, 7);
    new_menu(g, game::kSaveMenu, 0x441e50);  // "Save menu"
    set(item(g, ptr<u8>(g, game::kSaveMenu), 0x10), g, 0x1f);
    set(back(g, ptr<u8>(g, game::kSaveMenu), 0xb), g, 0x20);
    set(back(g, ptr<u8>(g, game::kSaveMenu), 5), g, 7);
    new_menu(g, game::kContinueMenu, 0x441e40);  // "Continue menu"
    text(g, ptr<u8>(g, game::kContinueMenu), 0x72);
    set(item(g, ptr<u8>(g, game::kContinueMenu), 0xb), g, 0x2b);
    set(back(g, ptr<u8>(g, game::kContinueMenu), 5), g, 7);
    // ---- Server (the list of servers found)
    new_menu(g, game::kServerMenu, 0x441e34);  // "Server Menu"
    text(g, ptr<u8>(g, game::kServerMenu), 0x1a, 0xffff0000u);
    // ---- Quit, Globalfun (centred)
    at<u8>(new_menu(g, game::kQuitMenu, 0x441e28), menu::kCentred) = 1;  // "Quit menu"
    set(item(g, ptr<u8>(g, game::kQuitMenu), 0x78), g, 2);
    set(item(g, ptr<u8>(g, game::kQuitMenu), 0x81), g, 1);
    at<u8>(new_menu(g, game::kGlobalfunMenu, 0x4430d0), menu::kCentred) = 1;  // "Globalfun menu"
    set(item(g, ptr<u8>(g, game::kGlobalfunMenu), 8), g, 0x2d);
    set(item(g, ptr<u8>(g, game::kGlobalfunMenu), 9), g, 0x2e);
}

// ---- the menu action handler (0x420010) -----------------------------------------
// HANDLER-SECTION
//
// The game fields the handler uses (beyond menu.h's): +0x08 the MCI CD
// device, +0x0c the CD playing, +0x14 its saved position, +0x18 (byte) CD
// paused, +0x1c the mixer's CD volume control, +0x20 (byte) -cdrun (settings not
// saved), +0x21 (byte) no CD audio, +0x23 (byte) championship page reset,
// +0x24 (byte) a championship is on, +0x30a (byte) chat cursor blink,
// +0x70c the 32 chat lines (0x4c: +0x0 player id, +0x4 sender, +0xc text),
// +0x108c the chat input, +0x10ac (byte) network host, +0x10b0 / +0x10b8
// host links, +0x10b4 / +0x10bc client links, +0x10e0 (i64) the game time,
// +0x10f8 (i64) its copy when connecting, +0xe4 +0xe8 +0xec +0xf0 (floats)
// the frontend's info panel (x, y, w, h), +0x116c the time-limit index (0-4;
// table of i64 ticks 0x43c860), +0x1170 the computer opponents, +0x1178 the
// laps (1-5), +0x1180 the AVI sound object, +0x1190 the resolution pictures
// (3), +0x11c8 the lock picture, +0x11d0 / +0x11d4 / +0x11d8 the Delivery /
// Stunt / Hotgoods pictures, +0x11e0 another, +0x11f8 the chat cursor,
// +0x1228 the championship (a 0x2c record in .data at 0x441578 + 0x2c x
// level: +0x0 name, +0x20 the next race, +0x24 its races, +0x28 the races,
// 0x30 each: +0x0 town name, +0x20 time index, +0x24 points), +0x1258 the
// server GUID (16), +0x1278 / +0x127c / +0x1280 / +0x1284 the slide of the
// character / sponsor / car / town pictures (+-0.2), +0x128c the car's AVI
// (0x1c), +0x1294 its frame (GtImage), +0x1298 its sound, +0x12a0 / +0x12a4
// -1, +0x12c2 / +0x12c3 (bytes) the bus / every town unlocked, +0x12dc the
// local player, +0x12e4 the sponsor shown, +0x161c (byte) paused, +0x1623
// (byte) the championship given up, +0x164c / +0x1654 the info fonts,
// +0x2a4 the game kind (1 single, 2 network, 3 championship).
namespace handler_detail {

// Windows calls of the handler: through Pickup.exe's import slots in the
// substitution build. Natively: no shell, no CD or mixer (the calls report
// failure; the native port has its own music volume), no networking.
#ifdef PUX_SUBST
inline void shell_open(const char* file) {  // ShellExecuteA(0, "open", file, 0, 0, SW_SHOW)
    (**reinterpret_cast<void*(__stdcall**)(void*, const char*, const char*, const char*, const char*, int)>(0x43c3b4))(
        nullptr, exe::str(0x441d68), file, nullptr, nullptr, 5);
}
inline void shell_open_ex(const char* file) {  // ShellExecuteExA, SHELLEXECUTEINFOA (0x3c)
    u32 sei[15] = {};
    sei[0] = 0x3c;
    sei[3] = 0x441d68;  // "open"
    sei[4] = reinterpret_cast<u32>(file);
    sei[7] = 5;
    (**reinterpret_cast<int(__stdcall**)(u32*)>(0x43d3d0))(sei);
}
inline void uuid_create(void* out) { (**reinterpret_cast<long(__stdcall**)(void*)>(0x43c3ac))(out); }
#else
#ifdef PUX_STANDALONE
// The standalone Pickup.exe opens them as the original (shell32.dll) and makes
// a host's GUID with rpcrt4.dll; CD, mixer and network go through sys::.
inline void shell_open(const char* file) { ShellExecuteA(nullptr, exe::str(0x441d68), file, nullptr, nullptr, 5); }
inline void shell_open_ex(const char* file) {
    u32 sei[15] = {};
    sei[0] = 0x3c;
    sei[3] = reinterpret_cast<u32>(exe::str(0x441d68));  // "open"
    sei[4] = reinterpret_cast<u32>(file);
    sei[7] = 5;
    ShellExecuteExA(sei);
}
inline void uuid_create(void* out) { UuidCreate(out); }  // rpcrt4.dll, as the original
#else
inline void shell_open(const char* file) { crt::output_debug_string(file); }
inline void shell_open_ex(const char* file) { crt::output_debug_string(file); }
inline void uuid_create(void* out) { sys::uuid_create(out); }  // a random UUID (sys_net.cpp, 7.5)
#endif
#endif
// MCI and the mixer: sys:: (the exe's imports in the substitution build).
inline u32 mci(u32 dev, u32 msg, u32 flags, u32* parms) { return sys::mci_send_command(dev, msg, flags, parms); }
inline u32 mixer_get(sys::MixerDetails* d) { return sys::mixer_get_details(0, d, 0); }
inline u32 mixer_set(sys::MixerDetails* d) { return sys::mixer_set_details(0, d, 0); }

// 0x401f70 / 0x404490 (link; address, port): the client links' connect
// (src/game/net_ipx.h, net_client.h; the result, AL, is not used here).
inline void link_connect(void* link, u32 fn, const char* addr, u32 port) {
    if (fn == 0x401f70)
        fn_0x401f70(link, addr, port);
    else
        fn_0x404490(link, addr, port);
}

inline char* lang(Game* g, u32 id) { return lang_get_0x411de0(ptr<void>(g, game::kLang), id); }
inline void* settings(Game* g) { return ptr<void>(g, game::kSettings); }
inline GtDevice* device(Game* g) { return ptr<GtDevice>(g, game::kDevice); }
inline GtFont* font(Game* g) { return ptr<GtFont>(g, 0x163c); }
inline float& fl(Game* g, unsigned off) { return at<float>(g, off); }
template <class X>
inline int32_t ftol(X v) { return static_cast<int32_t>(msg_detail::ftol<X>(v)); }
inline float fild(int32_t v) { return static_cast<float>(v); }  // fild; fstp dword
inline GtTexture* texture(GtTextureReference* r) {
#ifndef PUX_SUBST
    if (!r) return nullptr;  // (Cc.dll's answer for no reference)
#endif
    return r->GetTexture();
}
// 0x40ef50 (settings, format, ...): is the item locked.
inline bool locked(Game* g, u32 fmt, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    const bool r = config_is_locked_0x40ef50(settings(g), exe::str(fmt), ap);
    __builtin_va_end(ap);
    return r;
}
inline void copy(char* d, const char* s) {  // the inlined strcpy
    do *d++ = *s;
    while (*s++);
}
inline void delete_players(Game* g) {
    while (u8* p = ptr<u8>(g, 0x1228)) vcall<void*>(p, 0, 1u);
}
// The tail most cases share (0x420a74): the main menu's cursor cleared,
// state 1 sub-state 1 requested.
inline void back_to_main(Game* g) {
    obj_0x428e20(ptr<u8>(g, game::kMainMenu));
    at<u32>(g, 0x288) = 1;
    at<u32>(g, 0x284) = 1;
}
inline void flags(void* it, u8 enter, u8 back, u8 side) {
    at<u8>(it, mitem::kEnterSound) = enter;
    at<u8>(it, mitem::kBackSound) = back;
    at<u8>(it, mitem::kSideSound) = side;
}
// Message 0xc (0x14 bytes: +0x10 the time-limit index) to everyone.
inline void send_time_index(Game* g) {
    u8 msg[0x14];
    msg_init(msg, 0, 0xc);
    at<u32>(msg, 0xc) = 0x14;
    at<u32>(msg, 0x10) = at<u32>(g, 0x116c);
    msg_broadcast_0x40fc90(msg, g, 1);
}
// The town of the game becomes t; message 0xf (0x50 bytes: +0x10 its name).
inline void send_town(Game* g, u8* t) {
    u8 msg[0x50];
    set_ptr(g, game::kTown, t);
    msg_init(msg, 0, 0xf);
    at<u32>(msg, 0xc) = 0x50;
    copy(reinterpret_cast<char*>(msg) + 0x10, ptr<char>(ptr<u8>(g, game::kTown), 0x154));
    msg_broadcast_0x40fc90(msg, g, 1);
}
// The first town with the mode's byte (+0x145 Delivery, +0x146 Stunt, +0x147
// Hotgoods); false if none. Then the first town of that name becomes the
// game's (message 0xf).
inline bool choose_town(Game* g, unsigned flag) {
    u8* t = nullptr;
    do {
        t = t ? ptr<u8>(t, 0x110) : ptr<u8>(g, 0x1238);
        if (!t) return false;
    } while (!at<u8>(t, flag));
    const char* name = ptr<char>(t, 0x154);
    for (u8* e = game_next_town_0x41c1c0(g, nullptr); e; e = game_next_town_0x41c1c0(g, e)) {
        if (crt::stricmp(ptr<char>(e, 0x154), name) == 0) {
            send_town(g, e);
            break;
        }
    }
    return true;
}
// The local player (new 0x7c, 0x42afc0) named as in the settings (0x40f040).
inline void new_player(Game* g) {
    if (void* p = ::operator new(0x7c)) player_ctor(p, g, config_name_0x40f040(settings(g)), 0);
}
// Hosting: a server GUID (+0x1258), the host link's socket on port 0x4dbc
// (0x402fd0), the client link's slot 4.
inline void host_open(Game* g) {
    uuid_create(reinterpret_cast<u8*>(g) + 0x124c);
    fn_0x402fd0(ptr<void>(g, 0x10b0), 0x4dbc);
    vcall<void>(ptr<u8>(g, 0x10b4), 4);
}
// The CD paused (inlined twice): its position asked (MCI_STATUS, item 2),
// MCI_STOP, the position kept (+0x14, +0x18 = 1) if the status worked.
inline void cd_pause(Game* g) {
    if (at<u8>(g, 0x21) || !at<u32>(g, 0x8) || !at<u32>(g, 0xc) || at<u8>(g, 0x18)) return;
    u32 status[4] = {0, 0, 2, 0};  // MCI_STATUS_PARMS: callback, return, item, track
    const u32 r = mci(at<u32>(g, 0x8), 0x814, 0x100, status);
    if (!at<u8>(g, 0x21) && at<u32>(g, 0x8)) {
        u32 generic[1] = {0};
        mci(at<u32>(g, 0x8), 0x808, 0, generic);
        at<u32>(g, 0xc) = 0;
        at<u8>(g, 0x18) = 0;
    }
    if (r == 0) {
        at<u8>(g, 0x18) = 1;
        at<u32>(g, 0x14) = status[1];
    }
}
// MIXERCONTROLDETAILS (0x18) of the CD volume control (+0x1c), one channel,
// a 4-byte value.
// MIXERCONTROLDETAILS of the CD volume control (+0x1c): one channel, 4 bytes.
inline sys::MixerDetails mixer_details(Game* g, u32* value) { return {0x18, at<u32>(g, 0x1c), 1, 0, 4, value}; }

// A picture centred in the info panel: x = ftol(x + w/2 - width/2), y =
// ftol(y + h k - height/2) (k 0.4, 0x43c920, or 0.5, 0x43c50c), blitted.
template <class X>
bool blit_centred(Game* g, unsigned ref, float k) {
    GtTexture* t = texture(ptr<GtTextureReference>(g, ref));
    if (!t) return false;
    const float wf = fild(t->GetOriginalWidth(0));
    const int32_t h = t->GetOriginalHeight(0);
    GtDevice* d = device(g);
    const int32_t y = ftol<X>(X(fl(g, 0xf0)) * X(k) + X(fl(g, 0xe8)) - X(h) * X(0.5f));
    const int32_t x = ftol<X>(X(fl(g, 0xec)) * X(0.5f) + X(fl(g, 0xe4)) - X(wf) * X(0.5f));
    d->Blit(t, fild(x), fild(y), false);
    return true;
}

// The race's time index (+0x20, 0-4 else 0 or 4) becomes the game's
// (message 0xc on a change); the time limit is printed below the race:
// "%s: %02d:%02d" (string 0x45; the minutes modulo 24, the seconds modulo
// 60, of the table's ticks, in Hotgoods a quarter rounded up to 30 s).
template <class X>
void print_race_time(Game* g, u8* race, float tx, float y) {
    int32_t v = at<int32_t>(race, 0x20);
    if (v >= 5)
        v = 0;
    else if (v < 0)
        v = 4;
    if (v != at<int32_t>(g, 0x116c)) {
        at<int32_t>(g, 0x116c) = v;
        send_time_index(g);
    }
    const u32 i = at<u32>(g, 0x116c);
    i64 t = exe::ref<i64>(0x43c860 + 8 * i);
    if (at<u32>(g, 0x2a0) == 3) {
        t = (t >> 2) + 3000000;  // _allshr, then 30 s
        t -= t % 3000000;        // _allrem
    }
    const int32_t lo = static_cast<int32_t>(t);
    const int32_t sec = lo / 100000 % 60;
    const int32_t min = lo / 6000000 % 24;
    font(g)->Printf(tx, F(X(y) + X(16.0f)), xstr(0x441d3c), lang(g, 0x43), min, sec);  // 0x43c538
}

// A volume bar (the sound's or the music's) in the info panel, or (item
// data 1) right of the item: white frame 100 x 20 (10), black inside, and
// v x 98 in red v / green 1 - v.
template <class X>
void volume_bar(Game* g, void* it, float v) {
    float h = 20.0f;
    float bx = F(X(fl(g, 0xec)) * X(0.5f) + X(fl(g, 0xe4)) - X(50.0f));  // 0x43c808
    float by = F(X(fl(g, 0xf0)) * X(0.5f) + X(fl(g, 0xe8)) - X(10.0f));  // 0x43c544
    if (at<u32>(it, mitem::kData) == 1) {
        h = 10.0f;
        bx = F(menuitem_width_0x429570<X>(it) + X(at<float>(it, mitem::kX)) + X(5.0f));  // 0x43c568
        by = F(menuitem_height_0x429590<X>(it) * X(0.5f) + X(at<float>(it, mitem::kY)) - X(5.0f));
    }
    u32 col = 0;
    col |= u32(u8(ftol<X>(X(v) * X(255.0f)))) << 16;                 // 0x43c554
    col |= u32(u8(ftol<X>((X(1.0f) - X(v)) * X(255.0f)))) << 8;
    device(g)->Fill(CcColorInt{0xffffffu}, bx, by, 100.0f, h, GT_ALPHA(0), false);
    const float h2 = F(X(h) - X(2.0f));  // 0x43c740
    const float by1 = F(X(by) + X(1.0f));
    const float bx1 = F(X(bx) + X(1.0f));
    device(g)->Fill(CcColorInt{0}, bx1, by1, 98.0f, h2, GT_ALPHA(0), false);
    device(g)->Fill(CcColorInt{col}, bx1, by1, F(X(v) * X(98.0f)), h2, GT_ALPHA(0), false);  // 0x43c97c
}
// The stored float of a volume in [0, 1]: above 1 (as computed) 1, below 0
// (as stored) 0, NaN kept.
template <class X>
float clamp_volume(X v) {
    float f = F(v);
    if (v > X(1.0f))
        f = 1.0f;
    else if (f < 0.0f)
        f = 0.0f;
    return f;
}

// 0x42051b (action 45): the championship's result sent to the web site:
// 64 random bytes with the player's, car's and character's names at +4,
// +0x14, +0x24, the level code (+0x34) and the points (+0x38) masked, two
// checksums (+0x0, +0x3c), four XOR passes, as hex after the URL (string
// 0x80), opened with ShellExecuteEx.
template <class X>
void send_result(Game* g) {
    char url[0x3f0];
    u8 b[0x178];  // (the names are copied unbounded)
    at<u8>(g, 0x24) = 1;
    crt::sprintf(url, exe::str(0x442220), lang(g, 0x80));
    for (unsigned i = 0; i < 0x40; ++i) b[i] = u8(crt::rand());
    copy(reinterpret_cast<char*>(b) + 0x04, player_name_0x42b4f0(ptr<void>(g, 0x12d0)));
    copy(reinterpret_cast<char*>(b) + 0x14, player_character_name_0x42b500(ptr<void>(g, 0x12d0)));
    copy(reinterpret_cast<char*>(b) + 0x24, player_vehicle_name_0x42b520(ptr<void>(g, 0x12d0)));
    u32 level;
    if (crt::stricmp(ptr<char>(g, 0x1220), exe::str(0x441adc)) == 0)  // "easy"
        level = 0x16;
    else if (crt::stricmp(ptr<char>(g, 0x1220), exe::str(0x441ad4)) == 0)  // "medium"
        level = 0x25;
    else
        level = crt::stricmp(ptr<char>(g, 0x1220), exe::str(0x441acc)) != 0 ? 0x78 : 0x37;  // "hard"
    at<u32>(b, 0x34) = level ^ 0x56877343u;
    at<u32>(b, 0x38) = u32(ftol<X>(X(at<float>(ptr<u8>(g, 0x12d0), 0x50)))) ^ 0x75785643u;
    u32 s1 = 0;
    at<u32>(b, 0) = 0;
    for (unsigned i = 4; i < 0x24; ++i) {
        s1 += u32(b[i]) << ((i & 1) * 16);
        at<u32>(b, 0) = s1;
    }
    s1 ^= 0x73467435u;
    at<u32>(b, 0x3c) = 0;
    at<u32>(b, 0) = s1;
    u32 s2 = 0;
    for (unsigned i = 0; i < 0x3c; ++i) {
        s2 += u32(b[i]) << ((i & 1) * 8);
        at<u32>(b, 0x3c) = s2;
    }
    at<u32>(b, 0x3c) = s2 ^ s1;
    const u8 key[4] = {0x13, 0x45, 0xf2, 0x87};
    for (unsigned j = 0; j < 4; ++j)
        for (unsigned c = 0; c < 0x40; ++c) b[c] ^= u8((c << 6) + key[j]);
    char* p = url + crt::strlen(url);
    const char* hex = exe::str(0x442fdc);
    for (unsigned c = 0; c < 0x40; ++c) {
        const int32_t v = static_cast<signed char>(b[c]);
        *p++ = hex[v & 0xf];
        *p++ = hex[(v >> 4) & 0xf];
    }
    *p = 0;
    crt::output_debug_string(exe::str(0x442fd4));  // "open\n"
    shell_open_ex(url);
}

// 0x420b50 (action 28, network host): the links' slot 4 (0), the server's
// info (GUID +0x1258, 1, the mode, the human players, "%s's Game", the
// town) to both host links (0x401080), message 9 to everyone.
inline void announce_server(Game* g) {
    vcall<void>(ptr<u8>(g, 0x10b0), 4, 0u);
    vcall<void>(ptr<u8>(g, 0x10b8), 4, 0u);
    u8 info[0x100] = {};  // (the bytes not written are the stack's)
    for (unsigned i = 0; i < 16; ++i) info[i] = at<u8>(g, 0x124c + i);
    info[0x10] = 1;
    info[0x11] = at<u8>(g, 0x2a0);
    u8 n = 0;
    for (u8* p = ptr<u8>(g, 0x1228); p; p = ptr<u8>(p, 0x4))
        if (!at<u8>(p, 0x18)) ++n;
    info[0x12] = n;
    crt::sprintf(reinterpret_cast<char*>(info) + 0x33, exe::str(0x441b4c), player_name_0x42b4f0(ptr<void>(g, 0x12d0)));
    crt::sprintf(reinterpret_cast<char*>(info) + 0x53, ptr<char>(ptr<u8>(g, game::kTown), 0x14c));  // (the name as the format)
    fn_0x401080(ptr<void>(g, 0x10b8), info);
    fn_0x401080(ptr<void>(g, 0x10b0), info);
    u8 msg[0x10];
    msg_init(msg, 0, 9);
    msg_broadcast_0x40fc90(msg, g, 1);
}

// The vehicle types the car choice skips: flagged (+0x11) unless the bus is
// unlocked (+0x12c2). The current one is looked up by the player's name of
// it (0x42b520) each time.
inline u8* find_vtype(Game* g) {
    const char* name = player_vehicle_name_0x42b520(ptr<void>(g, 0x12d0));
    u8* v = nullptr;
    do v = v ? ptr<u8>(v, 0x4) : ptr<u8>(g, 0x1240);
    while (v && crt::stricmp(ptr<char>(v, 0x14), name) != 0);
    return v;
}
// The towns the town choice can stop on: of the mode, unlocked (+0x144)
// unless every town is (+0x12c3), with a picture (+0x178).
inline bool town_ok(Game* g, u8* t) {
    const u32 mode = at<u32>(g, 0x2a0);
    if (mode == 1 && !at<u8>(t, 0x145)) return false;
    if (mode == 2 && !at<u8>(t, 0x146)) return false;
    if (mode == 3 && !at<u8>(t, 0x147)) return false;
    if (!at<u8>(g, 0x12b3) && at<u8>(t, 0x144)) return false;
    return texture(ptr<GtTextureReference>(t, 0x178)) != nullptr;
}
// After a town step: Esc only when it stayed, else the new town (by its
// name's first town) shared, the picture sliding by s.
inline void town_step(Game* g, void* it, u8* t, u32 slide) {
    flags(it, 0, 1, 0);
    if (t == ptr<u8>(g, game::kTown)) return;
    flags(it, 0, 1, 1);
    at<u32>(g, 0x1274) = slide;
    const char* name = ptr<char>(t, 0x154);
    u8* e = nullptr;
    do {
        e = e ? ptr<u8>(e, 0x110) : ptr<u8>(g, 0x1238);
        if (!e) return;
    } while (crt::stricmp(ptr<char>(e, 0x154), name) != 0);
    send_town(g, e);
}

// The championship's races (actions 12 and 30): four from the page start
// (+0x20) or all of them; each the town's picture, "%s: %d" (string 0x43,
// the points) right of it and the time limit below.
template <class X>
void champ_races(Game* g, u8* c) {
    float wf = 0.0f, hf = 0.0f;
    const float x0 = F(X(fl(g, 0xe4)) + X(10.0f));  // 0x43c544
    int32_t i = at<int32_t>(c, 0x20);
    const int32_t n = at<int32_t>(c, 0x24);
    int32_t k = 0;
    float y = F(X(fl(g, 0xe8)) + X(10.0f));
    if (i >= n) {
        i = 0;
        at<int32_t>(c, 0x20) = 0;
        if (n <= 0) return;
    }
    u32 off = u32(i) * 0x30;
    for (;;) {
        if (k++ >= 4) return;
        u8* race = exe::ptr<u8>(at<u32>(c, 0x28)) + off;  // the races: an address in .data (exe.h)
        u8* t = nullptr;
        do t = t ? ptr<u8>(t, 0x110) : ptr<u8>(g, 0x1238);
        while (t && crt::stricmp(ptr<char>(t, 0x154), reinterpret_cast<char*>(race)) != 0);
        if (t) {
            if (GtTexture* tex = texture(ptr<GtTextureReference>(t, 0x17c))) {
                wf = fild(tex->GetOriginalWidth(0));
                hf = fild(tex->GetOriginalHeight(0));
                device(g)->Blit(tex, x0, y, false);
            }
        }
        const float tx = F(X(wf) + X(x0) + X(2.0f));  // 0x43c740
        font(g)->Printf(tx, y, xstr(0x441ab8), lang(g, 0x41), at<int32_t>(race, 0x24));
        print_race_time<X>(g, race, tx, y);
        y = F(X(hf) + X(y) + X(2.0f));
        ++i;
        off += 0x30;
        if (!(i < n)) return;
    }
}

}  // namespace handler_detail

// 0x420010 (Game vtable slot 0; code, item): what a menu item's action does.
// Enter (code 1) first, by the item's action id (+0x2c); then, for every
// code, the items that draw or change something themselves (left 3, right
// 4, drawn 8, Enter 1, Esc 2). The game's requests: +0x284 the state, +0x288
// / +0x28c its sub-states, +0x290 the mode (frame.h).
template <class X>
void PUX_THISCALL menu_action_0x420010(Game* g, u32 code, void* item) {
    using namespace handler_detail;
    if (code == 1) {
        switch (at<u32>(item, mitem::kAction)) {
        case 1:  // quit
            sys::post_quit(0);
            break;
        case 2:  // quit to the web site (string 0x7c)
            sys::post_quit(0);
            shell_open(lang(g, 0x7a));
            break;
        case 3:
            at<u32>(g, 0x28c) = 0xe;
            at<u32>(g, 0x284) = 2;
            break;
        case 44:
            at<u32>(g, 0x28c) = 0xf;
            at<u32>(g, 0x284) = 2;
            break;
        case 45:  // the championship result to the web site, then as 46
            send_result<X>(g);
            [[fallthrough]];
        case 46:  // after a championship: a record (not on Hard) or the main menu
            if (!at<u8>(g, 0x1613) && game_rank_0x41bda0(g) == ptr<u8>(g, 0x12d0) &&
                crt::stricmp(ptr<char>(g, 0x1220), exe::str(0x441acc)) != 0) {
                at<u32>(g, 0x28c) = 0xd;
                at<u32>(g, 0x284) = at<u32>(g, 0x294);
                break;
            }
            delete_players(g);
            back_to_main(g);
            break;
        case 6:  // resume: unpaused; network clients and championships end the race
            at<u8>(ptr<u8>(g, game::kMenu), menu::kActive) = 0;
            at<u8>(g, 0x160c) = 0;
            if (at<u32>(g, 0x2a4) == 3 || (at<u32>(g, 0x2a4) == 2 && !at<u8>(g, 0x10ac))) {
                delete_players(g);
                obj_0x428e20(ptr<u8>(g, game::kMainMenu));
                at<u32>(g, 0x288) = 1;
                at<u32>(g, 0x284) = 1;
                fn_0x424670(g, 2);
            } else {
                u8 msg[0x10];
                msg_init(msg, 0, 0x10);
                msg_broadcast_0x40fc90(msg, g, 1);
                at<u32>(g, 0x288) = 3;
                at<u32>(g, 0x284) = 1;
                fn_0x424670(g, 2);
            }
            break;
        case 5: {  // leave the network game: the links' slot 5
            const u32 net = at<u32>(g, 0x2a4);
            if (net == 2 && at<u8>(g, 0x10ac)) {
                vcall<void>(ptr<u8>(g, 0x10b4), 5);
                vcall<void>(ptr<u8>(g, 0x10b0), 5);
            } else if ((at<u32>(g, 0x294) == 2 && at<u32>(g, 0x29c) == 4) || (net == 2 && !at<u8>(g, 0x10ac))) {
                vcall<void>(ptr<u8>(g, 0x10b4), 5);
            }
            delete_players(g);
            back_to_main(g);
            break;
        }
        case 7:  // give up the championship
            at<u8>(g, 0x1613) = 1;
            if (!at<u8>(g, 0x24)) {
                at<u32>(g, 0x28c) = 0xf;
                at<u32>(g, 0x284) = at<u32>(g, 0x294);
                break;
            }
            delete_players(g);
            back_to_main(g);
            break;
        case 4:  // restart: the local player at once, the menu hidden
            if (void* p = ptr<void>(g, 0x12d0)) driver_restart<X>(p, 0.0f);
            at<u8>(ptr<u8>(g, game::kMenu), menu::kActive) = 0;
            break;
        case 43: {  // the next championship level, if not locked
            u8* c = ptr<u8>(g, 0x1220);
            if (!c)
                c = exe::ptr<u8>(0x441578);
            else if (crt::stricmp(ptr<char>(g, 0x1220), exe::str(0x441adc)) == 0)
                c = exe::ptr<u8>(0x4415a4);
            else
                c = crt::stricmp(ptr<char>(g, 0x1220), exe::str(0x441ad4)) == 0 ? exe::ptr<u8>(0x4415d0) : nullptr;
            set_ptr(g, 0x1220, c);
            if (!locked(g, 0x441d54, ptr<char>(g, 0x1220)) && ptr<u8>(g, 0x1220)) {
                at<u8>(g, 0x24) = 0;
                at<u32>(ptr<u8>(g, 0x1220), 0x20) = 0;
                at<u32>(g, 0x28c) = 1;
                at<u32>(g, 0x284) = 2;
                break;
            }
            delete_players(g);
            back_to_main(g);
            break;
        }
        case 31: {  // save the championship in the settings
            config_set_c_0x40f2e0(settings(g), ptr<char>(g, 0x1220));
            config_set_b10_0x40f320(settings(g), at<u32>(ptr<u8>(g, 0x1220), 0x20));
            config_set_name2_0x40f340(settings(g), player_name_0x42b4f0(ptr<void>(g, 0x12d0)));
            config_set_w18_0x40f330(settings(g), u32(ftol<X>(X(at<float>(ptr<u8>(g, 0x12d0), 0x50)))));
            config_set_character2_0x40f3c0(settings(g), ptr<void>(ptr<u8>(g, 0x12d0), 0x3c));
            config_set_vehicle_type2_0x40f380(settings(g), ptr<void>(ptr<u8>(g, 0x12d0), 0x40));
            if (!at<u8>(g, 0x20)) config_save_0x40e9e0(settings(g));
            at<u8>(g, 0x24) = 0;
            at<u32>(g, 0x28c) = 1;
            at<u32>(g, 0x284) = 2;
            break;
        }
        case 32:
            at<u8>(g, 0x24) = 0;
            at<u32>(g, 0x28c) = 1;
            at<u32>(g, 0x284) = 2;
            break;
        case 27:  // ready (network): the local player's +0x1a toggled, shared
            if (u8* p = ptr<u8>(g, 0x12d0)) {
                at<u8>(p, 0x1a) = !at<u8>(p, 0x1a);
                player_broadcast(ptr<void>(g, 0x12d0));
            }
            break;
        case 28:  // start: championships at once; a network host announces
            if (at<u32>(g, 0x2a4) == 3) {
                at<u32>(g, 0x28c) = 1;
                at<u32>(g, 0x284) = 2;
                break;
            }
            if (at<u32>(g, 0x2a4) == 2 && at<u8>(g, 0x10ac)) announce_server(g);
            at<u32>(g, 0x28c) = 1;
            at<u32>(g, 0x284) = 2;
            break;
        case 29:
            at<u32>(g, 0x28c) = 1;
            at<u32>(g, 0x284) = 2;
            break;
        case 33:
            at<u32>(g, 0x288) = 2;
            at<u32>(g, 0x284) = at<u32>(g, 0x294);
            break;
        case 10:  // network games: mode 5 (none)
            at<u32>(g, 0x290) = 5;
            at<u32>(g, 0x2a4) = 0;
            at<u32>(g, 0x28c) = 7;
            at<u32>(g, 0x284) = 2;
            break;
        case 14:
            at<u32>(g, 0x290) = 1;
            at<u32>(g, 0x2a4) = 0;
            at<u32>(g, 0x28c) = 7;
            at<u32>(g, 0x284) = 2;
            break;
        case 19:
            at<u32>(g, 0x2a4) = 0;
            at<u32>(g, 0x290) = 2;
            at<u32>(g, 0x28c) = 7;
            at<u32>(g, 0x284) = 2;
            break;
        case 38:
            at<u32>(g, 0x28c) = 9;
            at<u32>(g, 0x284) = 2;
            break;
        case 37:
            at<u32>(g, 0x28c) = 0xa;
            at<u32>(g, 0x284) = 2;
            break;
        default: break;
        }
    }

    const float k04 = 0.4f;  // 0x43c920
    const float k05 = 0.5f;  // 0x43c50c
    switch (at<u32>(item, mitem::kAction)) {
    case 35: {  // the resolution: its picture (or "%dx%d") in the panel; left / right
        flags(item, 0, 1, 1);
        if (code == 8) {
            if (!menuitem_selected_0x429510(item)) return;
            GtDevice* d = device(g);
            d->SetClipWindow(fl(g, 0xe4), fl(g, 0xe8), F(X(fl(g, 0xe4)) + X(fl(g, 0xec))), F(X(fl(g, 0xe8)) + X(fl(g, 0xf0))));
            const u32 idx = at<u32>(g, kScreenMode);  // PUE1: the game's +0x54 (PT-BR: the settings' +0x24)
            if (blit_centred<X>(g, 0x1190 + 4 * idx, k04)) {
                device(g)->ResetClipWindow();
                return;
            }
            char buf[0x40];
            crt::sprintf(buf, exe::str(0x441d4c), exe::ref<int32_t>(0x43c888 + 8 * at<u32>(g, kScreenMode)),
                         exe::ref<int32_t>(0x43c88c + 8 * at<u32>(g, kScreenMode)));
            const float tw = F(X(gtfont_string_width(font(g), buf)));
            const X th = X(gtfont_string_height(font(g), buf));
            const int32_t y = ftol<X>(X(fl(g, 0xf0)) * X(0.5f) + X(fl(g, 0xe8)) - th * X(0.5f));
            const int32_t x = ftol<X>(X(fl(g, 0xec)) * X(0.5f) + X(fl(g, 0xe4)) - X(tw) * X(0.5f));
            font(g)->Print(fild(x), fild(y), buf);
            device(g)->ResetClipWindow();
            return;
        }
        // PUE1 (0x42073f..): the game's mode +0x54, and with it the mode's width and
        // height +0x58 / +0x5c from the table 0x43c888.
        auto set_mode = [g](int32_t m) {
            at<int32_t>(g, kScreenMode) = m;
            at<int32_t>(g, kScreenW) = exe::ref<int32_t>(0x43c888 + 8 * u32(m));
            at<int32_t>(g, kScreenH) = exe::ref<int32_t>(0x43c88c + 8 * at<u32>(g, kScreenMode));
        };
        if (code == 4) {
            if (at<int32_t>(g, kScreenMode) < 2) set_mode(at<int32_t>(g, kScreenMode) + 1);
            return;
        }
        if (code == 3 && at<int32_t>(g, kScreenMode) > 0) set_mode(at<int32_t>(g, kScreenMode) - 1);
        return;
    }
    case 36: {  // the input, mouse / joystick (settings +0x30; strings 0x77 / 0x78) in the panel or right of the item
        flags(item, 0, 1, 1);
        if (code == 8) {
            if (!menuitem_selected_0x429510(item)) return;
            char* s = lang(g, config_get_30_0x40f390(settings(g)) ? 0x76 : 0x75);  // PUE1 ids (PT-BR 0x78, 0x77); PUE1 reads the game's +0x74 here (the menu area)
            const float tw = F(X(gtfont_string_width(font(g), s)));
            const X th = X(gtfont_string_height(font(g), s));
            float x = F(X(fl(g, 0xec)) * X(0.5f) + X(fl(g, 0xe4)) - X(tw) * X(0.5f));
            float y = F(X(fl(g, 0xf0)) * X(0.5f) + X(fl(g, 0xe8)) - th * X(0.5f));
            if (at<u32>(item, mitem::kData) == 1) {
                x = F(menuitem_width_0x429570<X>(item) + X(at<float>(item, mitem::kX)) + X(5.0f));  // 0x43c568
                y = F(menuitem_height_0x429590<X>(item) * X(0.5f) + X(at<float>(item, mitem::kY)) - X(5.0f));
            }
            font(g)->Print(x, y, s);
            return;
        }
        if (code == 4 || code == 3) config_set_30_0x40f3a0(settings(g), config_get_30_0x40f390(settings(g)) == 0);
        return;
    }
    case 8:  // Delivery Express: its picture
        if (code == 8 && menuitem_selected_0x429510(item)) blit_centred<X>(g, 0x11c8, k04);
        return;
    case 9:  // its picture; Enter: mode 1 requested
        if (code == 8) {
            if (menuitem_selected_0x429510(item)) blit_centred<X>(g, 0x11d8, k04);
            return;
        }
        if (code == 1) {
            at<u8>(g, 0x23) = 1;
            at<u32>(g, 0x284) = at<u32>(g, 0x294);
            at<u32>(g, 0x290) = 1;
        }
        return;
    case 11:  // Delivery Express, single: a Delivery town, time index 1, the player
        if (code == 1) {
            if (!choose_town(g, 0x145)) return;
            if (at<u32>(g, 0x116c) != 1) {
                at<u32>(g, 0x116c) = 1;
                send_time_index(g);
            }
            at<u32>(g, 0x1170) = 2;
            new_player(g);
            at<u32>(g, 0x288) = 3;
            at<u32>(g, 0x284) = at<u32>(g, 0x294);
            at<u32>(g, 0x290) = 1;
            at<u32>(g, 0x2a4) = 1;
            return;
        }
        if (code == 2) {
            delete_players(g);
            return;
        }
        if (code == 8 && menuitem_selected_0x429510(item)) blit_centred<X>(g, 0x11c8, k04);
        return;
    case 13:  // Delivery Express, network host
        if (code == 1) {
            if (!choose_town(g, 0x145)) return;
            if (at<u32>(g, 0x116c) != 1) {
                at<u32>(g, 0x116c) = 1;
                send_time_index(g);
            }
            at<u32>(g, 0x1170) = 2;
            host_open(g);
            new_player(g);
            at<u32>(g, 0x288) = 3;
            at<u32>(g, 0x284) = at<u32>(g, 0x294);
            at<u32>(g, 0x290) = 1;
            at<u32>(g, 0x2a4) = 2;
            at<u8>(g, 0x10ac) = 1;
            return;
        }
        if (code == 8 && menuitem_selected_0x429510(item)) blit_centred<X>(g, 0x11c8, k04);
        return;
    case 12: {  // a championship level (data: its record)
        if (code == 1) {
            u8* c = ptr<u8>(item, mitem::kData);
            set_ptr(g, 0x1220, c);
            at<u32>(c, 0x20) = 0;
            if (locked(g, 0x441d54, ptr<char>(g, 0x1220))) return;
            at<u32>(g, 0x1170) = 0;
            at<u8>(g, 0x24) = 0;
            new_player(g);
            at<u32>(g, 0x288) = 3;
            at<u32>(g, 0x284) = at<u32>(g, 0x294);
            at<u32>(g, 0x290) = 1;
            at<u32>(g, 0x2a4) = 3;
            return;
        }
        if (code == 8) {
            if (!menuitem_selected_0x429510(item)) return;
            u8* c = ptr<u8>(item, mitem::kData);
            if (at<u8>(g, 0x23)) {
                at<u32>(c, 0x20) = 0;
                at<u8>(g, 0x23) = 0;
            }
            handler_detail::champ_races<X>(g, c);
            if (locked(g, 0x441d54, c)) blit_centred<X>(g, 0x11c0, k04);
            return;
        }
        if (code == 4) {  // the next page of four
            u8* c = ptr<u8>(item, mitem::kData);
            at<int32_t>(c, 0x20) += 4;
            if (at<int32_t>(c, 0x20) >= at<int32_t>(c, 0x24)) at<int32_t>(c, 0x20) -= 4;
            if (at<int32_t>(c, 0x20) < 0) at<int32_t>(c, 0x20) = 0;
            return;
        }
        if (code == 3) {
            u8* c = ptr<u8>(item, mitem::kData);
            at<int32_t>(c, 0x20) -= 4;
            if (at<int32_t>(c, 0x20) < 0) at<int32_t>(c, 0x20) = 0;
        }
        return;
    }
    case 17:  // Stunt, single (unless locked)
        if (code == 1) {
            if (!choose_town(g, 0x146)) return;
            at<u32>(g, 0x1178) = 3;
            at<u32>(g, 0x1170) = 2;
            new_player(g);
            at<u32>(g, 0x288) = 3;
            at<u32>(g, 0x284) = at<u32>(g, 0x294);
            at<u32>(g, 0x290) = 2;
            at<u32>(g, 0x2a4) = 1;
            return;
        }
        if (code == 8) {
            at<u8>(item, mitem::kDisabled) = locked(g, 0x44174c) ? 1 : 0;  // "Gamemode: Stuntrace"
            if (menuitem_selected_0x429510(item)) blit_centred<X>(g, 0x11cc, k04);
        }
        return;
    case 18:  // Stunt, network host
        if (code == 1) {
            if (!choose_town(g, 0x146)) return;
            at<u32>(g, 0x1178) = 3;
            at<u32>(g, 0x1170) = 2;
            host_open(g);
            new_player(g);
            at<u32>(g, 0x288) = 3;
            at<u32>(g, 0x284) = at<u32>(g, 0x294);
            at<u32>(g, 0x290) = 2;
            at<u32>(g, 0x2a4) = 2;
            at<u8>(g, 0x10ac) = 1;
            return;
        }
        if (code == 8) {
            at<u8>(item, mitem::kDisabled) = locked(g, 0x44174c) ? 1 : 0;
            if (menuitem_selected_0x429510(item)) blit_centred<X>(g, 0x11cc, k04);
        }
        return;
    case 15:  // Hotgoods, single
        if (code == 1) {
            if (!choose_town(g, 0x147)) return;
            if (at<u32>(g, 0x116c) != 1) {
                at<u32>(g, 0x116c) = 1;
                send_time_index(g);
            }
            at<u32>(g, 0x1170) = 2;
            new_player(g);
            at<u32>(g, 0x288) = 3;
            at<u32>(g, 0x284) = at<u32>(g, 0x294);
            at<u32>(g, 0x290) = 3;
            at<u32>(g, 0x2a4) = 1;
            return;
        }
        if (code == 8) {
            at<u8>(item, mitem::kDisabled) = locked(g, 0x441738) ? 1 : 0;  // "Gamemode: Hotgoods"
            if (menuitem_selected_0x429510(item)) blit_centred<X>(g, 0x11d0, k04);
        }
        return;
    case 16:  // Hotgoods, network host
        if (code == 1) {
            if (!choose_town(g, 0x147)) return;
            if (at<u32>(g, 0x116c) != 1) {
                at<u32>(g, 0x116c) = 1;
                send_time_index(g);
            }
            at<u32>(g, 0x1170) = 2;
            host_open(g);
            new_player(g);
            at<u32>(g, 0x288) = 3;
            at<u32>(g, 0x284) = at<u32>(g, 0x294);
            at<u32>(g, 0x290) = 3;
            at<u32>(g, 0x2a4) = 2;
            at<u8>(g, 0x10ac) = 1;
            return;
        }
        if (code == 8) {
            at<u8>(item, mitem::kDisabled) = locked(g, 0x441738) ? 1 : 0;
            if (menuitem_selected_0x429510(item)) blit_centred<X>(g, 0x11d0, k04);
        }
        return;
    case 30: {  // continue the saved championship (the settings' level, race, player)
        if (code == 1) {
            int32_t lv = 0;
            u32 c = 0x441578;
            for (; c < 0x4415fc; c += 0x2c, ++lv)
                if (crt::stricmp(config_c_0x40f0d0(settings(g)), exe::str(c)) == 0) break;
            if (c >= 0x4415fc) return;
            if (lv >= 3) return;
            at<u32>(g, 0x1170) = 0;
            u8* p = nullptr;
            if (void* m = ::operator new(0x7c)) p = static_cast<u8*>(player_ctor(m, g, nullptr, 0));
            u8* champ = exe::ptr<u8>(0x441578 + 0x2c * u32(lv));
            set_ptr(g, 0x1220, champ);
            at<u32>(champ, 0x20) = at<u8>(settings(g), 0x10);
            player_set_name(p, config_name2_0x40f0e0(settings(g)));
            at<float>(p, 0x50) = fild(at<int32_t>(settings(g), 0x18));
            player_set_character(p, ptr<char>(static_cast<u8*>(config_character2_0x40f190(settings(g))), 0xc));
            player_set_vehicle_type(p, ptr<char>(static_cast<u8*>(config_vehicle_type2_0x40f100(settings(g))), 0x14));
            at<u8>(p, 0x1d) = 0;
            at<u32>(g, 0x28c) = 1;
            at<u32>(g, 0x290) = 1;
            at<u32>(g, 0x2a4) = 3;
            at<u32>(g, 0x284) = 2;
            return;
        }
        if (code != 8 || !menuitem_selected_0x429510(item)) return;
        int32_t lv = 0;
        u32 c = 0x441578;
        for (; c < 0x4415fc; c += 0x2c, ++lv)
            if (crt::stricmp(config_c_0x40f0d0(settings(g)), exe::str(c)) == 0) break;
        if (c >= 0x4415fc || lv >= 3) {  // none saved (string 0x5a), centred
            font(g)->halign = GTFONTALIGN(1);
            font(g)->valign = GTFONTALIGN(1);
            font(g)->Print(F(X(fl(g, 0xec)) * X(0.5f) + X(fl(g, 0xe4))), F(X(fl(g, 0xf0)) * X(0.5f) + X(fl(g, 0xe8))), lang(g, 0x58));
            return;
        }
        char* names[3] = {lang(g, 0x2d), lang(g, 0x2e), lang(g, 0x2f)};  // the levels' names
        device(g)->Fill(CcColorInt{0x7f000000u}, F(X(fl(g, 0xec)) * X(0.5f) + X(fl(g, 0xe4)) - X(40.0f)),  // 0x43c95c
                        F(X(fl(g, 0xe8)) + X(2.0f)), 80.0f, 16.0f, GT_ALPHA(3), false);
        font(g)->halign = GTFONTALIGN(1);
        font(g)->valign = GTFONTALIGN(0);
        font(g)->Print(F(X(fl(g, 0xec)) * X(0.5f) + X(fl(g, 0xe4))), F(X(fl(g, 0xe8)) + X(2.0f)), names[lv]);
        // The races: the saved race (settings +0x10) framed in white, the
        // earlier ones greyed (0x7fffffff), each "%s: %d" and its time.
        const float x0 = F(X(fl(g, 0xe4)) + X(10.0f));
        float wf = 0.0f, hf = 0.0f;
        u8* champ = exe::ptr<u8>(0x441578 + 0x2c * u32(lv));
        const int32_t saved = at<u8>(settings(g), 0x10);
        float y = F(X(fl(g, 0xe8)) + X(20.0f));  // 0x43c6f8
        const int32_t n = at<int32_t>(champ, 0x24);
        if (n <= 0) return;
        const float x1 = F(X(x0) + X(6.0f));  // 0x43c6d0
        u32 off = 0;
        for (int32_t i = 0; i < n; ++i, off += 0x30) {
            u8* race = exe::ptr<u8>(at<u32>(champ, 0x28)) + off;  // the races: an address in .data
            u8* t = nullptr;
            do t = t ? ptr<u8>(t, 0x110) : ptr<u8>(g, 0x1238);
            while (t && crt::stricmp(ptr<char>(t, 0x154), reinterpret_cast<char*>(race)) != 0);
            if (t) {
                if (GtTexture* tex = texture(ptr<GtTextureReference>(t, 0x17c))) {
                    wf = fild(tex->GetOriginalWidth(0));
                    hf = fild(tex->GetOriginalHeight(0));
                    if (i == saved)
                        device(g)->Fill(CcColorInt{0xffffffffu}, F(X(x0) - X(2.0f)), F(X(y) - X(2.0f)), F(X(wf) + X(4.0f)),  // 0x43c508
                                        F(X(hf) + X(4.0f)), false);
                    if (i < saved)
                        device(g)->Blit(tex, x0, y, CcColorInt{0x7fffffffu}, false);
                    else
                        device(g)->Blit(tex, x0, y, false);
                }
            }
            const float tx = F(X(wf) + X(x1));
            font(g)->Printf(tx, y, xstr(0x441ab8), lang(g, 0x41), at<int32_t>(race, 0x24));
            print_race_time<X>(g, race, tx, y);
            y = F(X(hf) + X(y) + X(7.0f));  // 0x43c980
        }
        return;
    }
    case 20: {  // a server of the list (data: its entry)
        u8* s = ptr<u8>(item, mitem::kData);
        if (!s) return;
        if (code == 8) {
            menuitem_set_text_0x429530(item, ptr<char>(s, 0x3c));
            if (!menuitem_selected_0x429510(item)) return;
            lang(g, 0x1d), lang(g, 0x1f), lang(g, 0x1e);  // (unused)
            GtTexture* pics[3] = {texture(ptr<GtTextureReference>(g, 0x11c8)), texture(ptr<GtTextureReference>(g, 0x11cc)),
                                  texture(ptr<GtTextureReference>(g, 0x11d0))};
            const float cx = F(X(fl(g, 0xec)) * X(0.5f) + X(fl(g, 0xe4)));
            GtTexture* pic = pics[at<u32>(s, 0x34) - 1];  // its mode, 1..3
            const int32_t w = pic->GetOriginalWidth(0);
            device(g)->Blit(pic, F(X(cx) - X(w) * X(0.5f)), fl(g, 0xe8), false);
            const float lx = F(X(fl(g, 0xe4)) + X(5.0f));
            const int32_t h = pic->GetOriginalHeight(0);
            GtFont* f = font(g);
            f->halign = GTFONTALIGN(0), f->valign = GTFONTALIGN(0);
            float ly = F(X(h) + X(fl(g, 0xe8)) + X(5.0f));
            font(g)->Printf(lx, ly, xstr(0x441ab8), lang(g, 0x42), at<int32_t>(s, 0x44));  // players
            ly = F(X(ly) + X(20.0f));
            font(g)->halign = GTFONTALIGN(0), font(g)->valign = GTFONTALIGN(0);
            font(g)->Printf(lx, ly, xstr(0x441d34), lang(g, 0x48), ptr<char>(s, 0x40));  // town
            ly = F(X(ly) + X(20.0f));
            font(g)->halign = GTFONTALIGN(0), font(g)->valign = GTFONTALIGN(0);
            font(g)->Printf(lx, ly, xstr(0x441d34), lang(g, 0x47), ptr<char>(s, 0x38));  // address
            ly = F(X(ly) + X(20.0f));
            font(g)->halign = GTFONTALIGN(0), font(g)->valign = GTFONTALIGN(0);
            const u32 link = at<u32>(s, 0x18);
            const u32 fmt = link == at<u32>(g, 0x10bc) ? 0x441d2c : link == at<u32>(g, 0x10b4) ? 0x441d20 : 0x441d18;  // IPX, TCP/IP, N/A
            font(g)->Printf(lx, ly, xstr(fmt), lang(g, 0x49));
            if (at<u8>(s, 0x30)) blit_centred<X>(g, 0x11c0, k05);  // locked
            return;
        }
        if (code == 1 && !at<u8>(s, 0x30)) {  // connect through its link
            const u32 link = at<u32>(s, 0x18);
            if (link == at<u32>(g, 0x10bc)) {
                link_connect(ptr<void>(g, 0x10bc), 0x401f70, ptr<char>(s, 0x38), 0x4dbc);
                at<i64>(g, 0x10f8) = at<i64>(g, 0x10e0);
            } else if (link == at<u32>(g, 0x10b4)) {
                link_connect(ptr<void>(g, 0x10b4), 0x404490, ptr<char>(s, 0x38), 0x4dbc);
                at<i64>(g, 0x10f8) = at<i64>(g, 0x10e0);
            }
            at<u32>(g, 0x28c) = 4;
            at<u32>(g, 0x284) = 2;
        }
        return;
    }
    case 39: {  // the sponsors: left / right step (the picture slides), Enter opens its site
        flags(item, 0, 1, 1);
        if (code == 4) {
            u8* sp;
            do {
                sp = ptr<u8>(g, 0x12e4) ? ptr<u8>(ptr<u8>(g, 0x12e4), 0x0) : ptr<u8>(g, 0x1248);
                set_ptr(g, 0x12e4, sp);
            } while (!sp);
            at<u32>(g, 0x127c) = 0x3e4ccccd;  // 0.2
            return;
        }
        if (code == 3) {
            u8* sp;
            do {
                if (u8* cur = ptr<u8>(g, 0x12e4)) {
                    sp = ptr<u8>(cur, 0x4);
                } else {
                    sp = ptr<u8>(g, 0x1248);
                    if (sp)
                        while (u8* n = ptr<u8>(sp, 0x0)) sp = n;
                }
                set_ptr(g, 0x12e4, sp);
            } while (!sp);
            at<u32>(g, 0x127c) = 0xbe4ccccd;  // -0.2
            return;
        }
        if (code != 1) return;
        cd_pause(g);
        if (char* url = ptr<char>(ptr<u8>(g, 0x12e4), 0x10)) shell_open(url);
        return;
    }
    case 22: {  // the car: left / right through the vehicle types; Enter plays its .avi
        flags(item, 0, 1, 1);
        if (!ptr<u8>(g, 0x12d0)) return;
        const bool had_avi = ptr<u8>(g, 0x127c) != nullptr;
        if (code != 8) game_0x4288e0(g);  // the AVI, its frame and sound released
        if (code == 4 || code == 3) {
            u8* v = find_vtype(g);
            for (;;) {
                if (code == 4) {
                    do v = v ? ptr<u8>(v, 0x4) : ptr<u8>(g, 0x1240);
                    while (!v);
                } else {
                    do {
                        if (v) {
                            v = ptr<u8>(v, 0x8);
                        } else if (u8* e = ptr<u8>(g, 0x1240)) {
                            while (u8* n = ptr<u8>(e, 0x4)) e = n;
                            v = e;
                        } else {
                            v = nullptr;
                        }
                    } while (!v);
                }
                if (v == find_vtype(g) || at<u8>(g, 0x12b2) || !at<u8>(v, 0x11)) break;
            }
            if (v == find_vtype(g)) return;
            at<u32>(g, 0x1270) = code == 4 ? 0x3e4ccccdu : 0xbe4ccccdu;  // +-0.2
            player_set_vehicle_type(ptr<void>(g, 0x12d0), ptr<char>(v, 0x14));
            game_create_drivers_0x41c4a0(g);
            return;
        }
        if (code != 1 || had_avi) return;
        u8* vt = ptr<u8>(ptr<u8>(g, 0x12d0), 0x40);
        if (!vt) return;
        cd_pause(g);
        if (!vehicletype_loaded_0x431510(vt)) {  // no .avi: the web site (string 0x7b)
            shell_open(lang(g, 0x79));
            return;
        }
        char path[0x100];
        crt::sprintf(path, exe::str(0x441d04), ptr<char>(vt, 0x18), ptr<char>(vt, 0x14));  // "Vehicles\%s\%s.avi"
        void* avi = ::operator new(0x1c);
        avi = avi ? fn_0x43a150(avi) : nullptr;
        set_ptr(g, 0x127c, avi);
        if (!fn_0x43a1d0(avi, path)) {
            if (u8* a = ptr<u8>(g, 0x127c)) {
                obj_0x43a180(a);
                ::operator delete(a);
            }
            at<u32>(g, 0x127c) = 0;
            fn_0x424790(g);
            return;
        }
        set_ptr(g, 0x1284, cc_new<GtImage>());
        u8* a = ptr<u8>(g, 0x127c);
        const int32_t ah = at<int32_t>(a, 0x18), aw = at<int32_t>(a, 0x14);
        const GT_FMT fmt = device(g)->GetScreenFormat();
        ptr<GtImage>(g, 0x1284)->Create(aw, ah, fmt);
        set_ptr(g, 0x1288, sound_load_0x408d30(ptr<void>(g, 0x1180), exe::str(0x441cf0), ptr<char>(vt, 0x18), ptr<char>(vt, 0x14)));
        at<u32>(g, 0x1290) = 0xffffffffu;
        at<u32>(g, 0x1294) = 0xffffffffu;
        return;
    }
    case 21: {  // the character: left / right through the portraits (+0x1244)
        flags(item, 0, 1, 1);
        if (!ptr<u8>(g, 0x12d0)) return;
        if (code != 4 && code != 3) return;
        const char* name = player_character_name_0x42b500(ptr<void>(g, 0x12d0));
        u8* c = nullptr;
        do c = c ? ptr<u8>(c, 0x0) : ptr<u8>(g, 0x123c);
        while (c && crt::stricmp(ptr<char>(c, 0xc), name) != 0);
        if (code == 4) {
            c = c ? ptr<u8>(c, 0x0) : ptr<u8>(g, 0x123c);
            if (!c) c = ptr<u8>(g, 0x123c);
            at<u32>(g, 0x126c) = 0x3e4ccccd;
        } else {
            if (c) {
                c = ptr<u8>(c, 0x4);
            } else if (u8* e = ptr<u8>(g, 0x123c)) {
                while (u8* n = ptr<u8>(e, 0x0)) e = n;
                c = e;
            }
            if (!c) {
                c = ptr<u8>(g, 0x123c);
                if (c)
                    while (u8* n = ptr<u8>(c, 0x0)) c = n;
            }
            at<u32>(g, 0x126c) = 0xbe4ccccd;
        }
        player_set_character(ptr<void>(g, 0x12d0), ptr<char>(c, 0xc));  // (a null list reads 0xc)
        game_create_drivers_0x41c4a0(g);
        return;
    }
    case 23: {  // the town: left / right through the towns the mode allows
        if (!ptr<u8>(g, 0x12d0)) return;
        u8* t = ptr<u8>(g, game::kTown);
        if (code == 4) {
            for (;;) {
                do t = t ? ptr<u8>(t, 0x110) : ptr<u8>(g, 0x1238);
                while (!t);
                if (t == ptr<u8>(g, game::kTown) || town_ok(g, t)) break;
            }
            town_step(g, item, t, 0x3e4ccccd);
            return;
        }
        if (code == 3) {
            for (;;) {
                do {
                    if (t) {
                        t = ptr<u8>(t, 0x114);
                    } else {
                        t = ptr<u8>(g, 0x1238);
                        if (t)
                            while (u8* n = ptr<u8>(t, 0x110)) t = n;
                    }
                } while (!t);
                if (t == ptr<u8>(g, game::kTown) || town_ok(g, t)) break;
            }
            town_step(g, item, t, 0xbe4ccccd);
        }
        return;
    }
    case 24: {  // the time limit (0-4, wrapping), shared
        flags(item, 0, 1, 1);
        if (code != 4 && code != 3) return;
        const int32_t cur = at<int32_t>(g, 0x116c);
        int32_t v = code == 4 ? cur + 1 : cur - 1;
        if (v >= 5)
            v = 0;
        else if (v < 0)
            v = 4;
        if (v == cur) return;
        at<int32_t>(g, 0x116c) = v;
        send_time_index(g);
        return;
    }
    case 25: {  // the laps (1-5, wrapping): message 0xd
        flags(item, 0, 1, 1);
        if (code != 4 && code != 3) return;
        const int32_t cur = at<int32_t>(g, 0x1178);
        int32_t v = code == 4 ? cur + 1 : cur - 1;
        if (v > 5)
            v = 1;
        else if (v < 1)
            v = 5;
        if (v == cur) return;
        u8 msg[0x14];
        msg_init(msg, 0, 0xd);
        at<int32_t>(g, 0x1178) = v;
        at<int32_t>(msg, 0x10) = v;
        at<u32>(msg, 0xc) = 0x14;
        msg_broadcast_0x40fc90(msg, g, 1);
        return;
    }
    case 26: {  // the computer opponents (up to 6; at least 1 unless networked)
        const int32_t min = at<u32>(g, 0x2a4) != 2 ? 1 : 0;
        if (code == 4) {
            at<u8>(item, mitem::kBackSound) = 1;
            at<u8>(item, mitem::kEnterSound) = 0;
            if (at<int32_t>(g, 0x1170) >= 6) {
                at<u8>(item, mitem::kSideSound) = 0;
                return;
            }
            at<u8>(item, mitem::kSideSound) = 1;
            at<int32_t>(g, 0x1170) = at<int32_t>(g, 0x1170) + 1;
            game_create_drivers_0x41c4a0(g);
            return;
        }
        if (code == 3) {
            at<u8>(item, mitem::kBackSound) = 1;
            at<u8>(item, mitem::kEnterSound) = 0;
            if (at<int32_t>(g, 0x1170) <= min) {
                at<u8>(item, mitem::kSideSound) = 0;
                return;
            }
            at<u8>(item, mitem::kSideSound) = 1;
            at<int32_t>(g, 0x1170) = at<int32_t>(g, 0x1170) - 1;
            game_create_drivers_0x41c4a0(g);
        }
        return;
    }
    case 34: {  // the chat line
        if (code == 8) {
            if (!menuitem_selected_0x429510(item)) {
                // not selected: the cursor picture blinks after the item
                if (!at<u8>(g, 0x30a)) return;
                const i64 r = (at<i64>(g, 0x10e0) / 100) % 1000;  // _alldiv, _allrem
                if (r > 499) return;
                GtTexture* t = texture(ptr<GtTextureReference>(g, 0x11f0));
                if (!t) return;
                t->GetOriginalWidth(0);
                const float hf = fild(t->GetOriginalHeight(0));
                const X x = menuitem_width_0x429570<X>(item) + X(at<float>(item, mitem::kX)) + X(5.0f);
                const int32_t y = ftol<X>(X(at<float>(item, mitem::kH)) * X(0.5f) + X(at<float>(item, mitem::kY)) - X(hf) * X(0.5f));
                const int32_t xi = ftol<X>(x);
                device(g)->Blit(t, fild(xi), fild(y), false);
                return;
            }
            at<u8>(g, 0x30a) = 0;
            device(g)->SetClipWindow(fl(g, 0xe4), fl(g, 0xe8), F(X(fl(g, 0xec)) + X(fl(g, 0xe4))), F(X(fl(g, 0xe8)) + X(fl(g, 0xf0))));
            const float x0 = fl(g, 0xe4);
            char* input = reinterpret_cast<char*>(g) + 0x108c;
            const float yb = F(X(fl(g, 0xe8)) + X(fl(g, 0xf0)));
            const X iw = X(gtfont_string_width(font(g), xstr(0x441cec), input));  // "%s_"
            float shift = iw > X(200.0f) ? F(X(200.0f) - iw) : 0.0f;  // 0x43c94c
            const float y1 = F(X(yb) - X(16.0f));
            device(g)->Fill(CcColorInt{0x7f000000u}, x0, y1, 200.0f, 16.0f, GT_ALPHA(3), false);
            font(g)->halign = GTFONTALIGN(0), font(g)->valign = GTFONTALIGN(0);
            const i64 r = (at<i64>(g, 0x10e0) / 100) % 1000;
            const char cursor = r > 499 ? ' ' : '_';
            font(g)->Printf(F(X(shift) + X(x0)), y1, xstr(0x441ce4), input, int32_t(cursor));  // "%s%c"
            // the chat lines upwards from the input: "[sender] " in white, the text grey
            float y = y1;
            char* line = reinterpret_cast<char*>(g) + 0x718;
            for (int32_t n = 0x20; n; --n, line += 0x4c) {
                if (crt::strlen(line) < 1) continue;
                font(g)->halign = GTFONTALIGN(0), font(g)->valign = GTFONTALIGN(2);
                font(g)->SetColor(CcColorInt{0xffffffffu});
                u8* p = nullptr;
                do p = p ? ptr<u8>(p, 0x4) : ptr<u8>(g, 0x1228);
                while (p && at<u32>(p, 0x34) != at<u32>(line - 0xc, 0));
                if (p) {
                    shift = F(X(gtfont_string_width(font(g), xstr(0x441cdc), player_name_0x42b4f0(p))));  // "[%s] "
                    font(g)->Printf(x0, y, xstr(0x441cdc), player_name_0x42b4f0(p));
                } else {
                    shift = F(X(gtfont_string_width(font(g), xstr(0x441cdc), line - 8)));
                    font(g)->Printf(x0, y, xstr(0x441cdc), line - 8);
                }
                font(g)->halign = GTFONTALIGN(0), font(g)->valign = GTFONTALIGN(2);
                font(g)->SetColor(CcColorInt{0xffdfdfdfu});
                font(g)->Print(F(X(shift) + X(x0)), y, line);
                y = F(X(y) - (X(gtfont_string_height(font(g), line)) + X(1.0f)));  // (the text as the format)
            }
            device(g)->ResetClipWindow();
            return;
        }
        if (code != 1) return;
        // Enter: trailing spaces cut; a non-empty line is delivered here
        // (message 2, 0x54 bytes: +0x10 the player's id, +0x14 the text) and
        // sent to the host; the input emptied.
        char* input = reinterpret_cast<char*>(g) + 0x108c;
        if (crt::strlen(input) != 0) {
            do {
                if (input[crt::strlen(input) - 1] != 0x20) break;
                input[crt::strlen(input) - 1] = 0;
            } while (crt::strlen(input) != 0);
        }
        if (crt::strlen(input) < 1) return;
        u8 msg[0x54];
        msg_init(msg, 0, 2);
        at<u32>(msg, 0xc) = 0x54;
        at<u32>(msg, 0x10) = at<u32>(ptr<u8>(g, 0x12d0), 0x34);
        copy(reinterpret_cast<char*>(msg) + 0x14, input);
        msg_deliver_0x40fba0(msg, g);
        msg_send_host_0x40fdd0(msg, g, 1);
        copy(input, exe::str(0x44264c));  // ""
        return;
    }
    case 40: {  // the sound volume (the sound device +0x12f0: +0xc, slot 4)
        flags(item, 0, 1, 1);
        void* snd = ptr<void>(g, 0x12e0);
        if (code == 8) {
            if (!at<u32>(item, mitem::kData) && !menuitem_selected_0x429510(item)) return;
            const float v = clamp_volume<X>(X(at<float>(snd, 0xc)));
            volume_bar<X>(g, item, v);
            return;
        }
        if (code == 4) {
            const X v = X(at<float>(snd, 0xc)) + X(0.1f);  // 0x43c5b0
            float f = F(v);
            if (v > X(1.0f)) f = 1.0f;
            vcall<void>(snd, 4, f);
            return;
        }
        if (code == 3) {
            const X v = X(at<float>(snd, 0xc)) - X(0.1f);
            float f = F(v);
            if (v < X(0.0f)) f = 0.0f;
            vcall<void>(snd, 4, f);
        }
        return;
    }
    case 41: {  // the music volume: the mixer's CD line (65535 = 1.0)
        flags(item, 0, 1, 1);
        if (code == 8) {
            if (!at<u32>(item, mitem::kData) && !menuitem_selected_0x429510(item)) return;
            float v = 0.0f;
            if (!at<u8>(g, 0x21)) {
                u32 value = 0;
                sys::MixerDetails d = mixer_details(g, &value);
                if (mixer_get(&d) == 0) v = clamp_volume<X>(X(i64(value)) * X(1.5259021893143654e-05f));  // 0x43c954
            }
            volume_bar<X>(g, item, v);
            return;
        }
        if (code != 4 && code != 3) return;
        X v = X(0.0f);
        if (!at<u8>(g, 0x21)) {
            u32 value = 0;
            sys::MixerDetails d = mixer_details(g, &value);
            if (mixer_get(&d) == 0) v = X(i64(value)) * X(1.5259021893143654e-05f);
        }
        if (code == 4) {
            v = v + X(0.1f);
            if (v > X(1.0f)) v = X(1.0f);
        } else {
            v = v - X(0.1f);
            if (v < X(0.0f)) v = X(0.0f);
        }
        if (at<u8>(g, 0x21)) return;
        u32 value = u32(ftol<X>(v * X(65535.0f)));  // 0x43c978
        sys::MixerDetails d = mixer_details(g, &value);
        mixer_set(&d);
        return;
    }
    case 42: {  // the Delivery Express tutorial (settings +0x31) on / off (strings 8 / 9; info 0x73)
        flags(item, 0, 1, 1);
        if (code == 8) {
            if (!menuitem_selected_0x429510(item)) return;
            font(g)->Print(fl(g, 0xe4), fl(g, 0xe8), lang(g, 0x71));
            GtFont* f2 = ptr<GtFont>(g, 0x1644);
            f2->halign = GTFONTALIGN(1), f2->valign = GTFONTALIGN(1);
            char* s = lang(g, config_get_31_0x40f3b0(settings(g)) ? code : 9);
            ptr<GtFont>(g, 0x1644)->Print(F(X(fl(g, 0xec)) * X(0.5f) + X(fl(g, 0xe4))), F(X(fl(g, 0xf0)) * X(0.5f) + X(fl(g, 0xe8))), s);
            return;
        }
        if (code == 4 || code == 3) config_set_31_0x40f3c0(settings(g), config_get_31_0x40f3b0(settings(g)) == 0);
        return;
    }
    default: return;
    }
}
template void menu_action_0x420010<pux::cc::Real>(Game*, u32, void*);

// ---- the menus' graphics and the general sounds (0x426a00, 0x4270e0) ---------------

// 0x426a00: the menus' graphics, each unless the game has it: the pictures
// (GtImage, 0x50, loaded as the screen's format, not mipmapped, kept in
// memory; dropped when they do not load), then the textures of the game's
// texture group (+0x117c; the name is LoadTexture's format). +0x11b8 is not
// loaded here.
void menu_graphics_0x426a00(Game* g) {
    static constexpr u32 kImages[][2] = {  // PUE1 (0x426a00): no Info-help, no Info-gfun
        {0x119c, 0x44209c}, {0x11a0, 0x44208c}, {0x11a4, 0x442078}, {0x11a8, 0x442064},  // Menu\Back, Info, DarkInfo, Info-miljo
        {0x11ac, 0x442054}, {0x11b0, 0x442044},                                           // Border, matare
    };
    for (const auto& e : kImages) {
        if (at<u32>(g, e[0])) continue;
        set_ptr(g, e[0], cc_new<GtImage>());  // new (0x50), GtImage::GtImage
        const GT_FMT f = ptr<GtDevice>(g, game::kDevice)->GetScreenFormat();
        if (ptr<GtImage>(g, e[0])->LoadAs(xstr(e[1]), f, false, true)) continue;
        if (GtImage* p = ptr<GtImage>(g, e[0])) p->GtImage::~GtImage(), ::operator delete(p);
        at<u32>(g, e[0]) = 0;
    }
    static constexpr u32 kTextures[][2] = {  // PUE1 (0x426a00)
        {0x1184, 0x44203c}, {0x1188, 0x442034}, {0x118c, 0x44202c},                       // top1..3
        {0x1190, 0x442018}, {0x1194, 0x442004}, {0x1198, 0x441ff0},                       // Menu\res_320x240 ...
        {0x11b8, 0x441fe8}, {0x11bc, 0x441fe0}, {0x11c0, 0x441fd8}, {0x11c4, 0x441fcc},  // bock, miljo, lock, computer
        {0x11c8, 0x441fc4}, {0x11cc, 0x441fbc}, {0x11d0, 0x441fb4}, {0x11d4, 0x441fac},  // express, race, bomb, paket
        {0x11d8, 0x4419a4}, {0x11dc, 0x441fa4}, {0x11e0, 0x441f9c}, {0x11e4, 0x441f94},  // champion, Clock, Coin, bomb32
        {0x11e8, 0x441f80}, {0x11ec, 0x441f6c}, {0x11f0, 0x441f64}, {0x11f4, 0x441f5c},  // General\explosion, \pue_logo, Chat, BarBack
        {0x11f8, 0x441f50}, {0x11fc, 0x441f3c}, {0x1200, 0x441f38}, {0x1204, 0x441f30},  // BarFront, Vehicles\default, Up, Down
        {0x1208, 0x441f28}, {0x120c, 0x441f20}, {0x1210, 0x441f18}, {0x1214, 0x441f10},  // Left, Right, Up_b, Down_b
        {0x1218, 0x441f08}, {0x121c, 0x441f00},                                           // Left_b, Right_b
    };
    for (const auto& e : kTextures)
        if (!at<u32>(g, e[0])) set_ptr(g, e[0], ptr<GtTextureGroup>(g, 0x117c)->LoadTexture(xstr(e[1])));
}

// 0x4270e0: the general sounds, each unless the game has it, loaded into the
// game's sound object (+0x1180; 0x408d30).
void general_sounds_0x4270e0(Game* g) {
    static constexpr u32 kSounds[][2] = {  // PUE1 (0x4270e0)
        {0x164c, 0x4421b4}, {0x1650, 0x4421a4}, {0x1654, 0x442190}, {0x1658, 0x44217c},  // General\timeblip, Menu\chat, horny, Pickup
        {0x165c, 0x442168}, {0x1660, 0x442154}, {0x1664, 0x442140}, {0x1668, 0x442128},  // Deliver, Package, LowFuel, Refuling
        {0x166c, 0x442110}, {0x1670, 0x4420fc}, {0x1674, 0x4420e8}, {0x1678, 0x4420d4},  // skidhard, boom, wcrashs, wcrashh
        {0x167c, 0x4420c0}, {0x1680, 0x4420ac},                                           // vcrashs, vcrashh
    };
    for (const auto& e : kSounds)
        if (!at<u32>(g, e[0])) set_ptr(g, e[0], sound_load_0x408d30(ptr<void>(g, 0x1180), exe::str(e[1]), nullptr, nullptr));
}

}  // namespace pux::pue1::game
