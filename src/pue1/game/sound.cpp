// The sound engine natively (src/game/sound.h): the devices' vtables and the
// names the game calls it by (src/game/pending/platform.def; in the
// substitution build those call the original's, substituted or not:
// src/pxgame/subst/sound.inc).
#include "game/sound.h"

#include "game/game.h"
#include "game/platform_stubs.h"

#ifndef PUX_SUBST
namespace pux::pue1::game {

namespace sound_vt {
namespace {
using X = pux::cc::Real;
bool PUX_THISCALL update_base(void* d) { return sound_update_base_0x408970<X>(d); }
bool PUX_THISCALL update2d(void* d) { return sound_update2d_0x40a2d0<X>(d); }
bool PUX_THISCALL update3d(void* d) { return sound_update3d_0x40a5f0<X>(d); }
}  // namespace
#define PUX_SND(f) ::pux::pue1::game::slot(&f)
void* const kBase[10] = {PUX_SND(sound_new_voice_none_0x408960),   PUX_SND(sound_init_none_0x408780),
                         PUX_SND(sound_shutdown_base_0x408790),    PUX_SND(update_base),
                         PUX_SND(sound_volume_0x408a00),           PUX_SND(sound_pitch_0x408a20),
                         PUX_SND(sound_listener_position_0x408a40), PUX_SND(sound_listener_velocity_0x408ac0),
                         PUX_SND(sound_listener_rotation_0x408a90), PUX_SND(sound_new_group_0x408850)};
void* const k2D[10] = {PUX_SND(sound_new_voice_0x40a270),          PUX_SND(sound_init2d_0x40a0d0),
                       PUX_SND(sound_shutdown_0x40a5b0),           PUX_SND(update2d),
                       PUX_SND(sound_volume_0x408a00),             PUX_SND(sound_pitch_0x408a20),
                       PUX_SND(sound_listener_position_0x408a40),  PUX_SND(sound_listener_velocity_0x408ac0),
                       PUX_SND(sound_listener_rotation_0x408a90),  PUX_SND(sound_new_group_0x408850)};
void* const k3D[10] = {PUX_SND(sound_new_voice_0x40a270),          PUX_SND(sound_init3d_0x40a310),
                       PUX_SND(sound_shutdown_0x40a5b0),           PUX_SND(update3d),
                       PUX_SND(sound_volume_0x408a00),             PUX_SND(sound_pitch_0x408a20),
                       PUX_SND(sound_listener_position_0x408a40),  PUX_SND(sound_listener_velocity_0x408ac0),
                       PUX_SND(sound_listener_rotation_0x408a90),  PUX_SND(sound_new_group_0x408850)};
#undef PUX_SND
}  // namespace sound_vt

// The pending names (src/game/pending/platform.def), with the callers' signatures.
void* fn_0x40a2f0(void* d, Game* g) { return sound_ctor3d_0x40a2f0(d, g); }
void* fn_0x40a0b0(void* d, Game* g) { return sound_ctor2d_0x40a0b0(d, g); }
void fn_0x4086b0(void* d) { sound_dtor_0x4086b0(d); }
void fn_0x409410(void* s, u32 loop, u32 want3d) { sound_sample_play_0x409410(s, loop, want3d); }
void fn_0x409450(void* s, float volume, float pitch, u32 loop) { sound_sample_play2d_0x409450(s, volume, pitch, loop); }
void fn_0x409500(void* s, void* pos, u32 loop) { sound_sample_play3d_0x409500(s, pos, loop); }
void* fn_0x408910(void* d, void* prev) { return sound_next_0x408910(d, prev); }
void fn_0x408b70(void* o) { sound_group_free_0x408b70(o); }
void obj_0x408e20(void* s) { sound_sample_free_0x408e20(s); }
char* fn_0x408ee0(void* s) { return sound_sample_name_0x408ee0(s); }
int32_t fn_0x408ef0(void* s) { return sound_sample_size_0x408ef0(s); }
void obj_0x409930(void* b) { sound_voice_free_0x409930(b); }
bool fn_0x40a020(void* b) { return sound_voice_playing_0x40a020(b); }
int32_t fn_0x40a070(void* b) { return sound_voice_cursor_0x40a070(b); }
void* fn_0x40a0a0(void* b) { return sound_voice_sample_0x40a0a0(b); }
u32 fn_0x4093e0(void* s, u32 want3d) { return sound_sample_voice_0x4093e0(s, want3d); }
void* fn_0x4097d0(void* s, u32 id) { return sound_sample_find_0x4097d0(s, id); }
void fn_0x409e40(void* b, u32 loop) { sound_voice_play_0x409e40(b, loop); }
void fn_0x409e70(void* b, u32 resume) { sound_voice_pause_0x409e70(b, resume); }
void fn_0x409f00(void* b, float v) { sound_voice_pitch_0x409f00(b, v); }
void fn_0x409f30(void* b, float dmin, float dmax) { sound_voice_distances_0x409f30(b, dmin, dmax); }
void fn_0x409f70(void* b, void* p) { sound_voice_position_0x409f70(b, p); }
void fn_0x409fd0(void* b, void* v) { sound_voice_velocity_0x409fd0(b, v); }
u32 fn_0x409650(void* s, void* pos, void* vel, float dmin, float dmax, float volume, float pitch, u32 loop) {
    return sound_sample_play3d_0x409650(s, pos, vel, dmin, dmax, volume, pitch, loop);
}
u32 fn_0x409580(void* s, void* pos, void* vel, u32 loop) { return sound_sample_play3d_0x409580(s, pos, vel, loop); }
void fn_0x409ea0(void* b, float v) { sound_voice_volume_0x409ea0(b, v); }
void* fn_0x4088e0(void* d, u32 id) { return sound_find_0x4088e0(d, id); }
void* sound_load_0x408d30(void* group, const char* fmt, const char* a, const char* b) {
    return sound_load_sample_0x408d30(group, fmt, a, b);
}

}  // namespace pux::pue1::game
#endif
