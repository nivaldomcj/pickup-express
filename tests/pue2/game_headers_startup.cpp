// pux-game-headers-check, startup area: the settings object, the game's
// start-up, window and shutdown compile natively and link (their callees not
// ported yet stop natively; nothing here runs them).
#include "game/settings.h"
#include "game/startup.h"
#include "game/game.h"

namespace {
// Taking the addresses makes the linker resolve every definition.
[[maybe_unused]] void* const kStartupFunctions[] = {
    reinterpret_cast<void*>(&pux::pue2::game::config_ctor_0x40e5b0),     reinterpret_cast<void*>(&pux::pue2::game::config_load_0x40e710),
    reinterpret_cast<void*>(&pux::pue2::game::config_save_0x40eae0),     reinterpret_cast<void*>(&pux::pue2::game::config_lockf),
    reinterpret_cast<void*>(&pux::pue2::game::config_unlockf),           reinterpret_cast<void*>(&pux::pue2::game::record_ctor_0x40f520),
    reinterpret_cast<void*>(&pux::pue2::game::game_ctor_0x411c40),       reinterpret_cast<void*>(&pux::pue2::game::game_dtor_0x412450),
    reinterpret_cast<void*>(&pux::pue2::game::game_init_0x412490),       reinterpret_cast<void*>(&pux::pue2::game::game_window_message_0x414090),
    reinterpret_cast<void*>(&pux::pue2::game::message_pump_0x4148f0),    reinterpret_cast<void*>(&pux::pue2::game::window_proc_0x42c8f0),
    reinterpret_cast<void*>(&pux::pue2::game::dialog_proc_0x42c870),     reinterpret_cast<void*>(&pux::pue2::game::game_main),
};
}  // namespace
