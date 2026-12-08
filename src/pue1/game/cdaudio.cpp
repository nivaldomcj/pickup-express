// CD music natively (src/game/cdaudio.h): the names the game calls it by
// (src/game/pending/platform.def; in the substitution build those call the
// original's, substituted or not: src/pxgame/subst/cdaudio.inc).
#include "game/cdaudio.h"

#include "game/game.h"

#ifndef PUX_SUBST
namespace pux::pue1::game {
void fn_0x4244e0(Game* g) { cd_open_0x4244e0(g); }
void fn_0x424670(Game* g, u32 track) { cd_play_0x424670(g, track); }
void fn_0x424790(Game* g) { cd_resume_0x424790(g); }
}  // namespace pux::pue1::game
#endif
