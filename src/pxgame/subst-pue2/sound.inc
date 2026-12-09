// PUE2's substitutes of this area: PT-BR's src/pxgame/subst/sound.inc
// by tools/re/pue1_subst.py --release pue2, with PUE2's addresses and only the
// functions ported for PUE2; 51 of PT-BR's 51.
// The sound engine (src/game/sound.h): the substitutes, with the originals'
// conventions (thiscall; 0x408c90 cdecl; the x87 values in long double). Our
// DirectSound calls go through the exe's DirectSoundCreate (sys::ds_create), so
// pxrec's hooks see them as the original's. Not substituted: 0x408a90 and
// 0x408be0 (the name entries' helpers, inlined in our 0x408ae0 and 0x4087c0),
// 0x4088a0 (modes.inc).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/sound.h"
namespace {

using X87Snd = long double;

// ---- SoundDevice, SoundDevice2D, SoundDevice3D ----
void* PUX_THISCALL s_0x408590(void* d, Game* g) { return sound_base_ctor_0x408590(d, g); }
void PUX_THISCALL s_0x408620(void* d) { sound_dtor_0x408620(d); }
bool PUX_THISCALL s_0x4086f0(void* d, void* w) { return sound_init_none_0x4086f0(d, w); }
void PUX_THISCALL s_0x408700(void* d) { sound_shutdown_base_0x408700(d); }
void* PUX_THISCALL s_0x4087c0(void* d) { return sound_new_group_0x4087c0(d); }
void* PUX_THISCALL s_0x408850(void* d, u32 id) { return sound_find_0x408850(d, id); }
void* PUX_THISCALL s_0x408880(void* d, void* prev) { return sound_next_0x408880(d, prev); }
void* PUX_THISCALL s_0x4088d0(void* d, void* s, u32 w) { return sound_new_voice_none_0x4088d0(d, s, w); }
bool PUX_THISCALL s_0x4088e0(void* d) { return sound_update_base_0x4088e0<X87Snd>(d); }
void PUX_THISCALL s_0x408970(void* d, float v) { sound_volume_0x408970(d, v); }
void PUX_THISCALL s_0x408990(void* d, float v) { sound_pitch_0x408990(d, v); }
void PUX_THISCALL s_0x4089b0(void* d, void* p) { sound_listener_position_0x4089b0(d, p); }
void PUX_THISCALL s_0x408a00(void* d, void* r) { sound_listener_rotation_0x408a00(d, r); }
void PUX_THISCALL s_0x408a30(void* d, void* v) { sound_listener_velocity_0x408a30(d, v); }
bool PUX_THISCALL s_0x408a80(void*, const char*, int32_t hr) { return sound_detail::ok(hr); }
void* PUX_THISCALL s_0x409ff0(void* d, Game* g) { return sound_ctor2d_0x409ff0(d, g); }
bool PUX_THISCALL s_0x40a010(void* d, void* w) { return sound_init2d_0x40a010(d, w); }
void PUX_THISCALL s_0x40a490(void* d) { sound_shutdown_0x40a490(d); }
bool PUX_THISCALL s_0x40a1b0(void* d) { return sound_update2d_0x40a1b0<X87Snd>(d); }
void* PUX_THISCALL s_0x40a1d0(void* d, Game* g) { return sound_ctor3d_0x40a1d0(d, g); }
bool PUX_THISCALL s_0x40a1f0(void* d, void* w) { return sound_init3d_0x40a1f0(d, w); }
void* PUX_THISCALL s_0x40a4d0(void* d, void* s, u32 w) { return sound_new_voice_0x40a4d0(d, s, w); }
bool PUX_THISCALL s_0x40a530(void* d) { return sound_update3d_0x40a530<X87Snd>(d); }
// ---- sample groups, samples ----
void PUX_THISCALL s_0x408ae0(void* o) { sound_group_free_0x408ae0(o); }
void* __cdecl s_0x408c90(void* g, const char* fmt, const char* a, const char* b) { return sound_load_sample_0x408c90(g, fmt, a, b); }
void PUX_THISCALL s_0x408d80(void* s) { sound_sample_free_0x408d80(s); }
void PUX_THISCALL s_0x408de0(void* s, void* g) { sound_detail::sample_relink_0x408de0(s, g); }
char* PUX_THISCALL s_0x408e40(void* s) { return sound_sample_name_0x408e40(s); }
int32_t PUX_THISCALL s_0x408e50(void* s) { return sound_sample_size_0x408e50(s); }
bool PUX_THISCALL s_0x408e60(void* s, const char* path) { return sound_sample_load_0x408e60(s, path); }
void PUX_THISCALL s_0x4092d0(void* s) { sound_sample_unload_0x4092d0(s); }
u32 PUX_THISCALL s_0x409320(void* s, u32 w) { return sound_sample_voice_0x409320(s, w); }
u32 PUX_THISCALL s_0x409350(void* s, u32 loop, u32 w) { return sound_sample_play_0x409350(s, loop, w); }
u32 PUX_THISCALL s_0x409390(void* s, float vol, float pitch, u32 loop) { return sound_sample_play2d_0x409390(s, vol, pitch, loop); }
u32 PUX_THISCALL s_0x409440(void* s, void* pos, u32 loop) { return sound_sample_play3d_0x409440(s, pos, loop); }
u32 PUX_THISCALL s_0x4094c0(void* s, void* pos, void* vel, u32 loop) { return sound_sample_play3d_0x4094c0(s, pos, vel, loop); }
u32 PUX_THISCALL s_0x409590(void* s, void* pos, void* vel, float dmin, float dmax, float vol, float pitch, u32 loop) {
    return sound_sample_play3d_0x409590(s, pos, vel, dmin, dmax, vol, pitch, loop);
}
void* PUX_THISCALL s_0x409710(void* s, u32 id) { return sound_sample_find_0x409710(s, id); }
// ---- voices ----
void* PUX_THISCALL s_0x409740(void* b, void* s, u32 w) { return sound_voice_ctor_0x409740(b, s, w); }
void PUX_THISCALL s_0x409870(void* b) { sound_voice_free_0x409870(b); }
void PUX_THISCALL s_0x409900(void* b) { sound_voice_update_0x409900<X87Snd>(b); }
bool PUX_THISCALL s_0x409d80(void* b, u32 loop) { return sound_voice_play_0x409d80(b, loop); }
void PUX_THISCALL s_0x409db0(void* b, u32 resume) { sound_voice_pause_0x409db0(b, resume); }
void PUX_THISCALL s_0x409de0(void* b, float v) { sound_voice_volume_0x409de0(b, v); }
void PUX_THISCALL s_0x409e40(void* b, float v) { sound_voice_pitch_0x409e40(b, v); }
void PUX_THISCALL s_0x409e70(void* b, float dmin, float dmax) { sound_voice_distances_0x409e70(b, dmin, dmax); }
void PUX_THISCALL s_0x409eb0(void* b, void* p) { sound_voice_position_0x409eb0(b, p); }
void PUX_THISCALL s_0x409f10(void* b, void* v) { sound_voice_velocity_0x409f10(b, v); }
bool PUX_THISCALL s_0x409f60(void* b) { return sound_voice_playing_0x409f60(b); }
int32_t PUX_THISCALL s_0x409fb0(void* b) { return sound_voice_cursor_0x409fb0(b); }
void* PUX_THISCALL s_0x409fe0(void* b) { return sound_voice_sample_0x409fe0(b); }

#define PUX_IN(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_sound[] = {
    PUX_IN(0x408590, "SoundDevice ctor"),
    PUX_IN(0x408620, "SoundDevice dtor"),
    PUX_IN(0x4086f0, "SoundDevice init (base)"),
    PUX_IN(0x408700, "SoundDevice shutdown (base)"),
    PUX_IN(0x4087c0, "SoundDevice new group"),
    PUX_IN(0x408850, "SoundDevice voice by id"),
    PUX_IN(0x408880, "SoundDevice next voice"),
    PUX_IN(0x4088d0, "SoundDevice new voice (base)"),
    PUX_IN(0x4088e0, "SoundDevice update (base)"),
    PUX_IN(0x408970, "SoundDevice master volume"),
    PUX_IN(0x408990, "SoundDevice master pitch"),
    PUX_IN(0x4089b0, "SoundDevice listener position"),
    PUX_IN(0x408a00, "SoundDevice listener rotation"),
    PUX_IN(0x408a30, "SoundDevice listener velocity"),
    PUX_IN(0x408a80, "SoundDevice check HRESULT"),
    PUX_IN(0x408ae0, "sample group free"),
    PUX_IN(0x408c90, "load a sample"),
    PUX_IN(0x408d80, "sample free"),
    PUX_IN(0x408de0, "sample into a group"),
    PUX_IN(0x408e40, "sample name"),
    PUX_IN(0x408e50, "sample data size"),
    PUX_IN(0x408e60, "sample WAV loader"),
    PUX_IN(0x4092d0, "sample unload"),
    PUX_IN(0x409320, "sample new voice"),
    PUX_IN(0x409350, "sample play"),
    PUX_IN(0x409390, "sample play 2D"),
    PUX_IN(0x409440, "sample play 3D"),
    PUX_IN(0x4094c0, "sample play 3D moving"),
    PUX_IN(0x409590, "sample play 3D with levels"),
    PUX_IN(0x409710, "sample voice by id"),
    PUX_IN(0x409740, "voice ctor"),
    PUX_IN(0x409870, "voice free"),
    PUX_IN(0x409900, "voice update"),
    PUX_IN(0x409d80, "voice play"),
    PUX_IN(0x409db0, "voice pause"),
    PUX_IN(0x409de0, "voice volume"),
    PUX_IN(0x409e40, "voice pitch"),
    PUX_IN(0x409e70, "voice distances"),
    PUX_IN(0x409eb0, "voice position"),
    PUX_IN(0x409f10, "voice velocity"),
    PUX_IN(0x409f60, "voice playing"),
    PUX_IN(0x409fb0, "voice play cursor"),
    PUX_IN(0x409fe0, "voice sample"),
    PUX_IN(0x409ff0, "SoundDevice2D ctor"),
    PUX_IN(0x40a010, "SoundDevice2D init"),
    PUX_IN(0x40a490, "SoundDevice shutdown"),
    PUX_IN(0x40a1b0, "SoundDevice2D update"),
    PUX_IN(0x40a1d0, "SoundDevice3D ctor"),
    PUX_IN(0x40a1f0, "SoundDevice3D init"),
    PUX_IN(0x40a4d0, "SoundDevice new voice"),
    PUX_IN(0x40a530, "SoundDevice3D update"),
};
#undef PUX_IN
