// PUE1's substitutes of this area (ROADMAP 10.4.5): PT-BR's src/pxgame/subst/sound.inc
// by tools/re/pue1_subst.py, with PUE1's addresses and only the functions
// ported for PUE1 (docs/port/pue1.md); 18 of PT-BR's 51.
// The sound engine (src/game/sound.h): the substitutes, with the originals'
// conventions (thiscall; 0x408d30 cdecl; the x87 values in long double). Our
// DirectSound calls go through the exe's DirectSoundCreate (sys::ds_create), so
// pxrec's hooks see them as the original's. Not substituted: 0x408b20 and
// 0x408c80 (the name entries' helpers, inlined in our 0x408b70 and 0x408850),
// 0x408930 (modes.inc).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/sound.h"
namespace {

using X87Snd = long double;

// ---- SoundDevice, SoundDevice2D, SoundDevice3D ----
void* PUX_THISCALL s_0x408620(void* d, Game* g) { return sound_base_ctor_0x408620(d, g); }
bool PUX_THISCALL s_0x408780(void* d, void* w) { return sound_init_none_0x408780(d, w); }
void PUX_THISCALL s_0x408790(void* d) { sound_shutdown_base_0x408790(d); }
void* PUX_THISCALL s_0x408960(void* d, void* s, u32 w) { return sound_new_voice_none_0x408960(d, s, w); }
void PUX_THISCALL s_0x408a00(void* d, float v) { sound_volume_0x408a00(d, v); }
void PUX_THISCALL s_0x408a20(void* d, float v) { sound_pitch_0x408a20(d, v); }
void PUX_THISCALL s_0x408a40(void* d, void* p) { sound_listener_position_0x408a40(d, p); }
void PUX_THISCALL s_0x408a90(void* d, void* r) { sound_listener_rotation_0x408a90(d, r); }
void PUX_THISCALL s_0x408ac0(void* d, void* v) { sound_listener_velocity_0x408ac0(d, v); }
bool PUX_THISCALL s_0x408b10(void*, const char*, int32_t hr) { return sound_detail::ok(hr); }
bool PUX_THISCALL s_0x40a0d0(void* d, void* w) { return sound_init2d_0x40a0d0(d, w); }
bool PUX_THISCALL s_0x40a310(void* d, void* w) { return sound_init3d_0x40a310(d, w); }
void* PUX_THISCALL s_0x40a270(void* d, void* s, u32 w) { return sound_new_voice_0x40a270(d, s, w); }
// ---- sample groups, samples ----
void PUX_THISCALL s_0x408e80(void* s, void* g) { sound_detail::sample_relink_0x408e80(s, g); }
bool PUX_THISCALL s_0x408f00(void* s, const char* path) { return sound_sample_load_0x408f00(s, path); }
void PUX_THISCALL s_0x409390(void* s) { sound_sample_unload_0x409390(s); }
// ---- voices ----
void* PUX_THISCALL s_0x409800(void* b, void* s, u32 w) { return sound_voice_ctor_0x409800(b, s, w); }
void PUX_THISCALL s_0x4099c0(void* b) { sound_voice_update_0x4099c0<X87Snd>(b); }

#define PUX_IN(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_sound[] = {
    PUX_IN(0x408620, "SoundDevice ctor"),
    PUX_IN(0x408780, "SoundDevice init (base)"),
    PUX_IN(0x408790, "SoundDevice shutdown (base)"),
    PUX_IN(0x408960, "SoundDevice new voice (base)"),
    PUX_IN(0x408a00, "SoundDevice master volume"),
    PUX_IN(0x408a20, "SoundDevice master pitch"),
    PUX_IN(0x408a40, "SoundDevice listener position"),
    PUX_IN(0x408a90, "SoundDevice listener rotation"),
    PUX_IN(0x408ac0, "SoundDevice listener velocity"),
    PUX_IN(0x408b10, "SoundDevice check HRESULT"),
    PUX_IN(0x408e80, "sample into a group"),
    PUX_IN(0x408f00, "sample WAV loader"),
    PUX_IN(0x409390, "sample unload"),
    PUX_IN(0x409800, "voice ctor"),
    PUX_IN(0x4099c0, "voice update"),
    PUX_IN(0x40a0d0, "SoundDevice2D init"),
    PUX_IN(0x40a310, "SoundDevice3D init"),
    PUX_IN(0x40a270, "SoundDevice new voice"),
};
#undef PUX_IN
