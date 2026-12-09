// PUE2's substitutes of this area: PT-BR's src/pxgame/subst/startup.inc
// by tools/re/pue1_subst.py --release pue2, with PUE2's addresses and only the
// functions ported for PUE2; 40 of PT-BR's 40.
// Substitutes for the settings object (src/game/settings.h) and the game's
// start-up, window and shutdown (src/game/startup.h). WinMain (0x42b7c0) and
// the CRT entry are not substituted: the substitution is installed at the
// entry point, so it starts with the Game's constructor. Included inside
// pxgame.cpp's anonymous namespace: the headers are included outside it.
}  // namespace
#include "game/settings.h"
#include "game/startup.h"
namespace {

// ---- settings 0x40e2b0-0x40f230 ----
void* PUX_THISCALL s_0x40e2b0(void* c, Game* g, const char* path) { return config_ctor_0x40e2b0(c, g, path); }
void PUX_THISCALL s_0x40e320(void* c) { config_dtor_0x40e320(c); }
void PUX_THISCALL s_0x40e340(void* c) { config_clear_0x40e340(c); }
u8 PUX_THISCALL s_0x40e410(void* c) { return config_load_0x40e410(c) ? 1 : 0; }
u8 PUX_THISCALL s_0x40e7f0(void* c) { return config_save_0x40e7f0(c) ? 1 : 0; }
void* PUX_THISCALL s_0x40ec80(void* c, const char* name, u32 n) { return config_record_0x40ec80(c, name, n); }
const char* PUX_THISCALL s_0x40ed00(void* c) { return config_name_0x40ed00(c); }
void* PUX_THISCALL s_0x40ed10(void* c) { return config_vehicle_type_0x40ed10(c); }
void* PUX_THISCALL s_0x40ed50(void* c) { return config_character_0x40ed50(c); }
const char* PUX_THISCALL s_0x40ed90(void* c) { return config_c_0x40ed90(c); }
const char* PUX_THISCALL s_0x40ee40(void* c) { return config_name2_0x40ee40(c); }
void* PUX_THISCALL s_0x40ee60(void* c) { return config_vehicle_type2_0x40ee60(c); }
void* PUX_THISCALL s_0x40eeb0(void* c) { return config_character2_0x40eeb0(c); }
void PUX_THISCALL s_0x40ef00(void* c, const char* s) { config_set_name_0x40ef00(c, s); }
void PUX_THISCALL s_0x40ef40(void* c, void* v) { config_set_vehicle_type_0x40ef40(c, v); }
void PUX_THISCALL s_0x40ef80(void* c, void* v) { config_set_character_0x40ef80(c, v); }
void PUX_THISCALL s_0x40efc0(void* c, const char* s) { config_set_c_0x40efc0(c, s); }
void PUX_THISCALL s_0x40f000(void* c, u32 v) { config_set_b10_0x40f000(c, u8(v)); }  // the argument's low byte
void PUX_THISCALL s_0x40f010(void* c, u32 v) { config_set_w18_0x40f010(c, v); }
void PUX_THISCALL s_0x40f020(void* c, const char* s) { config_set_name2_0x40f020(c, s); }
void PUX_THISCALL s_0x40f060(void* c, void* v) { config_set_vehicle_type2_0x40f060(c, v); }
void PUX_THISCALL s_0x40f0a0(void* c, void* v) { config_set_character2_0x40f0a0(c, v); }
// cdecl (settings, format, ...)
void PUX_CDECL s_0x40f0e0(void* c, const char* fmt, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    config_lock_0x40f0e0(c, fmt, ap);
    __builtin_va_end(ap);
}
void PUX_CDECL s_0x40f190(void* c, const char* fmt, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    config_unlock_0x40f190(c, fmt, ap);
    __builtin_va_end(ap);
}
void* PUX_THISCALL s_0x40f230(void* r, void* c, const char* name, u32 n) { return record_ctor_0x40f230(r, c, name, n); }
void* PUX_THISCALL s_0x40f4f0(void* r, void* p) { return record_add_points_0x40f4f0(r, p); }
void* PUX_THISCALL s_0x40f5c0(void* r, void* p) { return record_add_time_0x40f5c0(r, p); }
// ---- characters 0x40e0e0-0x40e5ad ----
void* PUX_THISCALL s_0x40e0e0(void* o, Game* g, const char* name) { return character_ctor_0x40e0e0(o, g, name); }
void PUX_THISCALL s_0x40e170(void* o) { character_dtor_0x40e170(o); }
u8 PUX_THISCALL s_0x40e210(void* o) { return character_load_0x40e210(o) ? 1 : 0; }

// ---- the game object, window and text entries ----
Game* PUX_THISCALL s_0x411930(Game* g, void* inst, void* wnd, const char* cmd) { return game_ctor_0x411930(g, inst, wnd, cmd); }
void PUX_THISCALL s_0x412120(Game* g) { game_dtor_0x412120(g); }
u8 PUX_THISCALL s_0x412160(Game* g) { return game_init_0x412160(g) ? 1 : 0; }
void PUX_THISCALL s_0x412ea0(Game* g) { game_shutdown_0x412ea0(g); }
void PUX_THISCALL s_0x413a30(Game* g, void* wnd, u32 msg, u32 wp, u32 lp) { game_window_message_0x413a30(g, wnd, msg, wp, lp); }
void PUX_THISCALL s_0x423c00(Game* g, u32 ch) { game_name_entry_0x423c00(g, ch); }
void PUX_THISCALL s_0x423d00(Game* g, u32 ch) { game_chat_entry_0x423d00(g, ch); }
u8 PUX_THISCALL s_0x414130(Game*) { return message_pump_0x414130() ? 1 : 0; }  // (this is not read)

#define STARTUP(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_startup[] = {
    STARTUP(0x40e2b0, "settings: constructor"),
    STARTUP(0x40e320, "settings: destructor"),
    STARTUP(0x40e340, "settings: clear"),
    STARTUP(0x40e410, "settings: load PickupExpress.cfg"),
    STARTUP(0x40e7f0, "settings: save PickupExpress.cfg"),
    STARTUP(0x40ec80, "settings: find or add a record"),
    STARTUP(0x40ed00, "settings: name"),
    STARTUP(0x40ed10, "settings: vehicle type"),
    STARTUP(0x40ed50, "settings: character"),
    STARTUP(0x40ed90, "settings: +0xc"),
    STARTUP(0x40ee40, "settings: second name"),
    STARTUP(0x40ee60, "settings: second vehicle type"),
    STARTUP(0x40eeb0, "settings: second character"),
    STARTUP(0x40ef00, "settings: set name"),
    STARTUP(0x40ef40, "settings: set vehicle type"),
    STARTUP(0x40ef80, "settings: set character"),
    STARTUP(0x40efc0, "settings: set +0xc"),
    STARTUP(0x40f000, "settings: set +0x10"),
    STARTUP(0x40f010, "settings: set +0x18"),
    STARTUP(0x40f020, "settings: set second name"),
    STARTUP(0x40f060, "settings: set second vehicle type"),
    STARTUP(0x40f0a0, "settings: set second character"),
    STARTUP(0x40f0e0, "settings: lock an item"),
    STARTUP(0x40f190, "settings: unlock an item"),
    STARTUP(0x40f230, "record: constructor"),
    STARTUP(0x40f4f0, "record: enter a result by points"),
    STARTUP(0x40f5c0, "record: enter a result by time"),
    STARTUP(0x40e0e0, "character: constructor"),
    STARTUP(0x40e170, "character: destructor body"),
    STARTUP(0x40e210, "character: load the portraits"),
    STARTUP(0x411930, "game: constructor"),
    STARTUP(0x412120, "game: destructor"),
    STARTUP(0x412160, "game: init"),
    STARTUP(0x412ea0, "game: shutdown"),
    STARTUP(0x413a30, "game: window messages, passwords"),
    STARTUP(0x423c00, "game: name entry"),
    STARTUP(0x423d00, "game: server address entry"),
    STARTUP(0x414130, "message pump"),
    {0x42b700, reinterpret_cast<void*>(&dialog_proc_0x42b700), "renderer dialog procedure"},
    {0x42b770, reinterpret_cast<void*>(&window_proc_0x42b770), "window procedure"},
};
#undef STARTUP
