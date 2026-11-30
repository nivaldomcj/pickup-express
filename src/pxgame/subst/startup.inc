// Substitutes for the settings object (src/game/settings.h) and the game's
// start-up, window and shutdown (src/game/startup.h). WinMain (0x42c940) and
// the CRT entry are not substituted: the substitution is installed at the
// entry point, so it starts with the Game's constructor. Included inside
// pxgame.cpp's anonymous namespace: the headers are included outside it.
}  // namespace
#include "game/settings.h"
#include "game/startup.h"
namespace {

// ---- settings 0x40e5b0-0x40f520 ----
void* PUX_THISCALL s_0x40e5b0(void* c, Game* g, const char* path) { return config_ctor_0x40e5b0(c, g, path); }
void PUX_THISCALL s_0x40e620(void* c) { config_dtor_0x40e620(c); }
void PUX_THISCALL s_0x40e640(void* c) { config_clear_0x40e640(c); }
u8 PUX_THISCALL s_0x40e710(void* c) { return config_load_0x40e710(c) ? 1 : 0; }
u8 PUX_THISCALL s_0x40eae0(void* c) { return config_save_0x40eae0(c) ? 1 : 0; }
void* PUX_THISCALL s_0x40ef70(void* c, const char* name, u32 n) { return config_record_0x40ef70(c, name, n); }
const char* PUX_THISCALL s_0x40eff0(void* c) { return config_name_0x40eff0(c); }
void* PUX_THISCALL s_0x40f000(void* c) { return config_vehicle_type_0x40f000(c); }
void* PUX_THISCALL s_0x40f040(void* c) { return config_character_0x40f040(c); }
const char* PUX_THISCALL s_0x40f080(void* c) { return config_c_0x40f080(c); }
const char* PUX_THISCALL s_0x40f090(void* c) { return config_name2_0x40f090(c); }
void* PUX_THISCALL s_0x40f0b0(void* c) { return config_vehicle_type2_0x40f0b0(c); }
void* PUX_THISCALL s_0x40f100(void* c) { return config_character2_0x40f100(c); }
void PUX_THISCALL s_0x40f150(void* c, const char* s) { config_set_name_0x40f150(c, s); }
void PUX_THISCALL s_0x40f190(void* c, void* v) { config_set_vehicle_type_0x40f190(c, v); }
void PUX_THISCALL s_0x40f1d0(void* c, void* v) { config_set_character_0x40f1d0(c, v); }
void PUX_THISCALL s_0x40f210(void* c, const char* s) { config_set_c_0x40f210(c, s); }
void PUX_THISCALL s_0x40f250(void* c, u32 v) { config_set_b10_0x40f250(c, u8(v)); }  // the argument's low byte
void PUX_THISCALL s_0x40f260(void* c, u32 v) { config_set_w18_0x40f260(c, v); }
void PUX_THISCALL s_0x40f270(void* c, const char* s) { config_set_name2_0x40f270(c, s); }
void PUX_THISCALL s_0x40f2b0(void* c, void* v) { config_set_vehicle_type2_0x40f2b0(c, v); }
void PUX_THISCALL s_0x40f2f0(void* c, void* v) { config_set_character2_0x40f2f0(c, v); }
// cdecl (settings, format, ...)
void PUX_CDECL s_0x40f3d0(void* c, const char* fmt, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    config_lock_0x40f3d0(c, fmt, ap);
    __builtin_va_end(ap);
}
void PUX_CDECL s_0x40f480(void* c, const char* fmt, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    config_unlock_0x40f480(c, fmt, ap);
    __builtin_va_end(ap);
}
void* PUX_THISCALL s_0x40f520(void* r, void* c, const char* name, u32 n) { return record_ctor_0x40f520(r, c, name, n); }
void* PUX_THISCALL s_0x40f7e0(void* r, void* p) { return record_add_points_0x40f7e0(r, p); }
void* PUX_THISCALL s_0x40f8b0(void* r, void* p) { return record_add_time_0x40f8b0(r, p); }
// ---- characters 0x40e3e0-0x40e5ad ----
void* PUX_THISCALL s_0x40e3e0(void* o, Game* g, const char* name) { return character_ctor_0x40e3e0(o, g, name); }
void PUX_THISCALL s_0x40e470(void* o) { character_dtor_0x40e470(o); }
u8 PUX_THISCALL s_0x40e510(void* o) { return character_load_0x40e510(o) ? 1 : 0; }

// ---- the game object, window and text entries ----
Game* PUX_THISCALL s_0x411c40(Game* g, void* inst, void* wnd, const char* cmd) { return game_ctor_0x411c40(g, inst, wnd, cmd); }
void PUX_THISCALL s_0x412450(Game* g) { game_dtor_0x412450(g); }
u8 PUX_THISCALL s_0x412490(Game* g) { return game_init_0x412490(g) ? 1 : 0; }
void PUX_THISCALL s_0x4134a0(Game* g) { game_shutdown_0x4134a0(g); }
void PUX_THISCALL s_0x414090(Game* g, void* wnd, u32 msg, u32 wp, u32 lp) { game_window_message_0x414090(g, wnd, msg, wp, lp); }
void PUX_THISCALL s_0x424840(Game* g, u32 ch) { game_name_entry_0x424840(g, ch); }
void PUX_THISCALL s_0x424940(Game* g, u32 ch) { game_address_entry_0x424940(g, ch); }
u8 PUX_THISCALL s_0x4148f0(Game*) { return message_pump_0x4148f0() ? 1 : 0; }  // (this is not read)

#define STARTUP(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_startup[] = {
    STARTUP(0x40e5b0, "settings: constructor"),
    STARTUP(0x40e620, "settings: destructor"),
    STARTUP(0x40e640, "settings: clear"),
    STARTUP(0x40e710, "settings: load PickupExpress.cfg"),
    STARTUP(0x40eae0, "settings: save PickupExpress.cfg"),
    STARTUP(0x40ef70, "settings: find or add a record"),
    STARTUP(0x40eff0, "settings: name"),
    STARTUP(0x40f000, "settings: vehicle type"),
    STARTUP(0x40f040, "settings: character"),
    STARTUP(0x40f080, "settings: +0xc"),
    STARTUP(0x40f090, "settings: second name"),
    STARTUP(0x40f0b0, "settings: second vehicle type"),
    STARTUP(0x40f100, "settings: second character"),
    STARTUP(0x40f150, "settings: set name"),
    STARTUP(0x40f190, "settings: set vehicle type"),
    STARTUP(0x40f1d0, "settings: set character"),
    STARTUP(0x40f210, "settings: set +0xc"),
    STARTUP(0x40f250, "settings: set +0x10"),
    STARTUP(0x40f260, "settings: set +0x18"),
    STARTUP(0x40f270, "settings: set second name"),
    STARTUP(0x40f2b0, "settings: set second vehicle type"),
    STARTUP(0x40f2f0, "settings: set second character"),
    STARTUP(0x40f3d0, "settings: lock an item"),
    STARTUP(0x40f480, "settings: unlock an item"),
    STARTUP(0x40f520, "record: constructor"),
    STARTUP(0x40f7e0, "record: enter a result by points"),
    STARTUP(0x40f8b0, "record: enter a result by time"),
    STARTUP(0x40e3e0, "character: constructor"),
    STARTUP(0x40e470, "character: destructor body"),
    STARTUP(0x40e510, "character: load the portraits"),
    STARTUP(0x411c40, "game: constructor"),
    STARTUP(0x412450, "game: destructor"),
    STARTUP(0x412490, "game: init"),
    STARTUP(0x4134a0, "game: shutdown"),
    STARTUP(0x414090, "game: window messages, passwords"),
    STARTUP(0x424840, "game: name entry"),
    STARTUP(0x424940, "game: server address entry"),
    STARTUP(0x4148f0, "message pump"),
    {0x42c870, reinterpret_cast<void*>(&dialog_proc_0x42c870), "renderer dialog procedure"},
    {0x42c8f0, reinterpret_cast<void*>(&window_proc_0x42c8f0), "window procedure"},
};
#undef STARTUP
