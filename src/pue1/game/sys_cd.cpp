// The CD music natively (milestone 6.6; docs/game/cd-music.md "The emulation"):
// sys::'s MCI and mixer calls are the emulation's (src/game/cd_emulation.cpp),
// whose music the native program's mix adds (sound_mix, sys_sound.cpp) and
// whose notifications are posted from the game's thread (peek_message).
#if !defined(PUX_SUBST) && !defined(PUX_STANDALONE)
#include "game/cd_emulation.h"

#include "cc/ptr32.h"
#include "game/sys.h"

namespace pux::pue1::game::sys {

void cd_folder(const char* path) { cdemu::set_folder(path); }
void cd_reader(bool (*reader)(u32 n, u8** data, u32* size)) { cdemu::set_reader(reader); }
void cd_output(int rate) { cdemu::set_output(rate); }
void cd_mix(float* out, int frames) { cdemu::mix(out, frames); }
void cd_poll_notify() {
    u32 wnd = 0, reason = 0;
    if (cdemu::take_notify(&wnd, &reason))
        post_message(pux::cc::ptr_from_bits<void>(wnd), cdemu::kMmMciNotify, reason, cdemu::kDevice);
}
u32 mci_send_command(u32 id, u32 msg, u32 flags, void* params) { return cdemu::mci(id, msg, flags, params); }
u32 mixer_get_line_info(u32, void* line, u32 flags) { return cdemu::line_info(line, flags); }
u32 mixer_get_line_controls(u32, void* controls, u32 flags) { return cdemu::line_controls(controls, flags); }
u32 mixer_set_details(u32, MixerDetails* d, u32) { return cdemu::set_details(d); }
u32 mixer_get_details(u32, MixerDetails* d, u32) { return cdemu::get_details(d); }

}  // namespace pux::pue1::game::sys
#endif
