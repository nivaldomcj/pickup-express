// The menus and the frontend screens (src/game/menu.h, menu.cpp, frontend.h,
// frontend.cpp): the substitutes, with the originals' conventions (thiscall;
// the x87 values in long double). 0x429c00 (the cursor cleared) is
// substituted in pxgame.cpp (modes.h).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/menu.h"
#include "game/frontend.h"
namespace {

using X87 = long double;

// ---- Menu / MenuItem ----
void* PUX_THISCALL s_0x4298b0(void* m, GtDevice* d, void* snd, const char* n) { return menu_ctor_0x4298b0<X87>(m, d, snd, n); }
void* PUX_THISCALL s_0x4299d0(void* m, u32 f) { return menu_delete_0x4299d0(m, f); }
void PUX_THISCALL s_0x429a40(void* m, float x, float y, float w, float a) { menu_draw_0x429a40<X87>(m, x, y, w, a); }
void PUX_THISCALL s_0x429c10(void* m) { menu_activate_0x429c10(m); }
void PUX_THISCALL s_0x429c20(void* m, void* ev) { menu_key_0x429c20<X87>(m, ev); }
void PUX_THISCALL s_0x429fb0(void* m) { menu_up_0x429fb0(m); }
void PUX_THISCALL s_0x42a030(void* m) { menu_down_0x42a030(m); }
void PUX_THISCALL s_0x42a0b0(void* m) { menu_right_0x42a0b0(m); }
// (the bools are tested in their low byte)
void* PUX_THISCALL s_0x42a0e0(void* m, void* it, u32 any) { return menu_prev_0x42a0e0(m, it, u8(any) != 0); }
void* PUX_THISCALL s_0x42a130(void* m, void* it, u32 any) { return menu_next_0x42a130(m, it, u8(any) != 0); }
void* PUX_THISCALL s_0x42a170(void* it, void* p, const char* t) { return menuitem_ctor_0x42a170(it, p, t); }
void* PUX_THISCALL s_0x42a220(void* it, u32 f) { return menuitem_delete_0x42a220(it, f); }
void PUX_THISCALL s_0x42a240(void* it) { menuitem_dtor_0x42a240(it); }
bool PUX_THISCALL s_0x42a2d0(void* it) { return menuitem_selected_0x42a2d0(it); }
void PUX_THISCALL s_0x42a2f0(void* it, const char* t) { menuitem_set_text_0x42a2f0(it, t); }
X87 PUX_THISCALL s_0x42a330(void* it) { return menuitem_width_0x42a330<X87>(it); }
X87 PUX_THISCALL s_0x42a350(void* it) { return menuitem_height_0x42a350<X87>(it); }
void PUX_THISCALL s_0x42a380(void* it, void* t, u32 a, u32 d) { menuitem_set_target_0x42a380(it, t, a, d); }
void* PUX_THISCALL s_0x42a3a0(void* it, const char* n, u32 deep) { return menuitem_find_0x42a3a0(it, n, u8(deep) != 0); }
void PUX_THISCALL s_0x42a410(void* it) { menuitem_draw_0x42a410(it); }
void* PUX_THISCALL s_0x42a470(void* it, void* p, const char* t, u32 c) { return menutext_ctor_0x42a470<X87>(it, p, t, c); }
void PUX_THISCALL s_0x42a4e0(void* it) { menutext_draw_0x42a4e0(it); }
void* PUX_THISCALL s_0x42a530(void* it, void* p, const char* t) { return menusub_ctor_0x42a530(it, p, t); }
void* PUX_THISCALL s_0x42a550(void* it) { return menuitem_first_0x42a550(it); }
void* PUX_THISCALL s_0x42a560(void* it, void* p, const char* t) { return menuback_ctor_0x42a560(it, p, t); }
void* PUX_THISCALL s_0x42a580(void* it) { return menuitem_parent_0x42a580(it); }
void* PUX_THISCALL s_0x42a590(void* it, void* p, const char* t, const char* v) { return menuvalue_ctor_0x42a590(it, p, t, v); }
void* PUX_THISCALL s_0x42a5d0(void* it, u32 f) { return menuvalue_delete_0x42a5d0(it, f); }
void PUX_THISCALL s_0x42a610(void* it) { menuvalue_draw_0x42a610(it); }
void* PUX_THISCALL s_0x429750(void* s, Game* g, u32 a) { return server_ctor_0x429750(s, g, a); }
void PUX_THISCALL s_0x4297f0(void* s) { server_dtor_0x4297f0(s); }
void PUX_THISCALL s_0x420340(void* self, float p, const char* t) { loading_progress_0x420340<X87>(self, p, t); }
// BUILD-WRAPPERS
void PUX_THISCALL s_0x425330(Game* g) { menus_build_0x425330(g); }
void PUX_THISCALL s_0x427640(Game* g) { menu_graphics_0x427640(g); }
void PUX_THISCALL s_0x427da0(Game* g) { general_sounds_0x427da0(g); }
// HANDLER-WRAPPERS
void PUX_THISCALL s_0x4204b0(Game* g, u32 code, void* it) { menu_action_0x4204b0<X87>(g, code, it); }
// FRONTEND-WRAPPERS
// ---- the frontend screens (frontend.h) ----
void PUX_THISCALL s_0x427fa0(Game* g) { frontend_header_0x427fa0<X87>(g); }
void PUX_THISCALL s_0x428080(Game* g) { frontend_players_0x428080<X87>(g); }
void PUX_THISCALL s_0x428400(Game* g) { frontend_time_limit_0x428400<X87>(g); }
void PUX_THISCALL s_0x428540(Game* g) { frontend_name_entry_0x428540<X87>(g); }
void PUX_THISCALL s_0x4286a0(Game* g) { frontend_character_panel_0x4286a0<X87>(g); }
void PUX_THISCALL s_0x4287d0(Game* g) { frontend_sponsor_panel_0x4287d0<X87>(g); }
void PUX_THISCALL s_0x4289c0(Game* g) { frontend_vehicle_panel_0x4289c0<X87>(g); }
void PUX_THISCALL s_0x4291d0(Game* g) { frontend_town_panel_0x4291d0<X87>(g); }
void PUX_THISCALL s_0x429560(Game* g) { frontend_times_0x429560<X87>(g); }
void PUX_THISCALL s_0x417060(Game* g) { frontend_render_state1_0x417060<X87>(g); }
void PUX_THISCALL s_0x417be0(Game* g) { frontend_render_state2_0x417be0<X87>(g); }

const Entry kTable_menu[] = {
    {0x4298b0, reinterpret_cast<void*>(&s_0x4298b0), "Menu constructor"},
    {0x4299d0, reinterpret_cast<void*>(&s_0x4299d0), "Menu delete"},
    {0x429a40, reinterpret_cast<void*>(&s_0x429a40), "Menu draw"},
    {0x429c10, reinterpret_cast<void*>(&s_0x429c10), "Menu activate"},
    {0x429c20, reinterpret_cast<void*>(&s_0x429c20), "Menu input event"},
    {0x429fb0, reinterpret_cast<void*>(&s_0x429fb0), "Menu up"},
    {0x42a030, reinterpret_cast<void*>(&s_0x42a030), "Menu down"},
    {0x42a0b0, reinterpret_cast<void*>(&s_0x42a0b0), "Menu right"},
    {0x42a0e0, reinterpret_cast<void*>(&s_0x42a0e0), "Menu previous item"},
    {0x42a130, reinterpret_cast<void*>(&s_0x42a130), "Menu next item"},
    {0x42a170, reinterpret_cast<void*>(&s_0x42a170), "MenuItem constructor"},
    {0x42a220, reinterpret_cast<void*>(&s_0x42a220), "MenuItem delete"},
    {0x42a240, reinterpret_cast<void*>(&s_0x42a240), "MenuItem destructor"},
    {0x42a2d0, reinterpret_cast<void*>(&s_0x42a2d0), "MenuItem selected"},
    {0x42a2f0, reinterpret_cast<void*>(&s_0x42a2f0), "MenuItem set text"},
    {0x42a330, reinterpret_cast<void*>(&s_0x42a330), "MenuItem width"},
    {0x42a350, reinterpret_cast<void*>(&s_0x42a350), "MenuItem height"},
    {0x42a380, reinterpret_cast<void*>(&s_0x42a380), "MenuItem set target"},
    {0x42a3a0, reinterpret_cast<void*>(&s_0x42a3a0), "MenuItem find"},
    {0x42a410, reinterpret_cast<void*>(&s_0x42a410), "MenuItem draw"},
    {0x42a470, reinterpret_cast<void*>(&s_0x42a470), "MenuText constructor"},
    {0x42a4e0, reinterpret_cast<void*>(&s_0x42a4e0), "MenuText draw"},
    {0x42a530, reinterpret_cast<void*>(&s_0x42a530), "MenuSub constructor"},
    {0x42a550, reinterpret_cast<void*>(&s_0x42a550), "MenuSub enter"},
    {0x42a560, reinterpret_cast<void*>(&s_0x42a560), "MenuBack constructor"},
    {0x42a580, reinterpret_cast<void*>(&s_0x42a580), "MenuItem parent"},
    {0x42a590, reinterpret_cast<void*>(&s_0x42a590), "MenuValueItem constructor"},
    {0x42a5d0, reinterpret_cast<void*>(&s_0x42a5d0), "MenuValueItem delete"},
    {0x42a610, reinterpret_cast<void*>(&s_0x42a610), "MenuValueItem draw"},
    {0x429750, reinterpret_cast<void*>(&s_0x429750), "server entry constructor"},
    {0x4297f0, reinterpret_cast<void*>(&s_0x4297f0), "server entry destructor"},
    {0x420340, reinterpret_cast<void*>(&s_0x420340), "loading progress"},
    // BUILD-ENTRIES
    {0x425330, reinterpret_cast<void*>(&s_0x425330), "build the menus"},
    {0x427640, reinterpret_cast<void*>(&s_0x427640), "load the menu graphics"},
    {0x427da0, reinterpret_cast<void*>(&s_0x427da0), "load the general sounds"},
    // HANDLER-ENTRIES
    {0x4204b0, reinterpret_cast<void*>(&s_0x4204b0), "menu action handler"},
    // FRONTEND-ENTRIES
    {0x427fa0, reinterpret_cast<void*>(&s_0x427fa0), "frontend header strip"},
    {0x428080, reinterpret_cast<void*>(&s_0x428080), "frontend players"},
    {0x428400, reinterpret_cast<void*>(&s_0x428400), "frontend time limit"},
    {0x428540, reinterpret_cast<void*>(&s_0x428540), "frontend name entry"},
    {0x4286a0, reinterpret_cast<void*>(&s_0x4286a0), "frontend character panel"},
    {0x4287d0, reinterpret_cast<void*>(&s_0x4287d0), "frontend sponsor panel"},
    {0x4289c0, reinterpret_cast<void*>(&s_0x4289c0), "frontend vehicle panel"},
    {0x4291d0, reinterpret_cast<void*>(&s_0x4291d0), "frontend town panel"},
    {0x429560, reinterpret_cast<void*>(&s_0x429560), "frontend times"},
    {0x417060, reinterpret_cast<void*>(&s_0x417060), "render state 1 (menus)"},
    {0x417be0, reinterpret_cast<void*>(&s_0x417be0), "render state 2 (screens)"},
};
