// PUE1's substitutes of this area (ROADMAP 10.4.5): PT-BR's src/pxgame/subst/menu.inc
// by tools/re/pue1_subst.py, with PUE1's addresses and only the functions
// ported for PUE1 (docs/port/pue1.md); 46 of PT-BR's 47.
// The menus and the frontend screens (src/game/menu.h, menu.cpp, frontend.h,
// frontend.cpp): the substitutes, with the originals' conventions (thiscall;
// the x87 values in long double). 0x428e20 (the cursor cleared) is
// substituted in pxgame.cpp (modes.h).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/menu.h"
#include "game/frontend.h"
namespace {

using X87 = long double;

// ---- Menu / MenuItem ----
void* PUX_THISCALL s_0x428ad0(void* m, GtDevice* d, void* snd, const char* n) { return menu_ctor_0x428ad0<X87>(m, d, snd, n); }
void* PUX_THISCALL s_0x428bf0(void* m, u32 f) { return menu_delete_0x428bf0(m, f); }
void PUX_THISCALL s_0x428c60(void* m, float x, float y, float w, float a) { menu_draw_0x428c60<X87>(m, x, y, w, a); }
void PUX_THISCALL s_0x428e30(void* m) { menu_activate_0x428e30(m); }
void PUX_THISCALL s_0x428e40(void* m, void* ev) { menu_key_0x428e40<X87>(m, ev); }
void PUX_THISCALL s_0x4291f0(void* m) { menu_up_0x4291f0(m); }
void PUX_THISCALL s_0x429270(void* m) { menu_down_0x429270(m); }
void PUX_THISCALL s_0x4292f0(void* m) { menu_right_0x4292f0(m); }
// (the bools are tested in their low byte)
void* PUX_THISCALL s_0x429320(void* m, void* it, u32 any) { return menu_prev_0x429320(m, it, u8(any) != 0); }
void* PUX_THISCALL s_0x429370(void* m, void* it, u32 any) { return menu_next_0x429370(m, it, u8(any) != 0); }
void* PUX_THISCALL s_0x4293b0(void* it, void* p, const char* t) { return menuitem_ctor_0x4293b0(it, p, t); }
void* PUX_THISCALL s_0x429460(void* it, u32 f) { return menuitem_delete_0x429460(it, f); }
void PUX_THISCALL s_0x429480(void* it) { menuitem_dtor_0x429480(it); }
bool PUX_THISCALL s_0x429510(void* it) { return menuitem_selected_0x429510(it); }
void PUX_THISCALL s_0x429530(void* it, const char* t) { menuitem_set_text_0x429530(it, t); }
X87 PUX_THISCALL s_0x429570(void* it) { return menuitem_width_0x429570<X87>(it); }
X87 PUX_THISCALL s_0x429590(void* it) { return menuitem_height_0x429590<X87>(it); }
void PUX_THISCALL s_0x4295c0(void* it, void* t, u32 a, u32 d) { menuitem_set_target_0x4295c0(it, t, a, d); }
void* PUX_THISCALL s_0x4295e0(void* it, const char* n, u32 deep) { return menuitem_find_0x4295e0(it, n, u8(deep) != 0); }
void PUX_THISCALL s_0x4297b0(void* it) { menuitem_draw_0x4297b0(it); }
void* PUX_THISCALL s_0x429650(void* it, void* p, const char* t, u32 c) { return menutext_ctor_0x429650<X87>(it, p, t, c); }
void PUX_THISCALL s_0x429730(void* it) { menutext_draw_0x429730(it); }
void* PUX_THISCALL s_0x429780(void* it, void* p, const char* t) { return menusub_ctor_0x429780(it, p, t); }
void* PUX_THISCALL s_0x4297a0(void* it) { return menuitem_first_0x4297a0(it); }
void* PUX_THISCALL s_0x429810(void* it, void* p, const char* t) { return menuback_ctor_0x429810(it, p, t); }
void* PUX_THISCALL s_0x429830(void* it) { return menuitem_parent_0x429830(it); }
void* PUX_THISCALL s_0x429840(void* it, void* p, const char* t, const char* v) { return menuvalue_ctor_0x429840(it, p, t, v); }
void* PUX_THISCALL s_0x429880(void* it, u32 f) { return menuvalue_delete_0x429880(it, f); }
void PUX_THISCALL s_0x4298c0(void* it) { menuvalue_draw_0x4298c0(it); }
void* PUX_THISCALL s_0x428970(void* s, Game* g, u32 a) { return server_ctor_0x428970(s, g, a); }
void PUX_THISCALL s_0x428a10(void* s) { server_dtor_0x428a10(s); }
void PUX_THISCALL s_0x41fea0(void* self, float p, const char* t) { loading_progress_0x41fea0<X87>(self, p, t); }
// BUILD-WRAPPERS
void PUX_THISCALL s_0x424850(Game* g) { menus_build_0x424850(g); }
void PUX_THISCALL s_0x426a00(Game* g) { menu_graphics_0x426a00(g); }
void PUX_THISCALL s_0x4270e0(Game* g) { general_sounds_0x4270e0(g); }
// HANDLER-WRAPPERS
void PUX_THISCALL s_0x420010(Game* g, u32 code, void* it) { menu_action_0x420010<X87>(g, code, it); }
// FRONTEND-WRAPPERS
// ---- the frontend screens (frontend.h) ----
void PUX_THISCALL s_0x4272e0(Game* g) { frontend_header_0x4272e0<X87>(g); }
void PUX_THISCALL s_0x427490(Game* g) { frontend_players_0x427490<X87>(g); }
void PUX_THISCALL s_0x427800(Game* g) { frontend_time_limit_0x427800<X87>(g); }
void PUX_THISCALL s_0x427940(Game* g) { frontend_name_entry_0x427940<X87>(g); }
void PUX_THISCALL s_0x427a90(Game* g) { frontend_character_panel_0x427a90<X87>(g); }
void PUX_THISCALL s_0x427bd0(Game* g) { frontend_vehicle_panel_0x427bd0<X87>(g); }
void PUX_THISCALL s_0x4283e0(Game* g) { frontend_town_panel_0x4283e0<X87>(g); }
void PUX_THISCALL s_0x428780(Game* g) { frontend_times_0x428780<X87>(g); }
void PUX_THISCALL s_0x416cc0(Game* g) { frontend_render_state1_0x416cc0<X87>(g); }
void PUX_THISCALL s_0x417960(Game* g) { frontend_render_state2_0x417960<X87>(g); }

const Entry kTable_menu[] = {
    {0x428ad0, reinterpret_cast<void*>(&s_0x428ad0), "Menu constructor"},
    {0x428bf0, reinterpret_cast<void*>(&s_0x428bf0), "Menu delete"},
    {0x428c60, reinterpret_cast<void*>(&s_0x428c60), "Menu draw"},
    {0x428e30, reinterpret_cast<void*>(&s_0x428e30), "Menu activate"},
    {0x428e40, reinterpret_cast<void*>(&s_0x428e40), "Menu input event"},
    {0x4291f0, reinterpret_cast<void*>(&s_0x4291f0), "Menu up"},
    {0x429270, reinterpret_cast<void*>(&s_0x429270), "Menu down"},
    {0x4292f0, reinterpret_cast<void*>(&s_0x4292f0), "Menu right"},
    {0x429320, reinterpret_cast<void*>(&s_0x429320), "Menu previous item"},
    {0x429370, reinterpret_cast<void*>(&s_0x429370), "Menu next item"},
    {0x4293b0, reinterpret_cast<void*>(&s_0x4293b0), "MenuItem constructor"},
    {0x429460, reinterpret_cast<void*>(&s_0x429460), "MenuItem delete"},
    {0x429480, reinterpret_cast<void*>(&s_0x429480), "MenuItem destructor"},
    {0x429510, reinterpret_cast<void*>(&s_0x429510), "MenuItem selected"},
    {0x429530, reinterpret_cast<void*>(&s_0x429530), "MenuItem set text"},
    {0x429570, reinterpret_cast<void*>(&s_0x429570), "MenuItem width"},
    {0x429590, reinterpret_cast<void*>(&s_0x429590), "MenuItem height"},
    {0x4295c0, reinterpret_cast<void*>(&s_0x4295c0), "MenuItem set target"},
    {0x4295e0, reinterpret_cast<void*>(&s_0x4295e0), "MenuItem find"},
    {0x4297b0, reinterpret_cast<void*>(&s_0x4297b0), "MenuItem draw"},
    {0x429650, reinterpret_cast<void*>(&s_0x429650), "MenuText constructor"},
    {0x429730, reinterpret_cast<void*>(&s_0x429730), "MenuText draw"},
    {0x429780, reinterpret_cast<void*>(&s_0x429780), "MenuSub constructor"},
    {0x4297a0, reinterpret_cast<void*>(&s_0x4297a0), "MenuSub enter"},
    {0x429810, reinterpret_cast<void*>(&s_0x429810), "MenuBack constructor"},
    {0x429830, reinterpret_cast<void*>(&s_0x429830), "MenuItem parent"},
    {0x429840, reinterpret_cast<void*>(&s_0x429840), "MenuValueItem constructor"},
    {0x429880, reinterpret_cast<void*>(&s_0x429880), "MenuValueItem delete"},
    {0x4298c0, reinterpret_cast<void*>(&s_0x4298c0), "MenuValueItem draw"},
    {0x428970, reinterpret_cast<void*>(&s_0x428970), "server entry constructor"},
    {0x428a10, reinterpret_cast<void*>(&s_0x428a10), "server entry destructor"},
    {0x41fea0, reinterpret_cast<void*>(&s_0x41fea0), "loading progress"},
    // BUILD-ENTRIES
    {0x424850, reinterpret_cast<void*>(&s_0x424850), "build the menus"},
    {0x426a00, reinterpret_cast<void*>(&s_0x426a00), "load the menu graphics"},
    {0x4270e0, reinterpret_cast<void*>(&s_0x4270e0), "load the general sounds"},
    // HANDLER-ENTRIES
    {0x420010, reinterpret_cast<void*>(&s_0x420010), "menu action handler"},
    // FRONTEND-ENTRIES
    {0x4272e0, reinterpret_cast<void*>(&s_0x4272e0), "frontend header strip"},
    {0x427490, reinterpret_cast<void*>(&s_0x427490), "frontend players"},
    {0x427800, reinterpret_cast<void*>(&s_0x427800), "frontend time limit"},
    {0x427940, reinterpret_cast<void*>(&s_0x427940), "frontend name entry"},
    {0x427a90, reinterpret_cast<void*>(&s_0x427a90), "frontend character panel"},
    {0x427bd0, reinterpret_cast<void*>(&s_0x427bd0), "frontend vehicle panel"},
    {0x4283e0, reinterpret_cast<void*>(&s_0x4283e0), "frontend town panel"},
    {0x428780, reinterpret_cast<void*>(&s_0x428780), "frontend times"},
    {0x416cc0, reinterpret_cast<void*>(&s_0x416cc0), "render state 1 (menus)"},
    {0x417960, reinterpret_cast<void*>(&s_0x417960), "render state 2 (screens)"},
};
