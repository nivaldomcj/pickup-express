// PUE1's substitutes of this area (ROADMAP 10.4.5): PT-BR's src/pxgame/subst/cdaudio.inc
// by tools/re/pue1_subst.py, with PUE1's addresses and only the functions
// ported for PUE1 (docs/port/pue1.md); 3 of PT-BR's 3.
// CD music (src/game/cdaudio.h): the substitutes, thiscall as the originals
// (0x4244e0 and 0x424790 take the game in ECX only).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/cdaudio.h"
namespace {

bool PUX_THISCALL s_0x4244e0(Game* g) { return cd_open_0x4244e0(g); }
bool PUX_THISCALL s_0x424670(Game* g, u32 track) { return cd_play_0x424670(g, track); }
void PUX_THISCALL s_0x424790(Game* g) { cd_resume_0x424790(g); }

#define PUX_IN(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_cdaudio[] = {
    PUX_IN(0x4244e0, "CD: open the device and the mixer's CD line"),
    PUX_IN(0x424670, "CD: play a track"),
    PUX_IN(0x424790, "CD: resume after a pause"),
};
#undef PUX_IN
