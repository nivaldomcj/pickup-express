// The menus of Pickup.exe (docs/game/pickup-exe.md, "Menus"), ported from the
// assembly: the Menu / MenuItem classes (0x4288a0..0x42a744), the server-list
// entry (0x428740, 0x4287e0), the building of every menu (0x4245c0), the
// game's menu action handler (0x41f9d0, menu.cpp) and the loading-progress
// callback (0x41f860). Callees not ported yet: pending/menu.def.
//
// MenuItem (0x44, vtable 0x43c9d4 = {0x429550 delete, 0x4289c0 enter,
// 0x429380 back, 0x4289c0, 0x4289c0, 0x429580 draw}):
//   +0x00 vtable  +0x04 next  +0x08 prev (siblings)  +0x0c parent
//   +0x10 the root menu (the parent's root, or the parent itself)
//   +0x14 first child
//   +0x18 (byte) selectable (1)  +0x19 (byte) disabled (grey)  +0x1a (byte)
//   hidden: an item is chosen by the cursor only if selectable, enabled
//   and shown
//   +0x1c text (_strdup)
//   +0x20 (byte) Enter plays Enter.wav (1)  +0x21 (byte) Esc plays Exit.wav
//   (1)  +0x22 (byte) left/right play Select.wav (0)
//   +0x24 (float) fixed height (0: the font's height of the text)
//   +0x28 the object told of the item's actions (the Game: its vtable slot
//   0 = 0x41f9d0, called (code, item)), +0x2c its action id, +0x30 its data
//   +0x34 x  +0x38 y  +0x3c width  +0x40 height + 1 (set by the menu's draw)
// Its kinds (the same 0x44 bytes unless said):
//   kind 2 (0x48, vtable 0x43d9fc, draw 0x4294e0): a text, not selectable,
//     in its own colour +0x44; tabs are line breaks, its height the lines
//     times the menu's line height
//   kind 3 (0x43ca04, enter 0x429570): a submenu (Enter goes to its first
//     child)
//   kind 4 (0x43ca1c, enter 0x429380): "back" (Enter goes to the parent)
//   MenuValueItem (0x48, 0x43ca34, delete 0x429640, draw 0x429680): a text
//     and a value (+0x44, _strdup) drawn "%s = %s" (selected) or "%s   %s"
// Menu (0x88, vtable 0x43c9bc: the MenuItem's with delete 0x4289d0): the
// root MenuItem of a menu (its items its children, submenus their children)
//   +0x44 (byte) active  +0x45 (byte) centred  +0x48 +0x4c (floats) the mouse
//   position, kept on the screen  +0x50 the item under the cursor
//   +0x54 the device (GtDevice)  +0x58 the sound device (game +0x12f0)
//   +0x5c its sound object (the device's slot 9)  +0x60 font150 (GtFont)
//   +0x64 (float) line height  +0x68 0
//   +0x6c colours: selected 0xfff78727  +0x70 normal 0xffffffff
//   +0x74 disabled 0x3fffffff
//   +0x78 Select.wav  +0x7c Enter.wav  +0x80 Exit.wav  +0x84 Error.wav
//
// Action codes the menus send to the item's object (+0x28, slot 0):
//   1 Enter  2 Esc  3 left  4 right  5 up (before)  6 down (before)
//   7 the cursor moved onto the item  8 the item is about to be drawn
//
// Server-list entry (at least 0x48 bytes, no vtable; in the game's list +0x1254):
//   +0x00 next  +0x04 prev  +0x08 the game  +0x10, +0x14 0  +0x18 its
//   address (argument)  +0x1c its menu item (a MenuItem in the Server menu
//   +0x9c, action 0x14 with the entry as data)  +0x20..+0x2c 0
//   +0x38 +0x3c +0x40 strings (freed with free)  +0x44 0
#pragma once

#include "cc/clip.h"
#include "cc/gtdevice.h"
#include "cc/gttexture.h"
#include "game/content.h"
#include "game/lang.h"
#include "game/settings.h"  // crtx::toupper (MenuText, 0x429400)

// GtFont's measures (src/cc/gtfont.cpp): exports returning their ST(0).
extern "C" pux::cc::Real __cdecl gtfont_string_width(GtFont* f, char* fmt, ...) CC_MSVC_NAME("?GetStringWidth@GtFont@@QAAMPADZZ");
extern "C" pux::cc::Real __cdecl gtfont_string_height(GtFont* f, char* fmt, ...) CC_MSVC_NAME("?GetStringHeight@GtFont@@QAAMPADZZ");

namespace pux::pue2::game {

namespace mitem {
constexpr unsigned kSize = 0x44, kNext = 0x04, kPrev = 0x08, kParent = 0x0c, kRoot = 0x10, kFirst = 0x14, kSelectable = 0x18,
                   kDisabled = 0x19, kHidden = 0x1a, kText = 0x1c, kEnterSound = 0x20, kBackSound = 0x21, kSideSound = 0x22,
                   kHeight = 0x24, kTarget = 0x28, kAction = 0x2c, kData = 0x30, kX = 0x34, kY = 0x38, kW = 0x3c, kH = 0x40,
                   kExtra = 0x44;  // kind 2: colour; MenuValueItem: value
constexpr unsigned kSlotDelete = 0, kSlotEnter = 1, kSlotBack = 2, kSlotDraw = 5;
}  // namespace mitem
namespace menu {
constexpr unsigned kSize = 0x88, kActive = 0x44, kCentred = 0x45, kMouseX = 0x48, kMouseY = 0x4c, kSel = 0x50, kDevice = 0x54,
                   kSoundDev = 0x58, kSounds = 0x5c, kFont = 0x60, kLineHeight = 0x64, kColSel = 0x6c, kColNormal = 0x70,
                   kColDisabled = 0x74, kSndSelect = 0x78, kSndEnter = 0x7c, kSndExit = 0x80, kSndError = 0x84;
// The action codes (the item's object's slot 0).
constexpr u32 kEnter = 1, kBack = 2, kLeft = 3, kRight = 4, kUp = 5, kDown = 6, kFocus = 7, kDraw = 8;
}  // namespace menu
// The game's menus (built by 0x4245c0) and the one shown (+0x94).
namespace game {
constexpr unsigned kMenu = 0x88, kMainMenu = 0x8c, kServerMenu = 0x90, kExpressMenu = 0x94, kBombMenu = 0x98, kStuntMenu = 0x9c,
                   kClientMenu = 0xa0, kChampMenu = 0xa4, kServerIngame = 0xa8, kClientIngame = 0xac, kChampIngame = 0xb0,
                   kRetryMenu = 0xb4, kSaveMenu = 0xb8, kContinueMenu = 0xbc, kQuitMenu = 0xc0, kGlobalfunMenu = 0xc4,
                   kLang = 0x12ac, kServers = 0x1244, kLocalPlayer = 0x12c4;
}

// ---- vtables -------------------------------------------------------------------

void* PUX_THISCALL menu_delete_0x4289d0(void* m, u32 flags);
void* PUX_THISCALL menuitem_delete_0x429550(void* it, u32 flags);
void* PUX_THISCALL menuitem_first_0x429570(void* it);
void* PUX_THISCALL menuitem_parent_0x429380(void* it);
void* PUX_THISCALL menuvalue_delete_0x429640(void* it, u32 flags);
void PUX_THISCALL menuitem_draw_0x429580(void* it);
void PUX_THISCALL menutext_draw_0x4294e0(void* it);
void PUX_THISCALL menuvalue_draw_0x429680(void* it);
namespace vt {
#ifdef PUX_SUBST
inline void* const* menu() { return reinterpret_cast<void* const*>(0x43c9bc); }
inline void* const* menuitem() { return reinterpret_cast<void* const*>(0x43c9d4); }
inline void* const* menutext() { return reinterpret_cast<void* const*>(0x43c9ec); }
inline void* const* menusub() { return reinterpret_cast<void* const*>(0x43ca04); }
inline void* const* menuback() { return reinterpret_cast<void* const*>(0x43ca1c); }
inline void* const* menuvalue() { return reinterpret_cast<void* const*>(0x43ca34); }
#else
extern void* const kMenu[6];
extern void* const kMenuItem[6];
extern void* const kMenuText[6];
extern void* const kMenuSub[6];
extern void* const kMenuBack[6];
extern void* const kMenuValue[6];
inline void* const* menu() { return kMenu; }
inline void* const* menuitem() { return kMenuItem; }
inline void* const* menutext() { return kMenuText; }
inline void* const* menusub() { return kMenuSub; }
inline void* const* menuback() { return kMenuBack; }
inline void* const* menuvalue() { return kMenuValue; }
#endif
}  // namespace vt

namespace menu_detail {
// The cursor stops on an item if it is selectable, enabled and shown.
inline bool eligible(u8* it) {
    return at<u8>(it, mitem::kSelectable) && !at<u8>(it, mitem::kDisabled) && !at<u8>(it, mitem::kHidden);
}
inline GtFont* font(void* m) { return ptr<GtFont>(m, menu::kFont); }
inline void play(void* m, unsigned snd) { fn_0x409350(ptr<void>(m, snd), 0, 0); }
// The item's object told of an action (slot 0: code, item).
inline void tell(void* it, u32 code) {
    if (void* t = ptr<void>(it, mitem::kTarget)) vcall<void>(t, 0, code, it);
}
}  // namespace menu_detail

// ---- MenuItem (0x429170..0x429680) ---------------------------------------------

// 0x429170 (parent, text): no links, the parent and its root (the parent
// itself when it has none), selectable, the text _strdup'd, Enter and Esc
// sounds on; appended to the parent's children.
inline void* menuitem_ctor_0x429170(void* it, void* parent, const char* text) {
    using namespace mitem;
    set_vtable(it, vt::menuitem());
    at<u32>(it, kNext) = 0;
    at<u32>(it, kPrev) = 0;
    set_ptr(it, kParent, parent);
    at<u32>(it, kRoot) = parent ? at<u32>(parent, kRoot) : 0;
    at<u32>(it, kFirst) = 0;
    at<u8>(it, kSelectable) = 1;
    at<u8>(it, kDisabled) = 0;
    at<u8>(it, kHidden) = 0;
    set_ptr(it, kText, text ? crt::strdup(text) : nullptr);
    at<u32>(it, kHeight) = 0;
    at<u32>(it, kTarget) = 0;
    at<u32>(it, kAction) = 0;
    at<u32>(it, kData) = 0;
    at<u8>(it, kEnterSound) = 1;
    at<u8>(it, kBackSound) = 1;
    at<u8>(it, kSideSound) = 0;
    if (u8* p = ptr<u8>(it, kParent)) {
        if (at<u32>(it, kRoot) == 0) set_ptr(it, kRoot, parent);
        at<u32>(it, kPrev) = at<u32>(p, kFirst);
        if (ptr<u8>(it, kPrev)) {
            while (at<u32>(ptr<u8>(it, kPrev), kNext)) at<u32>(it, kPrev) = at<u32>(ptr<u8>(it, kPrev), kNext);
            set_ptr(ptr<u8>(it, kPrev), kNext, it);
        } else {
            set_ptr(p, kFirst, it);
        }
    }
    return it;
}

// 0x429220: the destructor body: the root's cursor moves off the item (to
// its previous sibling, else the next, else the parent), the children
// deleted (slot 0, each unlinks itself), the item unlinked, its text freed.
inline void menuitem_dtor_0x429220(void* it) {
    using namespace mitem;
    set_vtable(it, vt::menuitem());
    if (u8* r = ptr<u8>(it, kRoot); r && ptr<void>(r, menu::kSel) == it) {
        at<u32>(r, menu::kSel) = at<u32>(it, kPrev);
        if (!at<u32>(ptr<u8>(it, kRoot), menu::kSel)) at<u32>(ptr<u8>(it, kRoot), menu::kSel) = at<u32>(it, kNext);
        if (!at<u32>(ptr<u8>(it, kRoot), menu::kSel)) at<u32>(ptr<u8>(it, kRoot), menu::kSel) = at<u32>(it, kParent);
    }
    while (u8* c = ptr<u8>(it, kFirst)) vcall<void*>(c, kSlotDelete, 1u);
    if (u8* n = ptr<u8>(it, kNext)) at<u32>(n, kPrev) = at<u32>(it, kPrev);
    if (u8* p = ptr<u8>(it, kPrev))
        at<u32>(p, kNext) = at<u32>(it, kNext);
    else if (u8* par = ptr<u8>(it, kParent))
        at<u32>(par, kFirst) = at<u32>(it, kNext);
    if (char* s = ptr<char>(it, kText)) crt::free(s);
}

// 0x429550 (slot 0, flags): the scalar deleting destructor.
inline void* PUX_THISCALL menuitem_delete_0x429550(void* it, u32 flags) {
    menuitem_dtor_0x429220(it);
    if (flags & 1) ::operator delete(it);
    return it;
}

// 0x4292b0: the item is under its menu's cursor.
inline bool menuitem_selected_0x4292b0(void* it) {
    return ptr<void>(ptr<u8>(it, mitem::kRoot), menu::kSel) == it;
}

// 0x4292d0 (text): replaces the text (the old one freed, the new _strdup'd).
inline void menuitem_set_text_0x4292d0(void* it, const char* text) {
    if (char* s = ptr<char>(it, mitem::kText)) crt::free(s);
    set_ptr(it, mitem::kText, text ? crt::strdup(text) : nullptr);
}

// 0x429310: the width of the text in the root's font (ST(0) unrounded).
template <class X>
X menuitem_width_0x429310(void* it) {
    return X(gtfont_string_width(menu_detail::font(ptr<u8>(it, mitem::kRoot)), ptr<char>(it, mitem::kText)));
}

// 0x429330: the fixed height, or (0) the text's height in the root's font.
template <class X>
X menuitem_height_0x429330(void* it) {
    const float h = at<float>(it, mitem::kHeight);
    if (!(h == 0.0f)) return X(h);  // 0x43c518 (fcomp; NaN keeps it)
    return X(gtfont_string_height(menu_detail::font(ptr<u8>(it, mitem::kRoot)), ptr<char>(it, mitem::kText)));
}

// 0x429360 (object, action, data): who is told of the item's actions.
inline void menuitem_set_target_0x429360(void* it, void* target, u32 action, u32 data) {
    set_ptr(it, mitem::kTarget, target);
    at<u32>(it, mitem::kAction) = action;
    at<u32>(it, mitem::kData) = data;
}

// 0x429390 (name, deep): the child whose text is name (_stricmp); with deep,
// then each child's children (one level: the recursion passes 0). Null if
// none.
inline void* menuitem_find_0x429390(void* it, const char* name, bool deep) {
    for (u8* c = ptr<u8>(it, mitem::kFirst); c; c = ptr<u8>(c, mitem::kNext))
        if (crt::stricmp(ptr<char>(c, mitem::kText), name) == 0) return c;
    if (!deep) return nullptr;
    for (u8* c = ptr<u8>(it, mitem::kFirst); c; c = ptr<u8>(c, mitem::kNext))
        if (void* f = menuitem_find_0x429390(c, name, false)) return f;
    return nullptr;
}

// 0x429580 (slot 5): the text in the root's font at (x + 3, y + 1), in the
// selected colour, else the disabled or the normal one.
inline void PUX_THISCALL menuitem_draw_0x429580(void* it) {
    using namespace mitem;
    u8* r = ptr<u8>(it, kRoot);
    const unsigned col = ptr<void>(r, menu::kSel) == it ? menu::kColSel : at<u8>(it, kDisabled) ? menu::kColDisabled : menu::kColNormal;
    menu_detail::font(r)->SetColor(at<CcColorInt>(r, col));
    if (char* s = ptr<char>(it, kText)) {
        // fld; fadd 1.0 (0x43c548) / 3.0 (0x43c574); fstp: the float sum
        // rounded once, as float arithmetic gives
        const float y = at<float>(it, kY) + 1.0f;
        const float x = at<float>(it, kX) + 3.0f;
        menu_detail::font(ptr<u8>(it, kRoot))->Print(x, y, s);
    }
}

// 0x429570 (kind 3, slot 1): Enter goes to the first child (or stays).
inline void* PUX_THISCALL menuitem_first_0x429570(void* it) {
    if (void* c = ptr<void>(it, mitem::kFirst)) return c;
    return it;
}
// 0x429380 (slot 2; kind 4's slot 1): the parent.
inline void* PUX_THISCALL menuitem_parent_0x429380(void* it) { return ptr<void>(it, mitem::kParent); }

// 0x429400 (parent, text, colour): kind 2, a text not selectable in its own
// colour; the copy of the text upper-cased (below); the height is the lines
// times the menu's line height.
template <class X>
void* menutext_ctor_0x429400(void* it, void* parent, const char* text, u32 colour) {
    menuitem_ctor_0x429170(it, parent, text);
    set_vtable(it, vt::menutext());
    at<u8>(it, mitem::kSelectable) = 0;
    at<u32>(it, mitem::kExtra) = colour;
    // PUE2 upper-cases the text: a line feed counts a line, å ä ö become Å Ä Ö, any other
    // byte goes through msvcrt's toupper (sign-extended: the C locale changes a-z only).
    // PT-BR's 0x42a470 turns a tab into a line feed and a line feed into a space instead.
    int32_t lines = 1;
    for (char* p = ptr<char>(it, mitem::kText); *p; ++p) {  // a null text is read (as the original)
        switch (static_cast<u8>(*p)) {
        case 0x0a: ++lines; break;
        case 0xe5: *p = char(0xc5); break;  // å
        case 0xe4: *p = char(0xc4); break;  // ä
        case 0xf6: *p = char(0xd6); break;  // ö
        default: *p = char(crtx::toupper(int(*p))); break;
        }
    }
    at<float>(it, mitem::kHeight) = F(X(lines) * X(at<float>(ptr<u8>(it, mitem::kRoot), menu::kLineHeight)));
    return it;
}

// 0x4294e0 (kind 2, slot 5): the text in the item's colour.
inline void PUX_THISCALL menutext_draw_0x4294e0(void* it) {
    using namespace mitem;
    menu_detail::font(ptr<u8>(it, kRoot))->SetColor(at<CcColorInt>(it, kExtra));
    if (char* s = ptr<char>(it, kText)) {
        const float y = at<float>(it, kY) + 1.0f;
        const float x = at<float>(it, kX) + 3.0f;
        menu_detail::font(ptr<u8>(it, kRoot))->Print(x, y, s);
    }
}

// 0x429530 (parent, text): kind 3, a submenu.
inline void* menusub_ctor_0x429530(void* it, void* parent, const char* text) {
    menuitem_ctor_0x429170(it, parent, text);
    set_vtable(it, vt::menusub());
    return it;
}
// 0x4295e0 (parent, text): kind 4, back to the parent.
inline void* menuback_ctor_0x4295e0(void* it, void* parent, const char* text) {
    menuitem_ctor_0x429170(it, parent, text);
    set_vtable(it, vt::menuback());
    return it;
}

// 0x429600 (parent, text, value): a MenuValueItem, the value _strdup'd.
inline void* menuvalue_ctor_0x429600(void* it, void* parent, const char* text, const char* value) {
    menuitem_ctor_0x429170(it, parent, text);
    set_vtable(it, vt::menuvalue());
    set_ptr(it, mitem::kExtra, value ? crt::strdup(value) : nullptr);
    return it;
}
// 0x429640 (slot 0, flags): the value freed, then as a MenuItem.
inline void* PUX_THISCALL menuvalue_delete_0x429640(void* it, u32 flags) {
    set_vtable(it, vt::menuvalue());
    if (char* v = ptr<char>(it, mitem::kExtra)) crt::free(v);
    menuitem_dtor_0x429220(it);
    if (flags & 1) ::operator delete(it);
    return it;
}
// 0x429680 (slot 5): "%s = %s" (selected) or "%s   %s" (text, value), or
// the text alone ("%s") without a value; colours as 0x429580.
inline void PUX_THISCALL menuvalue_draw_0x429680(void* it) {
    using namespace mitem;
    u8* r = ptr<u8>(it, kRoot);
    const bool sel = ptr<void>(r, menu::kSel) == it;
    const unsigned col = sel ? menu::kColSel : at<u8>(it, kDisabled) ? menu::kColDisabled : menu::kColNormal;
    menu_detail::font(r)->SetColor(at<CcColorInt>(r, col));
    char* s = ptr<char>(it, kText);
    if (!s) return;
    const float y = at<float>(it, kY) + 1.0f;
    const float x = at<float>(it, kX) + 3.0f;
    if (char* v = ptr<char>(it, kExtra))
        menu_detail::font(ptr<u8>(it, kRoot))->Printf(x, y, xstr(sel ? 0x4423a8 : 0x4423a0), s, v);
    else
        menu_detail::font(ptr<u8>(it, kRoot))->Printf(x, y, xstr(0x441ed0), s);
}

// ---- Menu (0x4288a0..0x429130) ---------------------------------------------------

// 0x4288a0 (device, sound device, name): a root MenuItem named name; the
// sound object (the sound device's slot 9), font150 (Fonts), the four menu
// sounds, the line height (the height of the characters 1..255 in one
// string), the colours; inactive, not centred, no cursor.
template <class X>
void* menu_ctor_0x4288a0(void* m, GtDevice* dev, void* sound, const char* name) {
    using namespace menu;
    menuitem_ctor_0x429170(m, nullptr, name);
    set_vtable(m, vt::menu());
    set_ptr(m, kDevice, dev);
    set_ptr(m, kSoundDev, sound);
    set_ptr(m, kSounds, vcall<void*>(sound, 9));
    at<u8>(m, kActive) = 0;
    at<u8>(m, kCentred) = 0;
    set_ptr(m, kFont, cc_new<GtFont>(ptr<GtDevice>(m, kDevice), xstr(0x4417b0)));  // "Fonts"
    at<u32>(m, kSel) = 0;
    menu_detail::font(m)->Load(xstr(0x44179c));  // "Fonts\font150.fnt"
    set_ptr(m, kSndSelect, sound_load_0x408c90(ptr<void>(m, kSounds), exe::str(0x442390), nullptr, nullptr));  // "Menu\Select.wav"
    set_ptr(m, kSndEnter, sound_load_0x408c90(ptr<void>(m, kSounds), exe::str(0x442380), nullptr, nullptr));   // "Menu\Enter.wav"
    set_ptr(m, kSndExit, sound_load_0x408c90(ptr<void>(m, kSounds), exe::str(0x442370), nullptr, nullptr));    // "Menu\Exit.wav"
    set_ptr(m, kSndError, sound_load_0x408c90(ptr<void>(m, kSounds), exe::str(0x442360), nullptr, nullptr));   // "Menu\Error.wav"
    char chars[0x100];
    for (int32_t i = 0; i < 0x100; ++i) chars[i] = char(i + 1);  // 1..255, then 0
    at<float>(m, kLineHeight) = F(X(gtfont_string_height(menu_detail::font(m), chars)));
    at<u32>(m, kColNormal) = 0xffffffffu;
    at<u32>(m, 0x68) = 0;
    at<u32>(m, kColSel) = 0xfff78727u;
    at<u32>(m, kColDisabled) = 0x3fffffffu;
    return m;
}

// 0x4289d0 (slot 0, flags): font150 and the sound object deleted, then as a
// MenuItem.
inline void* PUX_THISCALL menu_delete_0x4289d0(void* m, u32 flags) {
    using namespace menu;
    set_vtable(m, vt::menu());
    if (GtFont* f = ptr<GtFont>(m, kFont)) cc_delete(f);
    at<u32>(m, kFont) = 0;
    if (u8* s = ptr<u8>(m, kSounds)) {
        fn_0x408ae0(s);
        ::operator delete(s);
    }
    at<u32>(m, kSounds) = 0;
    menuitem_dtor_0x429220(m);
    if (flags & 1) ::operator delete(m);
    return m;
}

// 0x428a40 (x, y, width, unused): draws an active menu. The cursor goes to
// the first item if it has none, then to the first item from it on that it
// can stop on (unchanged if none). Each shown item (from the first sibling
// of the cursor's) gets its place: x (or centred in width), y, width, and
// its height + 1 (fixed or the text's); its object is told (8), it draws
// itself (slot 5), and y moves down by that height. Then the mouse position
// is kept within the screen.
template <class X>
void menu_draw_0x428a40(void* m, float x, float y, float w, float) {
    using namespace menu;
    if (!at<u8>(m, kActive)) return;
    if (!at<u32>(m, kSel)) at<u32>(m, kSel) = at<u32>(m, mitem::kFirst);
    u8* const sel = ptr<u8>(m, kSel);
    u8* head = sel;
    while (u8* p = ptr<u8>(head, mitem::kPrev)) head = p;
    // (the original then walks from it to the last item, the result unused)
    for (u8* e = sel; e; e = ptr<u8>(e, mitem::kNext)) {
        if (menu_detail::eligible(e)) {
            set_ptr(m, kSel, e);
            break;
        }
    }
    for (u8* e = head; e; e = ptr<u8>(e, mitem::kNext)) {
        if (at<u8>(e, mitem::kHidden)) continue;
        if (at<u8>(m, kCentred)) {
            const float cx = F(X(w) * X(0.5f) + X(x));  // 0x43c524
            const X tw = X(gtfont_string_width(menu_detail::font(m), ptr<char>(e, mitem::kText)));
            at<float>(e, mitem::kX) = F(X(cx) - tw * X(0.5f));
        } else {
            at<float>(e, mitem::kX) = x;
        }
        at<float>(e, mitem::kY) = y;
        at<float>(e, mitem::kW) = w;
        const float fixed = at<float>(e, mitem::kHeight);
        const X h = !(fixed == 0.0f) ? X(fixed) : X(gtfont_string_height(menu_detail::font(m), ptr<char>(e, mitem::kText)));
        at<float>(e, mitem::kH) = F(h + X(1.0f));
        menu_detail::tell(e, kDraw);
        vcall<void>(e, mitem::kSlotDraw);
        y = F(X(y) + X(at<float>(e, mitem::kH)));
    }
    GtDevice* dev = ptr<GtDevice>(m, kDevice);
    if (at<float>(m, kMouseX) < 0.0f)
        at<float>(m, kMouseX) = 0.0f;
    else if (at<float>(m, kMouseX) >= dev->screen_w)
        at<float>(m, kMouseX) = F(X(dev->screen_w) - X(1.0f));
    if (at<float>(m, kMouseY) < 0.0f)
        at<float>(m, kMouseY) = 0.0f;
    else if (at<float>(m, kMouseY) >= dev->screen_h)
        at<float>(m, kMouseY) = F(X(dev->screen_h) - X(1.0f));
    GtVertex unused;  // constructed and never used (the original's dead local)
    (void)unused;
}

// 0x428c10: shows the menu with the mouse at (0, 0).
inline void menu_activate_0x428c10(void* m) {
    at<u8>(m, menu::kActive) = 1;
    at<u32>(m, menu::kMouseX) = 0;
    at<u32>(m, menu::kMouseY) = 0;
}

// 0x4290e0 (item, any): the item before (null: the last child), or with
// !any the first one before it (from the last child itself) the cursor can
// stop on; null if none.
inline void* menu_prev_0x4290e0(void* m, void* item, bool any) {
    u8* e;
    if (!item) {
        e = ptr<u8>(m, mitem::kFirst);
        if (!e) return nullptr;
        while (u8* n = ptr<u8>(e, mitem::kNext)) e = n;
    } else {
        e = ptr<u8>(item, mitem::kPrev);
    }
    if (!e || any) return e;
    for (; e; e = ptr<u8>(e, mitem::kPrev))
        if (menu_detail::eligible(e)) return e;
    return nullptr;
}

// 0x429130 (item, any): the item after (null: the first child), or with
// !any the first one after it the cursor can stop on.
inline void* menu_next_0x429130(void* m, void* item, bool any) {
    u8* e = item ? ptr<u8>(item, mitem::kNext) : ptr<u8>(m, mitem::kFirst);
    if (!e || any) return e;
    for (; e; e = ptr<u8>(e, mitem::kNext))
        if (menu_detail::eligible(e)) return e;
    return nullptr;
}

// 0x428fb0: the cursor up: its object told (5); to the previous item it can
// stop on (none: nothing); the same item (the object moved the cursor)
// plays Error.wav, another is told (7) and plays Select.wav.
inline void menu_up_0x428fb0(void* m) {
    u8* cur = ptr<u8>(m, menu::kSel);
    if (!cur) return;
    menu_detail::tell(cur, menu::kUp);
    u8* e = ptr<u8>(cur, mitem::kPrev);
    while (e && !menu_detail::eligible(e)) e = ptr<u8>(e, mitem::kPrev);
    if (!e) return;
    if (e == ptr<u8>(m, menu::kSel)) {
        menu_detail::play(m, menu::kSndError);
        return;
    }
    set_ptr(m, menu::kSel, e);
    menu_detail::tell(e, menu::kFocus);
    menu_detail::play(m, menu::kSndSelect);
}

// 0x429030: the cursor down (6), as 0x428fb0.
inline void menu_down_0x429030(void* m) {
    u8* cur = ptr<u8>(m, menu::kSel);
    if (!cur) return;
    menu_detail::tell(cur, menu::kDown);
    u8* e = ptr<u8>(cur, mitem::kNext);
    while (e && !menu_detail::eligible(e)) e = ptr<u8>(e, mitem::kNext);
    if (!e) return;
    if (e == ptr<u8>(m, menu::kSel)) {
        menu_detail::play(m, menu::kSndError);
        return;
    }
    set_ptr(m, menu::kSel, e);
    menu_detail::tell(e, menu::kFocus);
    menu_detail::play(m, menu::kSndSelect);
}

// 0x4290b0: right on the cursor's item: its object told (4); Select.wav if
// the item (as the cursor is now) has its side sound.
inline void menu_right_0x4290b0(void* m) {
    u8* cur = ptr<u8>(m, menu::kSel);
    if (!cur) return;
    menu_detail::tell(cur, menu::kRight);
    if (at<u8>(ptr<u8>(m, menu::kSel), mitem::kSideSound)) menu_detail::play(m, menu::kSndSelect);
}

namespace menu_detail {
// Enter (code 1, slot 1) and Esc (code 2, slot 2), inlined in 0x428c20: the
// object told, the cursor to what the item's slot gives (from the cursor as
// it is then); none, or the menu itself, keeps the item and hides the menu;
// the item's sound.
inline void go(void* m, u32 code, unsigned slot, unsigned flag, unsigned snd) {
    u8* cur = ptr<u8>(m, menu::kSel);
    if (!cur) return;
    tell(cur, code);
    void* r = vcall<void*>(ptr<u8>(m, menu::kSel), slot);
    set_ptr(m, menu::kSel, r);
    if (!r || r == m) {
        set_ptr(m, menu::kSel, cur);
        at<u8>(m, menu::kActive) = 0;
    }
    if (at<u8>(cur, flag)) play(m, snd);
}
// Left (code 3), inlined: as 0x4290b0.
inline void left(void* m) {
    u8* cur = ptr<u8>(m, menu::kSel);
    if (!cur) return;
    tell(cur, menu::kLeft);
    if (at<u8>(ptr<u8>(m, menu::kSel), mitem::kSideSound)) play(m, menu::kSndSelect);
}
}  // namespace menu_detail

// 0x428c20 (event): an input event (+0x10 type, +0x14 value) for the menu.
//   type 1 (a DirectInput key): Esc back, Enter / keypad Enter in, arrows
//   type 3 (a window key, VK_): Return in, Escape back, arrows (right as
//   0x4290b0)
//   type 7, 8: the mouse moved by the value (x, y)
template <class X>
void menu_key_0x428c20(void* m, void* ev) {
    using namespace menu;
    const int32_t v = at<int32_t>(ev, 0x14);
    switch (at<u32>(ev, 0x10)) {
    case 7: at<float>(m, kMouseX) = F(X(v) + X(at<float>(m, kMouseX))); break;
    case 8: at<float>(m, kMouseY) = F(X(v) + X(at<float>(m, kMouseY))); break;
    case 1:
        switch (v) {  // DIK_
        case 0x01: menu_detail::go(m, kBack, mitem::kSlotBack, mitem::kBackSound, kSndExit); break;  // Escape
        case 0x1c:                                                                                  // Return
        case 0x9c: menu_detail::go(m, kEnter, mitem::kSlotEnter, mitem::kEnterSound, kSndEnter); break;  // keypad Enter
        case 0xc8: menu_up_0x428fb0(m); break;
        case 0xcb: menu_detail::left(m); break;
        case 0xcd: menu_right_0x4290b0(m); break;  // (inlined as the same code)
        case 0xd0: menu_down_0x429030(m); break;
        default: break;
        }
        break;
    case 3:
        switch (v) {  // VK_
        case 0x0d: menu_detail::go(m, kEnter, mitem::kSlotEnter, mitem::kEnterSound, kSndEnter); break;
        case 0x1b: menu_detail::go(m, kBack, mitem::kSlotBack, mitem::kBackSound, kSndExit); break;
        case 0x25: menu_detail::left(m); break;
        case 0x26: menu_up_0x428fb0(m); break;
        case 0x27: menu_right_0x4290b0(m); break;
        case 0x28: menu_down_0x429030(m); break;
        default: break;
        }
        break;
    default: break;
    }
}

// ---- the server list (0x428740, 0x4287e0) ------------------------------------------

// 0x428740 (game, address): an entry appended to the game's list +0x1254,
// with a MenuItem (no text) in the Server menu +0x9c that tells the game
// (action 0x14, the entry as data).
inline void* server_ctor_0x428740(void* s, Game* g, u32 address) {
    set_ptr(s, 0x8, g);
    at<u32>(s, 0x4) = at<u32>(g, game::kServers);
    if (ptr<u8>(s, 0x4)) {
        while (at<u32>(ptr<u8>(s, 0x4), 0x0)) at<u32>(s, 0x4) = at<u32>(ptr<u8>(s, 0x4), 0x0);
        set_ptr(ptr<u8>(s, 0x4), 0x0, s);
    } else {
        set_ptr(g, game::kServers, s);
    }
    at<u32>(s, 0x0) = 0;
    at<u32>(s, 0x10) = 0;
    at<u32>(s, 0x14) = 0;
    at<u32>(s, 0x18) = address;
    for (unsigned off = 0x38; off <= 0x44; off += 4) at<u32>(s, off) = 0;
    for (unsigned off = 0x20; off <= 0x2c; off += 4) at<u32>(s, off) = 0;
    void* it = ::operator new(mitem::kSize);
    if (it) it = menuitem_ctor_0x429170(it, ptr<u8>(ptr<u8>(s, 0x8), game::kServerMenu), nullptr);
    set_ptr(s, 0x1c, it);
    menuitem_set_target_0x429360(it, ptr<u8>(s, 0x8), 0x14, pux::cc::ptr_bits(s));
    return s;
}

// 0x4287e0: an entry's destructor body: unlinked, its strings freed, its
// menu item deleted.
inline void server_dtor_0x4287e0(void* s) {
    if (u8* n = ptr<u8>(s, 0x0)) at<u32>(n, 0x4) = at<u32>(s, 0x4);
    if (u8* p = ptr<u8>(s, 0x4))
        at<u32>(p, 0x0) = at<u32>(s, 0x0);
    else
        at<u32>(ptr<u8>(s, 0x8), game::kServers) = at<u32>(s, 0x0);
    if (void* p = ptr<void>(s, 0x40)) crt::free(p);
    if (void* p = ptr<void>(s, 0x3c)) crt::free(p);
    if (void* p = ptr<void>(s, 0x38)) crt::free(p);
    if (u8* it = ptr<u8>(s, 0x1c)) vcall<void*>(it, mitem::kSlotDelete, 1u);
}

// ---- the game's side (menu.cpp) ----------------------------------------------------

// 0x4245c0: (re)builds every menu of the game (+0x8c..+0xc4).
void menus_build_0x4245c0(Game* g);
// 0x426830: the menus' pictures and textures, each unless the game has it.
void menu_graphics_0x426830(Game* g);
// 0x426f80: the general sounds (game +0x165c..+0x1690), each unless the game has it.
void general_sounds_0x426f80(Game* g);
// 0x41f9d0 (Game vtable slot 0; code, item): the action of a menu item.
template <class X>
void PUX_THISCALL menu_action_0x41f9d0(Game* g, u32 code, void* item);
// 0x41f860 (Game +4 vtable slot 0; percent, text): the loading progress.
template <class X>
void PUX_THISCALL loading_progress_0x41f860(void* self, float percent, const char* text);

}  // namespace pux::pue2::game
