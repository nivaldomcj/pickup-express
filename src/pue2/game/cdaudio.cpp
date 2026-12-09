// CD music natively (src/game/cdaudio.h): the names the game calls it by
// (src/game/pending/platform.def; in the substitution build those call the
// original's, substituted or not: src/pxgame/subst/cdaudio.inc).
#include "game/cdaudio.h"

#include "game/game.h"

#ifndef PUX_SUBST
namespace pux::pue2::game {
void fn_0x424fc0(Game* g) { cd_open_0x424fc0(g); }
void fn_0x425150(Game* g, u32 track) { cd_play_0x425150(g, track); }
void fn_0x425270(Game* g) { cd_resume_0x425270(g); }
}  // namespace pux::pue2::game
#endif
