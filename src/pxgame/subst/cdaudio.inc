// CD music (src/game/cdaudio.h): the substitutes, thiscall as the originals
// (0x424fc0 and 0x425270 take the game in ECX only).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/cdaudio.h"
namespace {

bool PUX_THISCALL s_0x424fc0(Game* g) { return cd_open_0x424fc0(g); }
bool PUX_THISCALL s_0x425150(Game* g, u32 track) { return cd_play_0x425150(g, track); }
void PUX_THISCALL s_0x425270(Game* g) { cd_resume_0x425270(g); }

#define PUX_IN(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_cdaudio[] = {
    PUX_IN(0x424fc0, "CD: open the device and the mixer's CD line"),
    PUX_IN(0x425150, "CD: play a track"),
    PUX_IN(0x425270, "CD: resume after a pause"),
};
#undef PUX_IN
