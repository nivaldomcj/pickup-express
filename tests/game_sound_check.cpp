// pux-game-sound-check: the native DirectSound emulation (src/game/sys_sound.cpp)
// and the window's focus (ROADMAP 10.9). The game's buffers have neither
// DSBCAPS_GLOBALFOCUS nor DSBCAPS_STICKYFOCUS, so without the focus DirectSound
// mutes them: they keep playing (the position moves, GetStatus says playing)
// and are not heard; with the focus back they are heard from where they got
// to. A buffer of a constant sample, played looping through the emulated COM
// interfaces as the game calls them, mixed by sys::sound_mix (no audio device,
// no game data). The CD music's side (not muted) is in game_cd_check.cpp.
#include <cmath>
#include <cstdio>
#include <cstring>

#include "game/sys.h"

using namespace pux::game;

namespace {

int g_failures = 0;
void expect(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_failures;
}

using Hr = int32_t;
// A COM object's method: the object's first word is its vtable's.
void* const* vtable(u32 obj) { return pux::cc::ptr_from_bits<void* const>(*pux::cc::ptr_from_bits<u32>(obj)); }
template <class... A>
Hr call(u32 obj, int slot, A... args) {
    using F = Hr(PUX_STDCALL*)(void*, A...);
    return reinterpret_cast<F>(vtable(obj)[slot])(pux::cc::ptr_from_bits<void>(obj), args...);
}
// IDirectSound and IDirectSoundBuffer's slots.
constexpr int kCreateBuffer = 3;
constexpr int kGetPosition = 4, kGetStatus = 9, kLock = 11, kPlay = 12, kStop = 18;

// WAVEFORMATEX, PCM 16-bit stereo 22,050 Hz (the descriptor keeps its 32-bit word: in the image, the arena).
u8 g_format[18] = {1, 0, 2, 0, 0x22, 0x56, 0, 0, 0x88, 0x58, 1, 0, 4, 0, 16, 0, 0, 0};
constexpr int16_t kSample = 8192;           // every sample of the buffer: 0.25 of full scale
constexpr float kLevel = kSample / 32768.0f;
constexpr u32 kBytes = 22050 * 4;           // one second
constexpr u32 kGame2D = 0xe2;               // the game's 2D buffers' flags (sound.h): no focus flag

bool level(const float* out, int frames, float want) {
    for (int i = 0; i < 2 * frames; ++i)
        if (std::fabs(out[i] - want) > 1e-6f) {
            std::printf("     sample %d: %.7f, expected %.7f\n", i, double(out[i]), double(want));
            return false;
        }
    return true;
}
u32 position(u32 buf) {
    u32 play = 0, write = 0;
    call(buf, kGetPosition, &play, &write);
    return play;
}
u32 status(u32 buf) {
    u32 s = 0;
    call(buf, kGetStatus, &s);
    return s;
}

}  // namespace

int main() {
    constexpr int kFrames = 4410;  // 0.1 s at 44,100 Hz: 2,205 of the buffer's frames
    float out[2 * kFrames];
    sys::sound_open(44100);
    u32 ds = 0;
    expect(sys::ds_create(&ds) == 0 && ds, "DirectSoundCreate");
    const u32 desc[5] = {0x14, kGame2D, kBytes, 0, pux::cc::ptr_bits(g_format)};
    u32 buf = 0;
    expect(call(ds, kCreateBuffer, static_cast<const void*>(desc), &buf, static_cast<void*>(nullptr)) == 0 && buf,
           "CreateSoundBuffer: 16-bit stereo 22,050 Hz, the game's 2D flags (0xe2)");
    u32 p1 = 0, n1 = 0, p2 = 0, n2 = 0;
    expect(call(buf, kLock, u32(0), u32(0), &p1, &n1, &p2, &n2, u32(2)) == 0 && n1 == kBytes, "Lock the entire buffer");
    int16_t* s = pux::cc::ptr_from_bits<int16_t>(p1);
    for (u32 i = 0; i < kBytes / 2; ++i) s[i] = kSample;
    expect(call(buf, kPlay, u32(0), u32(0), u32(1)) == 0 && status(buf) == 5, "Play looping: PLAYING | LOOPING");

    sys::sound_mix(out, kFrames);
    expect(level(out, kFrames, kLevel), "with the focus: heard (0.25 on both channels)");
    expect(position(buf) == 2205 * 4, "position after 0.1 s: frame 2,205");

    sys::sound_focus(false);
    sys::sound_mix(out, kFrames);
    expect(level(out, kFrames, 0.0f), "without the focus: muted");
    expect(status(buf) == 5, "without the focus: still PLAYING | LOOPING");
    expect(position(buf) == 4410 * 4, "without the focus: the position still moves (frame 4,410)");

    sys::sound_focus(true);
    sys::sound_mix(out, kFrames);
    expect(level(out, kFrames, kLevel), "the focus back: heard again");
    expect(position(buf) == 6615 * 4, "from where it got to (frame 6,615)");

    // A buffer stopped while the window has no focus stays stopped when it comes back.
    sys::sound_focus(false);
    call(buf, kStop);
    sys::sound_focus(true);
    sys::sound_mix(out, kFrames);
    expect(status(buf) == 0 && level(out, kFrames, 0.0f), "stopped without the focus: silent with it back");

    std::printf(g_failures ? "%d FAILED\n" : "all passed\n", g_failures);
    return g_failures ? 1 : 0;
}
