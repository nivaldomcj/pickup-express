// CD music natively (src/game/cdaudio.h): the names the game calls it by
// (src/game/pending/platform.def; in the substitution build those call the
// original's, substituted or not: src/pxgame/subst/cdaudio.inc).
#include "game/cdaudio.h"

#include "game/game.h"

#ifndef PUX_SUBST
namespace pux::pue2::game {
void fn_0x424250(Game* g) { cd_open_0x424250(g); }
void fn_0x4243e0(Game* g, u32 track) { cd_play_0x4243e0(g, track); }
void fn_0x424500(Game* g) { cd_resume_0x424500(g); }
}  // namespace pux::pue2::game
#endif
