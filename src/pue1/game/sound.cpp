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
bool PUX_THISCALL update_base(void* d) { return sound_update_base_0x4088e0<X>(d); }
bool PUX_THISCALL update2d(void* d) { return sound_update2d_0x40a200<X>(d); }
bool PUX_THISCALL update3d(void* d) { return sound_update3d_0x40a540<X>(d); }
}  // namespace
#define PUX_SND(f) ::pux::pue1::game::slot(&f)
void* const kBase[10] = {PUX_SND(sound_new_voice_none_0x4088d0),   PUX_SND(sound_init_none_0x4086f0),
                         PUX_SND(sound_shutdown_base_0x408700),    PUX_SND(update_base),
                         PUX_SND(sound_volume_0x408970),           PUX_SND(sound_pitch_0x408990),
                         PUX_SND(sound_listener_position_0x4089b0), PUX_SND(sound_listener_velocity_0x408a30),
                         PUX_SND(sound_listener_rotation_0x408a00), PUX_SND(sound_new_group_0x4087c0)};
void* const k2D[10] = {PUX_SND(sound_new_voice_0x40a4e0),          PUX_SND(sound_init2d_0x40a020),
                       PUX_SND(sound_shutdown_0x40a1c0),           PUX_SND(update2d),
                       PUX_SND(sound_volume_0x408970),             PUX_SND(sound_pitch_0x408990),
                       PUX_SND(sound_listener_position_0x4089b0),  PUX_SND(sound_listener_velocity_0x408a30),
                       PUX_SND(sound_listener_rotation_0x408a00),  PUX_SND(sound_new_group_0x4087c0)};
void* const k3D[10] = {PUX_SND(sound_new_voice_0x40a4e0),          PUX_SND(sound_init3d_0x40a240),
                       PUX_SND(sound_shutdown_0x40a1c0),           PUX_SND(update3d),
                       PUX_SND(sound_volume_0x408970),             PUX_SND(sound_pitch_0x408990),
                       PUX_SND(sound_listener_position_0x4089b0),  PUX_SND(sound_listener_velocity_0x408a30),
                       PUX_SND(sound_listener_rotation_0x408a00),  PUX_SND(sound_new_group_0x4087c0)};
#undef PUX_SND
}  // namespace sound_vt

// The pending names (src/game/pending/platform.def), with the callers' signatures.
void* fn_0x40a220(void* d, Game* g) { return sound_ctor3d_0x40a220(d, g); }
void* fn_0x40a000(void* d, Game* g) { return sound_ctor2d_0x40a000(d, g); }
void fn_0x408620(void* d) { sound_dtor_0x408620(d); }
void fn_0x409350(void* s, u32 loop, u32 want3d) { sound_sample_play_0x409350(s, loop, want3d); }
void fn_0x409390(void* s, float volume, float pitch, u32 loop) { sound_sample_play2d_0x409390(s, volume, pitch, loop); }
void fn_0x409440(void* s, void* pos, u32 loop) { sound_sample_play3d_0x409440(s, pos, loop); }
void* fn_0x408880(void* d, void* prev) { return sound_next_0x408880(d, prev); }
void fn_0x408ae0(void* o) { sound_group_free_0x408ae0(o); }
void obj_0x408d80(void* s) { sound_sample_free_0x408d80(s); }
char* fn_0x408e40(void* s) { return sound_sample_name_0x408e40(s); }
int32_t fn_0x408e50(void* s) { return sound_sample_size_0x408e50(s); }
void obj_0x409880(void* b) { sound_voice_free_0x409880(b); }
bool fn_0x409f70(void* b) { return sound_voice_playing_0x409f70(b); }
int32_t fn_0x409fc0(void* b) { return sound_voice_cursor_0x409fc0(b); }
void* fn_0x409ff0(void* b) { return sound_voice_sample_0x409ff0(b); }
u32 fn_0x409320(void* s, u32 want3d) { return sound_sample_voice_0x409320(s, want3d); }
void* fn_0x409710(void* s, u32 id) { return sound_sample_find_0x409710(s, id); }
void fn_0x409d90(void* b, u32 loop) { sound_voice_play_0x409d90(b, loop); }
void fn_0x409dc0(void* b, u32 resume) { sound_voice_pause_0x409dc0(b, resume); }
void fn_0x409e50(void* b, float v) { sound_voice_pitch_0x409e50(b, v); }
void fn_0x409e80(void* b, float dmin, float dmax) { sound_voice_distances_0x409e80(b, dmin, dmax); }
void fn_0x409ec0(void* b, void* p) { sound_voice_position_0x409ec0(b, p); }
void fn_0x409f20(void* b, void* v) { sound_voice_velocity_0x409f20(b, v); }
u32 fn_0x409590(void* s, void* pos, void* vel, float dmin, float dmax, float volume, float pitch, u32 loop) {
    return sound_sample_play3d_0x409590(s, pos, vel, dmin, dmax, volume, pitch, loop);
}
u32 fn_0x4094c0(void* s, void* pos, void* vel, u32 loop) { return sound_sample_play3d_0x4094c0(s, pos, vel, loop); }
void fn_0x409df0(void* b, float v) { sound_voice_volume_0x409df0(b, v); }
void* fn_0x408850(void* d, u32 id) { return sound_find_0x408850(d, id); }
void* sound_load_0x408c90(void* group, const char* fmt, const char* a, const char* b) {
    return sound_load_sample_0x408c90(group, fmt, a, b);
}

}  // namespace pux::pue1::game
#endif
