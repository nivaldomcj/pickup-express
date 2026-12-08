// PUE1's substitutes of this area (ROADMAP 10.4.5): PT-BR's src/pxgame/subst/sound.inc
// by tools/re/pue1_subst.py, with PUE1's addresses and only the functions
// ported for PUE1 (docs/port/pue1.md); 51 of PT-BR's 51.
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
void PUX_THISCALL s_0x4086b0(void* d) { sound_dtor_0x4086b0(d); }
bool PUX_THISCALL s_0x408780(void* d, void* w) { return sound_init_none_0x408780(d, w); }
void PUX_THISCALL s_0x408790(void* d) { sound_shutdown_base_0x408790(d); }
void* PUX_THISCALL s_0x408850(void* d) { return sound_new_group_0x408850(d); }
void* PUX_THISCALL s_0x4088e0(void* d, u32 id) { return sound_find_0x4088e0(d, id); }
void* PUX_THISCALL s_0x408910(void* d, void* prev) { return sound_next_0x408910(d, prev); }
void* PUX_THISCALL s_0x408960(void* d, void* s, u32 w) { return sound_new_voice_none_0x408960(d, s, w); }
bool PUX_THISCALL s_0x408970(void* d) { return sound_update_base_0x408970<X87Snd>(d); }
void PUX_THISCALL s_0x408a00(void* d, float v) { sound_volume_0x408a00(d, v); }
void PUX_THISCALL s_0x408a20(void* d, float v) { sound_pitch_0x408a20(d, v); }
void PUX_THISCALL s_0x408a40(void* d, void* p) { sound_listener_position_0x408a40(d, p); }
void PUX_THISCALL s_0x408a90(void* d, void* r) { sound_listener_rotation_0x408a90(d, r); }
void PUX_THISCALL s_0x408ac0(void* d, void* v) { sound_listener_velocity_0x408ac0(d, v); }
bool PUX_THISCALL s_0x408b10(void*, const char*, int32_t hr) { return sound_detail::ok(hr); }
void* PUX_THISCALL s_0x40a0b0(void* d, Game* g) { return sound_ctor2d_0x40a0b0(d, g); }
bool PUX_THISCALL s_0x40a0d0(void* d, void* w) { return sound_init2d_0x40a0d0(d, w); }
void PUX_THISCALL s_0x40a5b0(void* d) { sound_shutdown_0x40a5b0(d); }
bool PUX_THISCALL s_0x40a2d0(void* d) { return sound_update2d_0x40a2d0<X87Snd>(d); }
void* PUX_THISCALL s_0x40a2f0(void* d, Game* g) { return sound_ctor3d_0x40a2f0(d, g); }
bool PUX_THISCALL s_0x40a310(void* d, void* w) { return sound_init3d_0x40a310(d, w); }
void* PUX_THISCALL s_0x40a270(void* d, void* s, u32 w) { return sound_new_voice_0x40a270(d, s, w); }
bool PUX_THISCALL s_0x40a5f0(void* d) { return sound_update3d_0x40a5f0<X87Snd>(d); }
// ---- sample groups, samples ----
void PUX_THISCALL s_0x408b70(void* o) { sound_group_free_0x408b70(o); }
void* __cdecl s_0x408d30(void* g, const char* fmt, const char* a, const char* b) { return sound_load_sample_0x408d30(g, fmt, a, b); }
void PUX_THISCALL s_0x408e20(void* s) { sound_sample_free_0x408e20(s); }
void PUX_THISCALL s_0x408e80(void* s, void* g) { sound_detail::sample_relink_0x408e80(s, g); }
char* PUX_THISCALL s_0x408ee0(void* s) { return sound_sample_name_0x408ee0(s); }
int32_t PUX_THISCALL s_0x408ef0(void* s) { return sound_sample_size_0x408ef0(s); }
bool PUX_THISCALL s_0x408f00(void* s, const char* path) { return sound_sample_load_0x408f00(s, path); }
void PUX_THISCALL s_0x409390(void* s) { sound_sample_unload_0x409390(s); }
u32 PUX_THISCALL s_0x4093e0(void* s, u32 w) { return sound_sample_voice_0x4093e0(s, w); }
u32 PUX_THISCALL s_0x409410(void* s, u32 loop, u32 w) { return sound_sample_play_0x409410(s, loop, w); }
u32 PUX_THISCALL s_0x409450(void* s, float vol, float pitch, u32 loop) { return sound_sample_play2d_0x409450(s, vol, pitch, loop); }
u32 PUX_THISCALL s_0x409500(void* s, void* pos, u32 loop) { return sound_sample_play3d_0x409500(s, pos, loop); }
u32 PUX_THISCALL s_0x409580(void* s, void* pos, void* vel, u32 loop) { return sound_sample_play3d_0x409580(s, pos, vel, loop); }
u32 PUX_THISCALL s_0x409650(void* s, void* pos, void* vel, float dmin, float dmax, float vol, float pitch, u32 loop) {
    return sound_sample_play3d_0x409650(s, pos, vel, dmin, dmax, vol, pitch, loop);
}
void* PUX_THISCALL s_0x4097d0(void* s, u32 id) { return sound_sample_find_0x4097d0(s, id); }
// ---- voices ----
void* PUX_THISCALL s_0x409800(void* b, void* s, u32 w) { return sound_voice_ctor_0x409800(b, s, w); }
void PUX_THISCALL s_0x409930(void* b) { sound_voice_free_0x409930(b); }
void PUX_THISCALL s_0x4099c0(void* b) { sound_voice_update_0x4099c0<X87Snd>(b); }
bool PUX_THISCALL s_0x409e40(void* b, u32 loop) { return sound_voice_play_0x409e40(b, loop); }
void PUX_THISCALL s_0x409e70(void* b, u32 resume) { sound_voice_pause_0x409e70(b, resume); }
void PUX_THISCALL s_0x409ea0(void* b, float v) { sound_voice_volume_0x409ea0(b, v); }
void PUX_THISCALL s_0x409f00(void* b, float v) { sound_voice_pitch_0x409f00(b, v); }
void PUX_THISCALL s_0x409f30(void* b, float dmin, float dmax) { sound_voice_distances_0x409f30(b, dmin, dmax); }
void PUX_THISCALL s_0x409f70(void* b, void* p) { sound_voice_position_0x409f70(b, p); }
void PUX_THISCALL s_0x409fd0(void* b, void* v) { sound_voice_velocity_0x409fd0(b, v); }
bool PUX_THISCALL s_0x40a020(void* b) { return sound_voice_playing_0x40a020(b); }
int32_t PUX_THISCALL s_0x40a070(void* b) { return sound_voice_cursor_0x40a070(b); }
void* PUX_THISCALL s_0x40a0a0(void* b) { return sound_voice_sample_0x40a0a0(b); }

#define PUX_IN(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_sound[] = {
    PUX_IN(0x408620, "SoundDevice ctor"),
    PUX_IN(0x4086b0, "SoundDevice dtor"),
    PUX_IN(0x408780, "SoundDevice init (base)"),
    PUX_IN(0x408790, "SoundDevice shutdown (base)"),
    PUX_IN(0x408850, "SoundDevice new group"),
    PUX_IN(0x4088e0, "SoundDevice voice by id"),
    PUX_IN(0x408910, "SoundDevice next voice"),
    PUX_IN(0x408960, "SoundDevice new voice (base)"),
    PUX_IN(0x408970, "SoundDevice update (base)"),
    PUX_IN(0x408a00, "SoundDevice master volume"),
    PUX_IN(0x408a20, "SoundDevice master pitch"),
    PUX_IN(0x408a40, "SoundDevice listener position"),
    PUX_IN(0x408a90, "SoundDevice listener rotation"),
    PUX_IN(0x408ac0, "SoundDevice listener velocity"),
    PUX_IN(0x408b10, "SoundDevice check HRESULT"),
    PUX_IN(0x408b70, "sample group free"),
    PUX_IN(0x408d30, "load a sample"),
    PUX_IN(0x408e20, "sample free"),
    PUX_IN(0x408e80, "sample into a group"),
    PUX_IN(0x408ee0, "sample name"),
    PUX_IN(0x408ef0, "sample data size"),
    PUX_IN(0x408f00, "sample WAV loader"),
    PUX_IN(0x409390, "sample unload"),
    PUX_IN(0x4093e0, "sample new voice"),
    PUX_IN(0x409410, "sample play"),
    PUX_IN(0x409450, "sample play 2D"),
    PUX_IN(0x409500, "sample play 3D"),
    PUX_IN(0x409580, "sample play 3D moving"),
    PUX_IN(0x409650, "sample play 3D with levels"),
    PUX_IN(0x4097d0, "sample voice by id"),
    PUX_IN(0x409800, "voice ctor"),
    PUX_IN(0x409930, "voice free"),
    PUX_IN(0x4099c0, "voice update"),
    PUX_IN(0x409e40, "voice play"),
    PUX_IN(0x409e70, "voice pause"),
    PUX_IN(0x409ea0, "voice volume"),
    PUX_IN(0x409f00, "voice pitch"),
    PUX_IN(0x409f30, "voice distances"),
    PUX_IN(0x409f70, "voice position"),
    PUX_IN(0x409fd0, "voice velocity"),
    PUX_IN(0x40a020, "voice playing"),
    PUX_IN(0x40a070, "voice play cursor"),
    PUX_IN(0x40a0a0, "voice sample"),
    PUX_IN(0x40a0b0, "SoundDevice2D ctor"),
    PUX_IN(0x40a0d0, "SoundDevice2D init"),
    PUX_IN(0x40a5b0, "SoundDevice shutdown"),
    PUX_IN(0x40a2d0, "SoundDevice2D update"),
    PUX_IN(0x40a2f0, "SoundDevice3D ctor"),
    PUX_IN(0x40a310, "SoundDevice3D init"),
    PUX_IN(0x40a270, "SoundDevice new voice"),
    PUX_IN(0x40a5f0, "SoundDevice3D update"),
};
#undef PUX_IN
