// pux-game-headers-check, startup area: the settings object, the game's
// start-up, window and shutdown compile natively and link (their callees not
// ported yet stop natively; nothing here runs them).
#include "game/settings.h"
#include "game/startup.h"
#include "game/game.h"

namespace {
// Taking the addresses makes the linker resolve every definition.
[[maybe_unused]] void* const kStartupFunctions[] = {
    reinterpret_cast<void*>(&pux::pue2::game::config_ctor_0x40e2b0),     reinterpret_cast<void*>(&pux::pue2::game::config_load_0x40e410),
    reinterpret_cast<void*>(&pux::pue2::game::config_save_0x40e7f0),     reinterpret_cast<void*>(&pux::pue2::game::config_lockf),
    reinterpret_cast<void*>(&pux::pue2::game::config_unlockf),           reinterpret_cast<void*>(&pux::pue2::game::record_ctor_0x40f230),
    reinterpret_cast<void*>(&pux::pue2::game::game_ctor_0x411930),       reinterpret_cast<void*>(&pux::pue2::game::game_dtor_0x412120),
    reinterpret_cast<void*>(&pux::pue2::game::game_init_0x412160),       reinterpret_cast<void*>(&pux::pue2::game::game_window_message_0x413a30),
    reinterpret_cast<void*>(&pux::pue2::game::message_pump_0x414130),    reinterpret_cast<void*>(&pux::pue2::game::window_proc_0x42b770),
    reinterpret_cast<void*>(&pux::pue2::game::dialog_proc_0x42b700),     reinterpret_cast<void*>(&pux::pue2::game::game_main),
};
}  // namespace
