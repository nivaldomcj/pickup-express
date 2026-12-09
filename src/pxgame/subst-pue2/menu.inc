// PUE2's substitutes of this area: PT-BR's src/pxgame/subst/menu.inc
// by tools/re/pue1_subst.py --release pue2, with PUE2's addresses and only the
// functions ported for PUE2; 46 of PT-BR's 47.
// The menus and the frontend screens (src/game/menu.h, menu.cpp, frontend.h,
// frontend.cpp): the substitutes, with the originals' conventions (thiscall;
// the x87 values in long double). 0x428c00 (the cursor cleared) is
// substituted in pxgame.cpp (modes.h).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/menu.h"
#include "game/frontend.h"
namespace {

using X87 = long double;

// ---- Menu / MenuItem ----
void* PUX_THISCALL s_0x4288a0(void* m, GtDevice* d, void* snd, const char* n) { return menu_ctor_0x4288a0<X87>(m, d, snd, n); }
void* PUX_THISCALL s_0x4289d0(void* m, u32 f) { return menu_delete_0x4289d0(m, f); }
void PUX_THISCALL s_0x428a40(void* m, float x, float y, float w, float a) { menu_draw_0x428a40<X87>(m, x, y, w, a); }
void PUX_THISCALL s_0x428c10(void* m) { menu_activate_0x428c10(m); }
void PUX_THISCALL s_0x428c20(void* m, void* ev) { menu_key_0x428c20<X87>(m, ev); }
void PUX_THISCALL s_0x428fb0(void* m) { menu_up_0x428fb0(m); }
void PUX_THISCALL s_0x429030(void* m) { menu_down_0x429030(m); }
void PUX_THISCALL s_0x4290b0(void* m) { menu_right_0x4290b0(m); }
// (the bools are tested in their low byte)
void* PUX_THISCALL s_0x4290e0(void* m, void* it, u32 any) { return menu_prev_0x4290e0(m, it, u8(any) != 0); }
void* PUX_THISCALL s_0x429130(void* m, void* it, u32 any) { return menu_next_0x429130(m, it, u8(any) != 0); }
void* PUX_THISCALL s_0x429170(void* it, void* p, const char* t) { return menuitem_ctor_0x429170(it, p, t); }
void* PUX_THISCALL s_0x429550(void* it, u32 f) { return menuitem_delete_0x429550(it, f); }
void PUX_THISCALL s_0x429220(void* it) { menuitem_dtor_0x429220(it); }
bool PUX_THISCALL s_0x4292b0(void* it) { return menuitem_selected_0x4292b0(it); }
void PUX_THISCALL s_0x4292d0(void* it, const char* t) { menuitem_set_text_0x4292d0(it, t); }
X87 PUX_THISCALL s_0x429310(void* it) { return menuitem_width_0x429310<X87>(it); }
X87 PUX_THISCALL s_0x429330(void* it) { return menuitem_height_0x429330<X87>(it); }
void PUX_THISCALL s_0x429360(void* it, void* t, u32 a, u32 d) { menuitem_set_target_0x429360(it, t, a, d); }
void* PUX_THISCALL s_0x429390(void* it, const char* n, u32 deep) { return menuitem_find_0x429390(it, n, u8(deep) != 0); }
void PUX_THISCALL s_0x429580(void* it) { menuitem_draw_0x429580(it); }
void* PUX_THISCALL s_0x429400(void* it, void* p, const char* t, u32 c) { return menutext_ctor_0x429400<X87>(it, p, t, c); }
void PUX_THISCALL s_0x4294e0(void* it) { menutext_draw_0x4294e0(it); }
void* PUX_THISCALL s_0x429530(void* it, void* p, const char* t) { return menusub_ctor_0x429530(it, p, t); }
void* PUX_THISCALL s_0x429570(void* it) { return menuitem_first_0x429570(it); }
void* PUX_THISCALL s_0x4295e0(void* it, void* p, const char* t) { return menuback_ctor_0x4295e0(it, p, t); }
void* PUX_THISCALL s_0x429380(void* it) { return menuitem_parent_0x429380(it); }
void* PUX_THISCALL s_0x429600(void* it, void* p, const char* t, const char* v) { return menuvalue_ctor_0x429600(it, p, t, v); }
void* PUX_THISCALL s_0x429640(void* it, u32 f) { return menuvalue_delete_0x429640(it, f); }
void PUX_THISCALL s_0x429680(void* it) { menuvalue_draw_0x429680(it); }
void* PUX_THISCALL s_0x428740(void* s, Game* g, u32 a) { return server_ctor_0x428740(s, g, a); }
void PUX_THISCALL s_0x4287e0(void* s) { server_dtor_0x4287e0(s); }
void PUX_THISCALL s_0x41f860(void* self, float p, const char* t) { loading_progress_0x41f860<X87>(self, p, t); }
// BUILD-WRAPPERS
void PUX_THISCALL s_0x4245c0(Game* g) { menus_build_0x4245c0(g); }
void PUX_THISCALL s_0x426830(Game* g) { menu_graphics_0x426830(g); }
void PUX_THISCALL s_0x426f80(Game* g) { general_sounds_0x426f80(g); }
// HANDLER-WRAPPERS
void PUX_THISCALL s_0x41f9d0(Game* g, u32 code, void* it) { menu_action_0x41f9d0<X87>(g, code, it); }
// FRONTEND-WRAPPERS
// ---- the frontend screens (frontend.h) ----
void PUX_THISCALL s_0x427180(Game* g) { frontend_header_0x427180<X87>(g); }
void PUX_THISCALL s_0x427260(Game* g) { frontend_players_0x427260<X87>(g); }
void PUX_THISCALL s_0x4275e0(Game* g) { frontend_time_limit_0x4275e0<X87>(g); }
void PUX_THISCALL s_0x427720(Game* g) { frontend_name_entry_0x427720<X87>(g); }
void PUX_THISCALL s_0x427880(Game* g) { frontend_character_panel_0x427880<X87>(g); }
void PUX_THISCALL s_0x4279b0(Game* g) { frontend_vehicle_panel_0x4279b0<X87>(g); }
void PUX_THISCALL s_0x4281c0(Game* g) { frontend_town_panel_0x4281c0<X87>(g); }
void PUX_THISCALL s_0x428550(Game* g) { frontend_times_0x428550<X87>(g); }
void PUX_THISCALL s_0x416850(Game* g) { frontend_render_state1_0x416850<X87>(g); }
void PUX_THISCALL s_0x417410(Game* g) { frontend_render_state2_0x417410<X87>(g); }

const Entry kTable_menu[] = {
    {0x4288a0, reinterpret_cast<void*>(&s_0x4288a0), "Menu constructor"},
    {0x4289d0, reinterpret_cast<void*>(&s_0x4289d0), "Menu delete"},
    {0x428a40, reinterpret_cast<void*>(&s_0x428a40), "Menu draw"},
    {0x428c10, reinterpret_cast<void*>(&s_0x428c10), "Menu activate"},
    {0x428c20, reinterpret_cast<void*>(&s_0x428c20), "Menu input event"},
    {0x428fb0, reinterpret_cast<void*>(&s_0x428fb0), "Menu up"},
    {0x429030, reinterpret_cast<void*>(&s_0x429030), "Menu down"},
    {0x4290b0, reinterpret_cast<void*>(&s_0x4290b0), "Menu right"},
    {0x4290e0, reinterpret_cast<void*>(&s_0x4290e0), "Menu previous item"},
    {0x429130, reinterpret_cast<void*>(&s_0x429130), "Menu next item"},
    {0x429170, reinterpret_cast<void*>(&s_0x429170), "MenuItem constructor"},
    {0x429550, reinterpret_cast<void*>(&s_0x429550), "MenuItem delete"},
    {0x429220, reinterpret_cast<void*>(&s_0x429220), "MenuItem destructor"},
    {0x4292b0, reinterpret_cast<void*>(&s_0x4292b0), "MenuItem selected"},
    {0x4292d0, reinterpret_cast<void*>(&s_0x4292d0), "MenuItem set text"},
    {0x429310, reinterpret_cast<void*>(&s_0x429310), "MenuItem width"},
    {0x429330, reinterpret_cast<void*>(&s_0x429330), "MenuItem height"},
    {0x429360, reinterpret_cast<void*>(&s_0x429360), "MenuItem set target"},
    {0x429390, reinterpret_cast<void*>(&s_0x429390), "MenuItem find"},
    {0x429580, reinterpret_cast<void*>(&s_0x429580), "MenuItem draw"},
    {0x429400, reinterpret_cast<void*>(&s_0x429400), "MenuText constructor"},
    {0x4294e0, reinterpret_cast<void*>(&s_0x4294e0), "MenuText draw"},
    {0x429530, reinterpret_cast<void*>(&s_0x429530), "MenuSub constructor"},
    {0x429570, reinterpret_cast<void*>(&s_0x429570), "MenuSub enter"},
    {0x4295e0, reinterpret_cast<void*>(&s_0x4295e0), "MenuBack constructor"},
    {0x429380, reinterpret_cast<void*>(&s_0x429380), "MenuItem parent"},
    {0x429600, reinterpret_cast<void*>(&s_0x429600), "MenuValueItem constructor"},
    {0x429640, reinterpret_cast<void*>(&s_0x429640), "MenuValueItem delete"},
    {0x429680, reinterpret_cast<void*>(&s_0x429680), "MenuValueItem draw"},
    {0x428740, reinterpret_cast<void*>(&s_0x428740), "server entry constructor"},
    {0x4287e0, reinterpret_cast<void*>(&s_0x4287e0), "server entry destructor"},
    {0x41f860, reinterpret_cast<void*>(&s_0x41f860), "loading progress"},
    // BUILD-ENTRIES
    {0x4245c0, reinterpret_cast<void*>(&s_0x4245c0), "build the menus"},
    {0x426830, reinterpret_cast<void*>(&s_0x426830), "load the menu graphics"},
    {0x426f80, reinterpret_cast<void*>(&s_0x426f80), "load the general sounds"},
    // HANDLER-ENTRIES
    {0x41f9d0, reinterpret_cast<void*>(&s_0x41f9d0), "menu action handler"},
    // FRONTEND-ENTRIES
    {0x427180, reinterpret_cast<void*>(&s_0x427180), "frontend header strip"},
    {0x427260, reinterpret_cast<void*>(&s_0x427260), "frontend players"},
    {0x4275e0, reinterpret_cast<void*>(&s_0x4275e0), "frontend time limit"},
    {0x427720, reinterpret_cast<void*>(&s_0x427720), "frontend name entry"},
    {0x427880, reinterpret_cast<void*>(&s_0x427880), "frontend character panel"},
    {0x4279b0, reinterpret_cast<void*>(&s_0x4279b0), "frontend vehicle panel"},
    {0x4281c0, reinterpret_cast<void*>(&s_0x4281c0), "frontend town panel"},
    {0x428550, reinterpret_cast<void*>(&s_0x428550), "frontend times"},
    {0x416850, reinterpret_cast<void*>(&s_0x416850), "render state 1 (menus)"},
    {0x417410, reinterpret_cast<void*>(&s_0x417410), "render state 2 (screens)"},
};
