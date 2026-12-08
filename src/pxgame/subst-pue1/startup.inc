// PUE1's substitutes of this area (ROADMAP 10.4.5): PT-BR's src/pxgame/subst/startup.inc
// by tools/re/pue1_subst.py, with PUE1's addresses and only the functions
// ported for PUE1 (docs/port/pue1.md); 27 of PT-BR's 40.
// Substitutes for the settings object (src/game/settings.h) and the game's
// start-up, window and shutdown (src/game/startup.h). WinMain (0x42ba10) and
// the CRT entry are not substituted: the substitution is installed at the
// entry point, so it starts with the Game's constructor. Included inside
// pxgame.cpp's anonymous namespace: the headers are included outside it.
}  // namespace
#include "game/settings.h"
#include "game/startup.h"
namespace {

// ---- settings 0x40e410-0x40f550 ----
void* PUX_THISCALL s_0x40e410(void* c, Game* g, const char* path) { return config_ctor_0x40e410(c, g, path); }
void PUX_THISCALL s_0x40e470(void* c) { config_dtor_0x40e470(c); }
void PUX_THISCALL s_0x40e490(void* c) { config_clear_0x40e490(c); }
const char* PUX_THISCALL s_0x40f040(void* c) { return config_name_0x40f040(c); }
void* PUX_THISCALL s_0x40f050(void* c) { return config_vehicle_type_0x40f050(c); }
void* PUX_THISCALL s_0x40f090(void* c) { return config_character_0x40f090(c); }
const char* PUX_THISCALL s_0x40f0d0(void* c) { return config_c_0x40f0d0(c); }
const char* PUX_THISCALL s_0x40f0e0(void* c) { return config_name2_0x40f0e0(c); }
void* PUX_THISCALL s_0x40f100(void* c) { return config_vehicle_type2_0x40f100(c); }
void* PUX_THISCALL s_0x40f190(void* c) { return config_character2_0x40f190(c); }
void PUX_THISCALL s_0x40f220(void* c, const char* s) { config_set_name_0x40f220(c, s); }
void PUX_THISCALL s_0x40f260(void* c, void* v) { config_set_vehicle_type_0x40f260(c, v); }
void PUX_THISCALL s_0x40f2a0(void* c, void* v) { config_set_character_0x40f2a0(c, v); }
void PUX_THISCALL s_0x40f2e0(void* c, const char* s) { config_set_c_0x40f2e0(c, s); }
void PUX_THISCALL s_0x40f320(void* c, u32 v) { config_set_b10_0x40f320(c, u8(v)); }  // the argument's low byte
void PUX_THISCALL s_0x40f330(void* c, u32 v) { config_set_w18_0x40f330(c, v); }
void PUX_THISCALL s_0x40f340(void* c, const char* s) { config_set_name2_0x40f340(c, s); }
void PUX_THISCALL s_0x40f380(void* c, void* v) { config_set_vehicle_type2_0x40f380(c, v); }
void PUX_THISCALL s_0x40f3c0(void* c, void* v) { config_set_character2_0x40f3c0(c, v); }
// cdecl (settings, format, ...)
void PUX_CDECL s_0x40f4b0(void* c, const char* fmt, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    config_unlock_0x40f4b0(c, fmt, ap);
    __builtin_va_end(ap);
}
// ---- characters 0x40e240-0x40e5ad ----
void* PUX_THISCALL s_0x40e240(void* o, Game* g, const char* name) { return character_ctor_0x40e240(o, g, name); }
void PUX_THISCALL s_0x40e2d0(void* o) { character_dtor_0x40e2d0(o); }
u8 PUX_THISCALL s_0x40e370(void* o) { return character_load_0x40e370(o) ? 1 : 0; }

// ---- the game object, window and text entries ----
void PUX_THISCALL s_0x423ec0(Game* g, u32 ch) { game_name_entry_0x423ec0(g, ch); }
void PUX_THISCALL s_0x423fe0(Game* g, u32 ch) { game_chat_entry_0x423fe0(g, ch); }
u8 PUX_THISCALL s_0x414630(Game*) { return message_pump_0x414630() ? 1 : 0; }  // (this is not read)

#define STARTUP(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_startup[] = {
    STARTUP(0x40e410, "settings: constructor"),
    STARTUP(0x40e470, "settings: destructor"),
    STARTUP(0x40e490, "settings: clear"),
    STARTUP(0x40f040, "settings: name"),
    STARTUP(0x40f050, "settings: vehicle type"),
    STARTUP(0x40f090, "settings: character"),
    STARTUP(0x40f0d0, "settings: +0xc"),
    STARTUP(0x40f0e0, "settings: second name"),
    STARTUP(0x40f100, "settings: second vehicle type"),
    STARTUP(0x40f190, "settings: second character"),
    STARTUP(0x40f220, "settings: set name"),
    STARTUP(0x40f260, "settings: set vehicle type"),
    STARTUP(0x40f2a0, "settings: set character"),
    STARTUP(0x40f2e0, "settings: set +0xc"),
    STARTUP(0x40f320, "settings: set +0x10"),
    STARTUP(0x40f330, "settings: set +0x18"),
    STARTUP(0x40f340, "settings: set second name"),
    STARTUP(0x40f380, "settings: set second vehicle type"),
    STARTUP(0x40f3c0, "settings: set second character"),
    STARTUP(0x40f4b0, "settings: unlock an item"),
    STARTUP(0x40e240, "character: constructor"),
    STARTUP(0x40e2d0, "character: destructor body"),
    STARTUP(0x40e370, "character: load the portraits"),
    STARTUP(0x423ec0, "game: name entry"),
    STARTUP(0x423fe0, "game: server address entry"),
    STARTUP(0x414630, "message pump"),
    {0x42b950, reinterpret_cast<void*>(&dialog_proc_0x42b950), "renderer dialog procedure"},
};
#undef STARTUP
