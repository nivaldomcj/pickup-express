// pux-game-headers-check, startup area: the settings object, the game's
// start-up, window and shutdown compile natively and link (their callees not
// ported yet stop natively; nothing here runs them).
#include "game/settings.h"
#include "game/startup.h"
#include "game/game.h"

namespace {
// Taking the addresses makes the linker resolve every definition.
[[maybe_unused]] void* const kStartupFunctions[] = {
    reinterpret_cast<void*>(&pux::pue1::game::config_ctor_0x40e410),     reinterpret_cast<void*>(&pux::pue1::game::config_load_0x40e570),
    reinterpret_cast<void*>(&pux::pue1::game::config_save_0x40e9e0),     reinterpret_cast<void*>(&pux::pue1::game::config_lockf),
    reinterpret_cast<void*>(&pux::pue1::game::config_unlockf),           reinterpret_cast<void*>(&pux::pue1::game::record_ctor_0x40f550),
    reinterpret_cast<void*>(&pux::pue1::game::game_ctor_0x411ec0),       reinterpret_cast<void*>(&pux::pue1::game::game_dtor_0x412800),
    reinterpret_cast<void*>(&pux::pue1::game::game_init_0x412840),       reinterpret_cast<void*>(&pux::pue1::game::game_window_message_0x413fa0),
    reinterpret_cast<void*>(&pux::pue1::game::message_pump_0x414630),    reinterpret_cast<void*>(&pux::pue1::game::window_proc_0x42b9c0),
    reinterpret_cast<void*>(&pux::pue1::game::dialog_proc_0x42b950),     reinterpret_cast<void*>(&pux::pue1::game::game_main),
};
}  // namespace
