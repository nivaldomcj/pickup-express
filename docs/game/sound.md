# Sound effects (the DirectSound engine and its uses)

Milestone 5's map (5.1, 2026-12-02): the original's sound engine at `0x408590`–`0x40a610`
(54 functions, 8,445 bytes; `0x40a610` itself is the AI `Driver` constructor) and every use
of it by the game, with the disc's 32 WAVs. Static reading of the PT-BR `Pickup.exe`
(Ghidra output in `analysis/pickup-exe/functions/`, local; the x87 paths, `unaff_`
registers and stack arguments checked in its disassembly), not observed running unless
stated. The game side is already ported (`src/game`), calling the engine through
`src/game/pending/platform.def`'s sound section; natively the engine is stubbed
(`src/game/platform_stubs.cpp`: "Sound - Off"). The CD music is
[cd-music.md](cd-music.md) (milestone 6; natively added to the same mix). Observed: an API Monitor trace of a race on the XP VM
([api-trace-race.md](../original/api-trace-race.md)) shows the 3D path at work (2,454
`IDirectSound3DBuffer::SetPosition`/`SetVelocity`, 1,334 listener `SetOrientation`, 17
`DuplicateSoundBuffer`, 2,646 `SetFrequency`, 3,220 `GetStatus`), and `pxrec` recorded
`GetStatus` and the buffers' creation in 4.12 ([replay.md](../dev/replay.md)).

**In short:**
- A **SoundDevice** (3D tried first, 2D as the fallback, the failed 2D object kept as
  "Sound - Off") owns **SampleGroups** of **Samples** (one WAV each, loaded into one static
  DirectSound buffer) and a list of **SoundBuffers** (playing voices: the sample's own
  buffer for its first voice, `DuplicateSoundBuffer` for the others).
- A voice has an **id** from a counter that starts at 1 and is never reused; the game keeps
  ids, not pointers, and finds voices by id. Every frame the device **deletes each voice
  that DirectSound no longer reports playing**, so "not found" means "finished". That is
  the real-time dependence found in 4.12 ([replay.md](../dev/replay.md#why-the-package-choice-did-not-replay-412-2026-12-02)).
- Volume is `1000 · ln(master × volume)` in hundredths of a dB (not DirectSound's
  `2000 · log10`), frequency `sample rate × master pitch × pitch`; pause sets the master
  pitch to 0, which halts every voice in place.
- 3D voices go to DirectSound3D (rolloff, Doppler and distance factors 1.0, deferred,
  committed once a frame); on a 2D device the engine emulates them (linear fade in
  hundredths of a dB from the min to the max distance, a pan from the listener's right
  axis, no Doppler).
- The disc's WAVs are PCM mono 16-bit (30 at 22,050 Hz, `deliver` and `boom` at 44,100);
  four are never used (`bomb`, `empty`, `money`, `skidsoft`), the ten engine WAVs are one
  file, and the exe's names differ in case from the disc's.

## 1. The engine

Sources: Ghidra output in `analysis/pickup-exe/functions/`, and for every claim below
that involves x87 code, `unaff_` registers or stack arguments, the disassembly in
`analysis/pickup-exe/inventory/objdump.txt` (checked by hand). Constants, vtables, IIDs and
strings were read from the exe's bytes (image base 0x400000). Imports: `DSOUND.dll` ordinal 1
(IAT 0x43d2a4, thunk 0x43c8f0) = `DirectSoundCreate`; `_ftol` 0x43c9c0 (truncates toward zero);
`operator new` 0x43c9b6, `operator delete` 0x43c9aa.

The 54 known starts in the range are 0x408590 … 0x40a610. 0x40a610 is not sound code: it is
the `Driver` constructor (vtable 0x43d624, AI driver base). 0x4088d0 is a 55th, vtable-only
function (base slot 0), and it has no entry in known-starts.

### 1.1 Classes and layouts

Object graph: **SoundDevice** → list of **SampleGroup**s (+0x7c) → each group holds a list of
**Sample**s (one loaded WAV, one static DirectSound buffer) and a list of name entries. Each
**SoundBuffer** (a playing voice) sits in two lists at once: the device's list (+0x78) and its
sample's list (sample +0x0c).

#### Vtables (read from .rdata)

| Slot | Base 0x43d59c | 2D 0x43d5d4 | 3D 0x43d5fc | Meaning |
|---:|---|---|---|---|
| 0 | 0x4088d0 (returns NULL, `ret 8`) | 0x40a4e0 | 0x40a4e0 | `CreateBuffer(Sample*, bool want3D)` → SoundBuffer* |
| 1 | 0x4086f0 (returns true) | 0x40a020 | 0x40a240 | `Init(HWND)` → bool |
| 2 | 0x408700 | 0x40a1c0 | 0x40a1c0 | `Shutdown()` |
| 3 | 0x4088e0 | 0x40a200 | 0x40a540 | `Update()` (per frame) → bool |
| 4 | 0x408970 | same | same | `SetMasterVolume(float)` → +0x0c, dirty +0x5c |
| 5 | 0x408990 | same | same | `SetMasterPitch(float)` → +0x10, dirty +0x5d |
| 6 | 0x4089b0 | same | same | `SetListenerPosition(const CcPosition*)` → +0x14, dirty +0x5e |
| 7 | 0x408a30 | same | same | `SetListenerVelocity(const vec3*)` → +0x50, dirty +0x60 |
| 8 | 0x408a00 | same | same | `SetListenerOrientation(const CcMatrixRot*)` → +0x24, dirty +0x5f |
| 9 | 0x4087c0 | same | same | `NewSampleGroup()` → SampleGroup* |

No destructor slot. The game destroys the device with the non-virtual 0x408620 followed by
`operator delete`. The base vtable is followed by data used as constants: 0x43d5c8 = double
2.0, 0x43d5d0 = float 0.1.

#### SoundDevice (base ctor 0x408590; 2D = 0x88 bytes, ctor 0x40a000; 3D = 0x8c bytes, ctor 0x40a220)

| Off | Type | Init | Meaning |
|---|---|---|---|
| +0x00 | vtable | | 0x43d59c / 0x43d5d4 / 0x43d5fc |
| +0x04 | u8 | 0 | unknown (never read in range) |
| +0x05 | u8 | 0 (2D) / 1 (3D) | **is3D**: selects secondary-buffer caps, the 3D QI and the 3D path |
| +0x06 | u8 | 0 | unknown |
| +0x08 | ptr | ctor arg | owner (the Game object) |
| +0x0c | float | 1.0 | master volume (multiplies every buffer's volume) |
| +0x10 | float | 1.0 | master pitch (multiplies every buffer's frequency) |
| +0x14 | CcPosition (16 B) | 0 | listener position x,y,z (+0x20 = 4th float, copied but never compared) |
| +0x24 | CcMatrixRot (0x2c B) | `Reset()` | listener orientation. Row 0 (+0x24..+0x2c) is used as the "right" axis for 2D panning, row 1 (+0x30..+0x38) as "top", row 2 (+0x3c..+0x44) as "front" |
| +0x50 | vec3 | 0 | listener velocity |
| +0x5c | u8 | 0 | dirty: master volume |
| +0x5d | u8 | 0 | dirty: master pitch |
| +0x5e | u8 | 0 | dirty: listener position |
| +0x5f | u8 | 0 | dirty: listener orientation |
| +0x60 | u8 | 0 | dirty: listener velocity |
| +0x64 | u32 | **1** | next buffer id |
| +0x68 | i32 | 0 | live non-3D buffer count (see the bug in 0x409880) |
| +0x6c | i32 | 0 | live 3D buffer count |
| +0x70 | u32 | 0 | 3D only: `DSCAPS.dwFreeHw3DStaticBuffers` |
| +0x74 | u32 | 0 | 3D only: `DSCAPS.dwFreeHwMixingStaticBuffers` |
| +0x78 | SoundBuffer* | 0 | buffer list head (next +0x04, prev +0x08; new buffers go at the head) |
| +0x7c | SampleGroup* | 0 | group list head (next +0x04, prev +0x08; new groups go at the head) |
| +0x80 | IDirectSound* | 0 | |
| +0x84 | IDirectSoundBuffer* | 0 | primary buffer |
| +0x88 | IDirectSound3DListener* | **not initialised by the ctor** | 3D device only |

A heuristic search (every access within 4 instructions of a load of `game+0x12f0`) found no
reads of +0x68..+0x74 outside the range. Whether anything uses them is unverified.

#### SampleGroup (0x14 bytes, created by 0x4087c0)

| Off | Meaning |
|---|---|
| +0x00 | device |
| +0x04 / +0x08 | next / prev in the device's group list (+0x7c) |
| +0x0c | name-entry list head |
| +0x10 | sample list head (samples' +0x04 next, +0x08 prev) |

#### Name entry (0x10 bytes, created by 0x408be0; not 0x14 bytes)

| Off | Meaning |
|---|---|
| +0x00 | next |
| +0x04 | prev |
| +0x08 | group |
| +0x0c | `_strdup` of the `vsprintf`-formatted name (freed with `free`) |

The only caller is 0x4087c0, which adds `"."` (0x441100). Duplicates are skipped (`_stricmp`)
and new entries go at the tail. Nothing in the range reads the list. It looks like a search-path
list whose lookup code is gone (inferred).

#### Sample (0x28 bytes, created by 0x408c90)

| Off | Meaning |
|---|---|
| +0x00 | group |
| +0x04 / +0x08 | next / prev in the group's sample list |
| +0x0c | SoundBuffer list head (buffers' +0x10 next, +0x14 prev) |
| +0x10 | device (copied from `group->device` by 0x408de0) |
| +0x14 | IDirectSoundBuffer* holding the whole PCM (static buffer). NULL with sound off or if `CreateSoundBuffer` failed |
| +0x18 | heap copy of the file path |
| +0x1c | PCM data size in bytes (`data` chunk) |
| +0x20 | `nSamplesPerSec` from `fmt ` (base for the frequency) |
| +0x24 | `FILE*` while loading (0 afterwards) |

A sample has no vtable. The "slot 0" calls in 0x409320–0x409590 are
`sample->device->vtbl[0](sample, want3D)`, which means `SoundDevice::CreateBuffer`.

#### SoundBuffer (0x60 bytes, ctor 0x409740(sample, want3D), dtor 0x409880)

| Off | Type | Init | Meaning |
|---|---|---|---|
| +0x00 | device | | |
| +0x04 / +0x08 | | | next / prev in device list (+0x78) |
| +0x0c | Sample* | | owner sample |
| +0x10 / +0x14 | | | next / prev in sample's list |
| +0x18 | u32 | 0, then id | id. 0x40a4e0 sets it from `device+0x64` and post-increments. Ids start at 1 and are never reused. 0 means "no sound" |
| +0x1c | u8 | arg | want3D (caller asked for a positional sound) |
| +0x1d | u8 | | is3D = want3D AND device+0x05 (real DirectSound3D voice) |
| +0x1e | u8 | 0 | borrowed: +0x20 is the sample's own buffer, not a duplicate (dtor Stops it instead of Releasing it) |
| +0x20 | IDirectSoundBuffer* | | the voice |
| +0x24 | IDirectSound3DBuffer* | 0 | QI'd for **every** buffer on a 3D device, 2D ones too |
| +0x28 | u8 | 0 | loop |
| +0x2c | float | 1.0 | volume 0..1 |
| +0x30 | float | 1.0 | pitch (frequency multiplier) |
| +0x34 | float | **10.0** | min distance |
| +0x38 | float | **100.0** | max distance |
| +0x3c | CcPosition | 0 | position x,y,z (+0x48 = 4th float, copied, not compared) |
| +0x4c | vec3 | 0 | velocity |
| +0x58 | u8 | 0 | "hold": skip rewind and keep alive when stopped. **No code in the exe writes a non-zero value** (searched all byte writes to `[reg+0x58]`), so it is effectively always 0 |
| +0x59 | u8 | 0 | stopped because the computed frequency was < 100 Hz (kept alive, resumes when the frequency rises again) |
| +0x5a | u8 | 0 | play pending (Play is issued in the next update) |
| +0x5b | u8 | 1 after ctor | dirty: volume |
| +0x5c | u8 | 1 | dirty: pitch |
| +0x5d | u8 | 1 | dirty: min/max distance |
| +0x5e | u8 | 1 | dirty: position |
| +0x5f | u8 | 1 | dirty: velocity |

All setters compare against the stored value and set the dirty flag only on a change. The x87
`fcomp`/`test ah,0x44`/`jnp` pattern means "branch if equal". Every setter is a no-op when the
buffer or its DirectSound buffer (+0x20) is NULL.

### 1.2 Functions

Convention: `this` = ECX (thiscall, MSVC). Stack-argument bytes come from `ret N`.

#### SoundDevice

| Addr | Size | Signature | What it does | Callers |
|---|---:|---|---|---|
| 0x408590 | 140 | ctor(Game*) | Initialises the fields above, CcPosition ctor at +0x14, CcMatrixRot::Reset at +0x24, id counter = 1 | 0x40a000, 0x40a220 |
| 0x40a000 | 29 | 2D ctor(Game*) | base ctor, vtbl 0x43d5d4, +5 = 0 | game 0x412bb3 |
| 0x40a220 | 29 | 3D ctor(Game*) | base ctor, vtbl 0x43d5fc, +5 = 1 | game 0x412b67 |
| 0x408620 | 197 | dtor body (fastcall) | Resets vtbl to base. For each group: frees names (0x408a90), Unloads+unlinks+deletes samples, deletes the group. Then deletes all buffers. **Does not Release DirectSound objects** | game 0x412b91, 0x414051 |
| 0x4086f0 | 5 | base Init(HWND) | returns true | 0x40a020, 0x40a240 |
| 0x408700 | 190 | base Shutdown | same as 0x408620 without the vtbl reset | 0x40a1c0 |
| 0x40a1c0 | 63 | 2D/3D Shutdown | Releases primary (+0x84) then IDirectSound (+0x80), zeroes both, then 0x408700. **Never Releases the listener +0x88**. It Releases IDirectSound *before* the secondary buffers (0x408700 Releases them afterwards). Whether that is safe on DirectSound is unverified | slot 2, called inside both Inits |
| 0x4088d0 | 5 | base CreateBuffer(Sample*, bool) | returns NULL | slot 0 |
| 0x40a4e0 | 87 | 2D/3D CreateBuffer(Sample*, bool want3D), `ret 8` | NULL if `sample+0x14` is NULL (no id consumed). Otherwise `new 0x60`, ctor 0x409740, `id = this->+0x64++`. If `new` fails it writes the id to address 0x18 (null-pointer write, never seen) | slot 0, via 0x409320..0x409590 |
| 0x4087c0 | 133 | NewSampleGroup() | `new 0x14`, adds name `"."`, links at the head of +0x7c | slot 9 (game 0x412c16 → game+0x1180) |
| 0x408850 | 35 | FindBuffer(id), `ret 4` | walks +0x78 for `buf+0x18 == id` | game 0x436810 |
| 0x408880 | 20 | NextBuffer(prev), `ret 4` | prev ? prev+4 : +0x78 | debug overlay 0x416800 |
| 0x4088a0 | 37 | DeleteAllBuffers() | deletes every buffer (dtor 0x409880) | game 0x419a44/5b/72/86 |
| 0x4088e0 | 133 | base Update() → bool | false if +0x80 or +0x84 is NULL. Otherwise for each buffer: `buf->Update()` (0x409910), then delete it if +0x20 is NULL, or if +0x58 == 0 and +0x59 == 0 and (`GetStatus` fails or `!(status & DSBSTATUS_PLAYING)`). Clears +0x5c and +0x5d. Returns true | 0x40a200, 0x40a540 |
| 0x40a200 | 29 | 2D Update() | 0x4088e0, then clears +0x5e/+0x5f/+0x60 | slot 3 |
| 0x40a540 | 205 | 3D Update() | 0x4088e0 (returns early if false), then the listener calls (1.3), clears +0x5e..+0x60, `CommitDeferredSettings` **every frame** | slot 3, end of 0x40a240 |
| 0x408970 / 0x408990 | 28 / 28 | Set master volume / pitch (float), `ret 4` | store and set dirty only if changed. Master volume is not clamped | slots 4/5 (game 0x412c0b sets the volume right after creation from `0x40f350(game+0x74)`) |
| 0x4089b0 | 72 | SetListenerPosition(CcPosition*), `ret 4` | compares x,y,z and copies 4 floats | slot 6 |
| 0x408a00 | 42 | SetListenerOrientation(CcMatrixRot*), `ret 4` | uses `CcMatrixRot::operator==` (Cc.dll). If different, copies 11 dwords to +0x24 | slot 8 |
| 0x408a30 | 66 | SetListenerVelocity(vec3*), `ret 4` | | slot 7 |
| 0x408a80 | 12 | CheckHR(const char* what, HRESULT hr), `ret 8` | returns `hr == 0`. The message is unused (logging stripped from the release build) | 23 sites in 0x40a020/0x40a240/0x40a540 |
| 0x40a020 | 408 | 2D Init(HWND), `ret 4` | 1.5 | slot 1 |
| 0x40a240 | 666 | 3D Init(HWND), `ret 4` | 1.5 | slot 1 |

#### SampleGroup / name entries

| Addr | Size | Signature | What it does | Callers |
|---|---:|---|---|---|
| 0x408be0 | 170 | cdecl AddName(group, fmt, ...) | `vsprintf` into 1024 B, skips it if `_stricmp` finds a match, else appends an entry | 0x4087c0 |
| 0x408a90 | 75 | name entry unlink (fastcall) | unlinks and frees the string. Minor bug: it zeroes `prev` before copying it into `next->prev` | 0x408620, 0x408700 |
| 0x408ae0 | 256 | group dtor body (fastcall) | frees names, Unloads+unlinks+deletes samples, unlinks the group from the device (caller deletes the group) | game 0x4138fc, 0x429a02, 0x4328c3 |

#### Sample

| Addr | Size | Signature | What it does | Callers |
|---|---:|---|---|---|
| 0x408c90 | 226 | cdecl `Sample* LoadSample(group, fmt, ...)` | `vsprintf` path, `new 0x28`, zero, link to group (0x408de0), load the WAV (0x408e60). On failure: Unload, unlink, delete, return NULL | 20 game sites (0x427da0 general sounds, 0x429931.., 0x423441, 0x432c03) |
| 0x408de0 | 89 | SetGroup(group), `ret 4` | unlinks from the old group; if group≠0, links at the head of `group+0x10` and sets +0x10 = `group->device` | 0x408620, 0x408700, 0x408ae0, 0x408c90 ×2, 0x408d80 |
| 0x408d80 | 86 | dtor body (fastcall) | Unload (0x4092d0 inlined) + SetGroup(0) | 18 game sites |
| 0x4092d0 | 78 | Unload (fastcall) | deletes all its buffers, Releases +0x14, deletes the name, zeroes +0x18..+0x20 | 0x408620, 0x408700 |
| 0x408e60 | 1131 | `bool LoadWav(const char* path)`, `ret 4` | 1.4 | 0x408c90 |
| 0x408e40 / 0x408e50 | 4 / 4 | GetName (+0x18) / GetSize (+0x1c) | | debug overlay |
| 0x409710 | 39 | FindBuffer(id), `ret 4` | walks +0x0c (next +0x10); NULL-safe `this` | 15 game sites (0x433xxx, 0x436xxx: vehicle engine sounds) |
| 0x409320 | 39 | `u32 Create(bool want3D)`, `ret 4` | CreateBuffer only (no Play). Returns the id or 0 | game 0x433517, 0x4364cb |
| 0x409350 | 54 | `u32 Play(bool loop, bool want3D)`, `ret 8` | CreateBuffer(want3D); loop → +0x28; +0x5a = 1 | 21 game sites |
| 0x409390 | 171 | `u32 Play2D(float vol, float pitch, bool loop)`, `ret 0xc` | 2D buffer; volume clamped 0..1 (see note), pitch, play | game 0x407348, 0x41709f |
| 0x409440 | 126 | `u32 Play3D(const CcPosition*, bool loop)`, `ret 8` | 3D buffer, position, play | 6 game sites |
| 0x4094c0 | 205 | `u32 Play3D(pos, const vec3* vel, bool loop)`, `ret 0xc` | + velocity | game 0x436663 |
| 0x409590 | 376 | `u32 Play3D(pos, vel, float min, float max, float vol, float pitch, bool loop)`, `ret 0x1c` | all parameters. Ghidra mislabels pos/vel as `unaff_EBX`/`unaff_retaddr`. They are stack args 1–2 | game 0x436604, 0x436736, 0x4369b7 |

Volume clamp quirk (0x409390, 0x409590, 0x409df0): a value > 1.0 is stored as 1.0 and a value
< 0 as 0.0, **without setting dirty +0x5b**. Only an in-range change sets it. A new buffer
has all dirty flags set by its ctor, so this only matters for later changes. Constants: 1.0 at
0x43d550, 0.0 at 0x43d520.

#### SoundBuffer

| Addr | Size | Signature | What it does | Callers |
|---|---:|---|---|---|
| 0x409740 | 313 | ctor(Sample*, bool want3D), `ret 8` | links into the sample's and the device's lists. If the device has IDirectSound: if the sample has no other buffers, **borrows** the sample's own buffer (+0x1e = 1); else `DuplicateSoundBuffer`. On a 3D device it QIs `IID_IDirectSound3DBuffer` into +0x24. `SetVolume(-9999)` (0xffffd8f1, not -10000). Increments device +0x6c (is3D) or +0x68. Sets dirty +0x5b..+0x5f | 0x40a4e0 |
| 0x409880 | 143 | dtor body (fastcall) | unlinks from both lists, Releases +0x24, then Stops (borrowed) or Releases +0x20. **Bug:** the +0x68/+0x6c decrement only runs when the buffer is the device-list head (inside the `prev == NULL` branch, 0x4098c8–0x4098e2), so the counts only ever grow | 9 sites in range |
| 0x409910 | 1138 | Update() (fastcall) | 1.3 | 0x4088e0 |
| 0x409d90 | 36 | `bool Play(bool loop)`, `ret 4` | +0x28 = loop, +0x5a = 1 | game 0x43367a, 0x436578 |
| 0x409dc0 | 43 | `Pause(bool resume)`, `ret 4` | immediate (not deferred). resume: `Play(0,0,0)`, **no LOOPING flag even for looped sounds**. Otherwise `Stop()` (tail jump). After a Stop, the next device update deletes the buffer (+0x58 is never set) | 6 game sites |
| 0x409df0 | 95 | SetVolume(float), `ret 4` | clamp 0..1 (quirk above), dirty +0x5b | game 0x4367a4 |
| 0x409e50 | 39 | SetPitch(float), `ret 4` | dirty +0x5c | 4 game sites |
| 0x409e80 | 60 | SetMinMax(float min, float max), `ret 8` | dirty +0x5d | 2 |
| 0x409ec0 | 83 | SetPosition(CcPosition*), `ret 4` | dirty +0x5e | 6 |
| 0x409f20 | 77 | SetVelocity(vec3*), `ret 4` | dirty +0x5f | 6 |
| 0x409f70 | 65 | `bool IsPlaying()` | true if +0x58 or +0x59 is set; else `GetStatus` & DSBSTATUS_PLAYING; false on error or NULL | debug overlay only |
| 0x409fc0 | 45 | `u32 PlayCursor()` | `GetCurrentPosition(&play, NULL)`; 0 on failure | debug overlay only |
| 0x409ff0 | 11 | `Sample* GetSample()` | +0x0c | debug overlay |

Debug overlay 0x416800 (enabled by `game+0x12f7`): for each buffer it prints
`"%s (%d/%d) %s"` (0x442c2c) using IsPlaying, sample size, play cursor and name.

### 1.3 DirectSound calls

Vtable slots: IDirectSound 3 CreateSoundBuffer, 4 GetCaps, 5 DuplicateSoundBuffer,
6 SetCooperativeLevel, 9 SetSpeakerConfig. IDirectSoundBuffer 2 Release, 4 GetCurrentPosition,
9 GetStatus, 11 Lock, 12 Play, 13 SetCurrentPosition, 14 SetFormat, 15 SetVolume, 16 SetPan,
17 SetFrequency, 18 Stop, 19 Unlock, 20 Restore. IDirectSound3DBuffer 16 SetMaxDistance,
17 SetMinDistance, 18 SetMode, 19 SetPosition, 20 SetVelocity. IDirectSound3DListener
11 SetDistanceFactor, 12 SetDopplerFactor, 13 SetOrientation, 14 SetPosition, 15 SetRolloffFactor,
16 SetVelocity, 17 CommitDeferredSettings. IIDs: 0x43dc88 = {279AFA86-4981-11CE-A521-0020AF0BE560}
IID_IDirectSound3DBuffer; 0x43dc98 = {279AFA84-…} IID_IDirectSound3DListener.

#### Buffer creation

| Where | Call | Arguments |
|---|---|---|
| 0x4091b3 | IDirectSound::CreateSoundBuffer | DSBUFFERDESC: **2D device** `dwSize=0x14`, `dwFlags=0xE2` = STATIC\|CTRLFREQUENCY\|CTRLPAN\|CTRLVOLUME. **3D device** `dwSize=0x24`, `dwFlags=0x600B2` = STATIC\|CTRL3D\|CTRLFREQUENCY\|CTRLVOLUME\|MUTE3DATMAXDISTANCE\|LOCDEFER (no CTRLPAN), `guid3DAlgorithm` = GUID_NULL (default). `dwBufferBytes` = data size, `lpwfxFormat` = the file's fmt |
| 0x409821 | IDirectSound::DuplicateSoundBuffer | (sample+0x14, &buf+0x20), when the sample already has a live buffer |
| 0x40983a | IDirectSoundBuffer::QueryInterface | IID_IDirectSound3DBuffer → +0x24, on any 3D device |
| 0x409848 | SetVolume | −9999 |

#### Per-buffer update 0x409910 (called once per frame per buffer, before the delete check)

1. +0x20 NULL → return.
2. If pending (+0x5a) and !+0x58: `Stop()`, `SetCurrentPosition(0)`. A Play request on a playing
   buffer therefore restarts it from the beginning.
3. **is3D (+0x1d)**: on dirty flags, IDirectSound3DBuffer `SetPosition(x,y,z, DS3D_DEFERRED)`
   (+0x5e), `SetVelocity` (+0x5f), `SetMinDistance(+0x34)` + `SetMaxDistance(+0x38)` (+0x5d),
   all deferred. If +0x5b or device +0x5c: `SetVolume(V)`. Clears +0x5b, +0x5d..+0x5f.
4. **2D, want3D (+0x1c) — panning emulation on the 2D device.** Runs if device +0x5e/+0x5f/+0x5c
   or buffer +0x5e/+0x5d/+0x5b is dirty. Velocity is ignored (no Doppler). `d = pos − listenerPos`,
   `dist = sqrt(dx²+dy²+dz²)` (x87, 80-bit intermediate, stored as float).
   - `dist <= min`: `SetVolume(V)`
   - `dist > max`: `SetVolume(-10000)`
   - otherwise: `SetVolume(_ftol(V + (dist-min)/(max-min) * (-10000 - V)))`. This is linear in
     hundredths of dB from V at min to −10000 at max (0x409b44–0x409b77).
   - Pan: if `dist > 0.1` (0x43d5d0): `c = (dx*R[0]+dy*R[1]+dz*R[2]) / dist` with R = listener
     matrix row 0 (+0x24,+0x28,+0x2c); `p = _ftol(-1000 * log2(1 - c²))` (−1000.0 at 0x43d498,
     2.0 at 0x43d5c8), clamped to ≤ 10000; `SetPan(c > 0 ? p : -p)`. If `dist <= 0.1`:
     `SetPan(0)`. Edge case: |c| ≥ 1 gives log2(0 or negative) → inf/NaN → `_ftol` returns
     0x80000000, which passes the signed clamp, so SetPan gets an invalid value (DirectSound
     would reject it; unverified at runtime).
5. **2D, plain**: if +0x5b or device +0x5c: `SetVolume(V)`.
6. Frequency, if +0x5c or device +0x5d:
   `f = _ftol((float)sample.nSamplesPerSec * device.masterPitch * buf.pitch)` (`fild`, two `fmul`).
   If `f < 100` (unsigned): `Stop()`, +0x59 = 1. Else `SetFrequency(min(f, 100000))`, then
   `+0x5a |= +0x59`, +0x59 = 0 (resumes from where it stopped, with no rewind that frame).
7. If pending and +0x59 == 0: on a 3D buffer `SetMode(DS3DMODE_NORMAL, DEFERRED)`; on a 2D buffer
   that has a 3D interface (2D sound on the 3D device) `SetMode(DS3DMODE_DISABLE, DEFERRED)`. Then
   `SetFrequency(0)` (DSBFREQUENCY_ORIGINAL) and set +0x5c/+0x5b again, so **the first frame after
   Play runs at the file's native rate** and the real pitch is applied at the next update. Then
   `Play(0, 0, (loop ? DSBPLAY_LOOPING : 0) | (is3D ? DSBPLAY_TERMINATEBY_DISTANCE 0x10 : 0))`.
   While Play returns DSERR_BUFFERLOST (0x88780096): `Restore()` and retry, with no retry limit
   (a possible endless loop if Restore keeps failing, unverified). Clears +0x5a and +0x58.

**Volume conversion V** (identical code at 0x4099af, 0x409a82, 0x409b01, 0x409c4b):
`v = device.masterVolume * buf.volume`; if `v <= 0` → −10000; else
`V = _ftol(ln(v) * 1000.0)` (`fldln2; fyl2x` = ln, × 1000.0 at 0x43d490), then clamp at −10000,
then `min(V, 0)`. This is **1000·ln(v)**, not the textbook 2000·log10(v) (= 868.6·ln v).
Example: v = 0.5 → −693, not −602. Ghidra's `log2(...)` is the fyl2x instruction. The real
function is ln.

#### Listener (3D device)

| Where | Call | Arguments |
|---|---|---|
| 0x40a447 | primary->QueryInterface | IID_IDirectSound3DListener → +0x88 |
| 0x40a47c | SetRolloffFactor | 1.0, DS3D_DEFERRED |
| 0x40a498 | SetDopplerFactor | 1.0, DEFERRED |
| 0x40a4b4 | SetDistanceFactor | 1.0, DEFERRED (1 game unit = 1 metre) |
| 0x40a540 | SetPosition | (+0x14,+0x18,+0x1c, DEFERRED) if +0x5e |
| | SetOrientation | front (+0x3c,+0x40,+0x44), top (+0x30,+0x34,+0x38), DEFERRED, if +0x5f |
| | SetVelocity | (+0x50,+0x54,+0x58, DEFERRED) if +0x60 |
| | CommitDeferredSettings | unconditionally, after all buffer updates |

No coordinate conversion: game vectors go to DirectSound (left-handed) unchanged. Whether the
game's axes match is unverified.

### 1.4 WAV loader 0x408e60 (`Sample::LoadWav(path)`)

- `fopen(path, "rb")` (0x441104), FILE* kept in +0x24. No error strings and no logging.
- The first 4 bytes must be `RIFF`. It skips the RIFF size. The next 4 must be `WAVE`. Otherwise
  it closes the file and returns false. Fourccs are assembled big-endian from **signed** chars
  (`movsx`), which is fine for ASCII.
- Chunk walk until `ftell >= file size` (computed with `fseek(END)` on every iteration):
  read id + size, next = `pos + size + 8`. **No RIFF pad byte for odd sizes** (an odd-sized chunk
  before `data` would misalign the walk). Unknown chunks are skipped.
  - `fmt ` with size ≥ 14: reads exactly **18 bytes** into a WAVEFORMATEX, then sets
    `cbSize = 18` (should be 0; DirectSound ignores cbSize for PCM). `wFormatTag` is not checked.
    Anything DirectSound accepts (PCM 8/16-bit, any rate or channel count) works. Others fail in
    CreateSoundBuffer.
  - `data`: `new size`, `fread` all of it. A second `data` chunk leaks the first.
- `fclose`. No `data` chunk → false. (No `fmt ` chunk → zero format → CreateSoundBuffer fails, see below.)
- Unloads any previous content (buffers, +0x14, name).
- If the device has a primary buffer (+0x84 ≠ 0): CreateSoundBuffer (1.3). **On failure it
  returns true** (0x4091c7 `mov al,1`), leaving a sample with no buffer and no name/size/rate.
  Every Play on it then returns id 0. Otherwise `Lock(0, size, &p1,&n1,&p2,&n2, 0)`, copies `n1`
  bytes (`rep movsd/movsb`), `Unlock(p1,n1,p2,n2)`. A Lock or Unlock failure Releases the buffer
  and returns false.
- Deletes the PCM copy (the game keeps no samples in RAM). Stores the path copy (+0x18),
  data size (+0x1c) and nSamplesPerSec (+0x20). Returns true.
- With no primary buffer (sound off) it still parses the file, records name/size/rate and returns true.

### 1.5 Device creation and "Sound - Off"

Game init 0x412490 (asm 0x412b4c–0x412c1b):
1. `new 0x8c` → 3D ctor 0x40a220 → `Init(game+0x2c)` (HWND) via slot 1.
2. If that fails: 0x408620 + delete, then `new 0x88` → 2D ctor 0x40a000 → `Init(hwnd)`.
3. The console log (0x4147e0) says `"Sound - Using 3D"` (0x442768), `"Sound - Using 2D"`
   (0x442788) or `"Sound - Off"` (0x44277c). There is **no user option**: 3D is always tried
   first and 2D is the fallback.
4. "Off" is the **failed 2D object, kept** as `game+0x12f0` (the base class is never
   instantiated on its own). Its +0x80/+0x84 are NULL, so Update returns false at once, samples
   load without a buffer, CreateBuffer returns NULL, all Play* return id 0, and the counter does
   not advance.
5. Then `SetMasterVolume(0x40f350(game+0x74))` (slot 4; the meaning of the value is unverified)
   and `NewSampleGroup()` → `game+0x1180`.

**2D Init 0x40a020** (each HRESULT goes through 0x408a80 with a `SoundDevice2D::…` string):
Shutdown; `DirectSoundCreate(NULL, &+0x80, NULL)` (fail → false, without Shutdown);
`SetCooperativeLevel(hwnd, DSSCL_EXCLUSIVE=3)`, and if that fails `DSSCL_PRIORITY=2`
(both fail → Shutdown, false); `SetSpeakerConfig(0x140004)` = STEREO + GEOMETRY_WIDE (20°),
result ignored; primary `CreateSoundBuffer({dwSize 0x14, DSBCAPS_PRIMARYBUFFER})` (fail →
Shutdown, false); `SetFormat` PCM **2 ch, 22050 Hz, 16-bit** (avg 88200, align 4, cbSize 18),
result ignored; `primary->Play(0,0,DSBPLAY_LOOPING)`, result ignored; true.

**3D Init 0x40a240**: Shutdown; DirectSoundCreate; `GetCaps` (DSCAPS dwSize 0x60, fail →
Shutdown, false) and stores `dwFreeHw3DStaticBuffers` → +0x70 and `dwFreeHwMixingStaticBuffers`
→ +0x74; cooperative level EXCLUSIVE then PRIORITY (strings `SetCopperativeLevel` [sic] /
`SetCooperativeLevel`); `SetSpeakerConfig(5)` = DSSPEAKER_SURROUND, ignored; primary
`{dwSize 0x24, PRIMARYBUFFER|CTRL3D (0x11)}`; the same 22050/16/stereo SetFormat; Play LOOPING;
QI listener (fail → Shutdown, false); rolloff/doppler/distance factors 1.0 (deferred); then
calls its own Update (slot 3), which commits the settings; true. So 3D fails mainly when GetCaps,
the CTRL3D primary or the listener QI fail. Note that `SetSpeakerConfig` changes a system-wide
setting (DirectSound documentation; its effect on XP is unverified).

### 1.6 Nondeterminism and timing

- **Buffer lifetime depends on real time.** 0x4088e0 deletes a buffer as soon as `GetStatus`
  stops reporting PLAYING. That depends on the audio clock, not the frame count, so at a given
  frame `FindBuffer(id)` (0x408850/0x409710, used by vehicle code such as 0x436810 and
  0x433xxx) may or may not find a one-shot sound. If game code creates a new buffer when the
  lookup fails, the **id counter (+0x64) advances at timing-dependent moments**, so ids differ
  between runs (inferred from the call pattern; the vehicle callers were not traced).
- A buffer created with 0x409320 (no Play) is deleted at the next device update unless Play is
  requested first, because GetStatus reports "not playing".
- A Pause(false) (0x409dc0) is a real Stop, and the buffer is deleted at the next update.
- Frequencies below 100 Hz stop the voice (+0x59) and keep it alive. That path is deterministic
  given the inputs.
- `GetCurrentPosition` is only read by the debug overlay. `IsPlaying` (0x409f70) is only called
  there in this exe.
- 3D buffers use DSBCAPS_LOCDEFER + DSBPLAY_TERMINATEBY_DISTANCE: hardware voice allocation and
  termination depend on the sound card (+0x70/+0x74 record the free hardware voices, but no
  reader was found).
- Sound-off, 2D and 3D devices produce different id streams (no ids at all when sound is off).
  Any game logic keyed on ids or on "buffer found" therefore differs by audio hardware.
- Float math: distances and dot products use x87 80-bit intermediates, then `_ftol`
  truncation. A port must truncate (not round) to match volume, pan and frequency integers.

## 2. How the game uses it

### 2.1 Every call site in src/game

#### 2.1.1 Game-wide samples (game +0x165c..+0x1690, loaded by 0x427da0)

| Port file:line | Original | Sample (field → WAV) | Call and parameters | Condition |
|---|---|---|---|---|
| gamemodes.h:333 | 0x405bd0 Delivery Express frame | +0x165c timeblip | 0x409350(0,0): 2D one-shot | race clock's whole seconds `s` in 1..10, once per new second (+0x1120 remembers); not on a network client (return at gamemodes.h:323) |
| gamemodes.h:455 | 0x406960 Thunder Race frame | +0x165c timeblip | 0x409350(0,0) | the bomb holder is the local player's car (0x433e20) and its bomb time `s` < 11 s, once per new second |
| render.h:420 | 0x406ce0 Thunder Race render | +0x1680 boom | 0x409390(vol 1.0, pitch 1.0, loop 0): 2D | the holder's bomb time < 1 s (100,000 ticks), once per bomb (+0x1158; reset at gamemodes.h:353 and :436). Every machine, whoever holds it |
| player.h:390 | 0x41d470 game message, case 2 | +0x1660 Menu\chat | 0x409350(0,0) | a chat line arrives from a known player |
| player.h:586 | 0x41d470 game message, case 20 | +0x1670 Package | 0x409350(0,0) | a new package from the host (network clients) |
| package.h:506 | 0x406600 Delivery Express new package | +0x1670 Package | 0x409350(0,0) | a package of a random type spawned (not when a type name is given) |
| vehicle.h:238 (Env `collide_sound`, called from src/vehicle/collide.h:120/124) | 0x438e10 car on-collide | +0x1668 Pickup | local player's car: 0x409350(0,0) 2D; any other car: 0x409440(car position, loop 0) 3D | a car collects a package (capacity allows) |
| vehicle.h:238 (collide.h:133/137) | 0x438e10 | +0x1668 Pickup | as above | a car takes a boost item |
| package.h:456 | 0x42b6c0 package message 0x15 | +0x1668 Pickup | 0x409440(package position, 0): 3D | "picked up by car" message (network peers) |
| package.cpp:169 | 0x42bc80 prop (AnimatedProp) message 0x15 | +0x1668 Pickup | 0x409440(prop position, 0): 3D | the prop/boost taken message |
| package.h:370 | 0x42b0c0 package update | +0x166c Deliver | 0x409350(0,0) 2D | delivered at the drop point by the local player's car |
| package.h:373 | 0x42b0c0 | +0x166c Deliver | 0x409440(package position, 0) 3D | delivered by any other car |
| package.h:444 | 0x42b6c0 message 0x16 | +0x166c Deliver | 0x409440(package position, 0) 3D | "delivered" message (non-special package) |
| startup.cpp:705 | 0x414090 WM_CHAR | +0x166c Deliver | 0x409350(0,0) | a password typed: viagem, futebol, turismo, cinema, gaivota, internet, gugugames, copa, filme, showpoints, showlines (startup.cpp:661-702); played with its 3 s message |
| vehicle.h:1087-1095 | 0x435ee0 car slot 4, step 3 | +0x1664 horny | 0x409590(pos, vel, 10, 50, vol 1, pitch 1, loop 0) | horn flag +0x15b (2.4) |
| vehicle.h:1100-1112 | 0x435ee0 step 4 | +0x1678 **Refuling** | 0x4094c0(pos, vel, loop 1) | refuelling flag +0x15e (2.4) |
| vehicle.h:1115-1135 | 0x435ee0 step 5 | +0x167c **skidhard** | 0x409590(pos, vel, 50, 200, 1, 1, loop 1), then volume/pitch | skid intensity +0x14c > 0 (2.4) |
| vehicle.h:1138-1172 | 0x435ee0 step 6 | +0x1684 / +0x1688 / +0x168c / +0x1690 wcrashs / wcrashh / vcrashs / vcrashh | 0x409590(pos, zero velocity, 25, 50, vol, pitch, 0) | peak wall speed +0x1134 / peak impulse +0x1138 (2.4) |
| vehicle.h:1550 | 0x435ee0 step 9 (0x437f89..) | +0x1674 LowFuel | 0x409350(0,0) 2D | fuel < 10 (2.4) |
| vehicle.cpp:17-19 | 0x433710 car destructor | +0x1678, +0x167c, +0x1664 | 0x409dc0(buf, 0): Stop | always, for the car's refuel, skid, horn buffers |
| vehicle.h:349 | 0x433db0 horn on | +0x1664 | 0x409710 lookup only | the horn is not sent again while it plays |

#### 2.1.2 Per-vehicle-type sample (engine)

| Port file:line | Original | Sample | Call | Condition |
|---|---|---|---|---|
| content.h:98 | 0x432660 VehicleType ctor | type +0x40 = a sound object (device slot 9) | | every type found by the Vehicles\ scan |
| content.h:211 | 0x432930 VehicleType load | type +0x44 = `Vehicles\%s\%s.wav` (folder, stem) | 0x408c90 | first time the type is loaded |
| vehicle.h:582-593 | 0x432d10 car ctor | type +0x44 | 0x409320(want3D 1) → id at car +0x1108; pos (car position), vel (+0x120c), pitch 0.3, distances 50..200, 0x409d90(loop 1) = play | every car (players, AI, attract demo) |
| vehicle.h:1063-1078 | 0x435ee0 step 2 | type +0x44 | update or restart (2.4) | every render frame |
| vehicle.cpp:15-16 | 0x433710 | type +0x44 | Stop | car deleted |
| content.h:146-148 | 0x432870 VehicleType dtor | type +0x40 freed (0x408ae0: its samples too) | | |

#### 2.1.3 Menus (each Menu has its own sound object)

| Port file:line | Original | Sample | Call | Condition |
|---|---|---|---|---|
| menu.h:358-367 | 0x4298b0 Menu ctor | menu +0x5c = device slot 9; +0x78 Menu\Select, +0x7c Menu\Enter, +0x80 Menu\Exit, +0x84 Menu\Error | 0x408c90 | every menu built (menu.cpp:156-161 `new_menu`); 15 menus at game +0x98..+0xd0, so each menu WAV is loaded once per menu |
| menu.h:494 / 511 | 0x429fb0 up / 0x42a030 down | Error | menu.h:127 `play` = 0x409350(0,0) | the cursor cannot move (the item's object moved it back to itself) |
| menu.h:499 / 516 | 0x429fb0 / 0x42a030 | Select | 0x409350(0,0) | the cursor moved to another item |
| menu.h:525 / 550 | 0x42a0b0 right / left (inlined in 0x429c20) | Select | 0x409350(0,0) | the item's side-sound flag (+0x22) is set (after its action ran) |
| menu.h:543 (`go`) via 568/570/580/581 | 0x429c20 key | Enter (Return, keypad Enter) / Exit (Escape) | 0x409350(0,0) | the item's enter flag +0x20 / back flag +0x21 (defaults 1, 1, side 0: menu.h:155-157; per action `flags(item, enter, back, side)` menu.cpp:468; e.g. volume items 0/1/1, opponents count side 0 at its limit: menu.cpp:1488-1510) |
| menu.h:384-388 | 0x4299d0 Menu delete | the menu's sound object freed (0x408ae0) | | |

#### 2.1.4 Frontend video sound

| Port file:line | Original | Sample | Call | Condition |
|---|---|---|---|---|
| menu.cpp:1392 | 0x4204b0 menu action case 22 (car, Enter) | game +0x1298 = `Vehicles\%s\%s.avs` (0x442f54) into game +0x1180 | 0x408c90 | only after the car's `.avi` opened (menu.cpp:1374-1385) |
| frontend.cpp:426 | 0x417060 frontend render state 1 | +0x1298 | 0x409390(1.0, 1.0, loop 0): 2D | first frame of that video (+0x12a0/+0x12a4 = -1) |
| modes.h:41 | 0x4296c0 | +0x1298 freed (0x408d80) | | video closed: input.h:939, frontend.cpp:462, menu.cpp:1338, frame.h:54 |

The PT-BR disc has **no `.avi` or `.avs` files** (`find disc -iname '*.avi' -o -iname '*.avs'`
is empty), so on this disc +0x1298 is never loaded and frontend.cpp:426 never plays.

#### 2.1.5 Device-level calls

| Port file:line | Original | Call | Purpose |
|---|---|---|---|
| startup.cpp:446-462 | 0x412490 game init | 0x40a220 / 0x40a000, slots 1, 4, 9 | create the device (2.3.1) |
| render.cpp:546-550 | 0x414960 frame, step 9 | slots 6, 8, 5, 3 | listener, pause, update (2.3.3) |
| render.cpp:473-483 | 0x414960 step 6 | 0x408880, 0x409f70, 0x409fc0, 0x409ff0, 0x408e40, 0x408e50 | debug list "%s (%d/%d) %s" (name, play cursor, sample +0x1c, Playing/Stopped), toggled by Ctrl+S (input.h:908, 920 → +0x12f7) |
| menu.cpp:1592-1614 | 0x4204b0 menu action case 40 | slot 4 | effects volume +-0.1 |
| states.h:452-453 | menu item state | reads +0x0c | the volume bar |
| frame.h:81 → modes.h:24-29 | 0x419980 → 0x4088a0 | every buffer of the device freed | leaving state 3 (a race), any mode |
| startup.cpp:564, 581-592, 617-621 | 0x4134a0 game shutdown | slot +0x0c saved; samples, sound object, device freed | quit |

### 2.2 The 32 WAVs on the disc

All are PCM, mono, 16-bit (read with Python `wave`). Names in the exe differ in case from the
disc (`General\Pickup.wav` vs `General/pickup.wav`, `Menu\Select.wav` vs `Menu/select.wav`):
Windows does not care; a port on a case-sensitive file system must match names
case-insensitively.

| WAV (disc) | Rate | Length | Loaded at (string VA) | Field | Played where |
|---|---|---|---|---|---|
| General/timeblip.wav | 22050 | 0.02 s | 0x427da0 (0x4434a0) | game +0x165c | countdown beeps: gamemodes.h:333, 455 |
| Menu/chat.wav | 22050 | 0.89 s | 0x427da0 (0x443490) | game +0x1660 | chat message: player.h:390 |
| General/horny.wav | 22050 | 0.85 s | 0x427da0 (0x44347c) | game +0x1664 | horn: vehicle.h:1094 |
| General/pickup.wav | 22050 | 1.08 s | 0x427da0 (0x443468) | game +0x1668 | package collected, boost taken: vehicle.h:238/240, package.h:456, package.cpp:169 |
| General/deliver.wav | **44100** | 1.37 s | 0x427da0 (0x443454) | game +0x166c | delivery: package.h:370/373/444; passwords: startup.cpp:705 |
| General/package.wav | 22050 | 0.22 s | 0x427da0 (0x443440) | game +0x1670 | new package: package.h:506, player.h:586 |
| General/lowfuel.wav | 22050 | 0.54 s | 0x427da0 (0x44342c) | game +0x1674 | low fuel: vehicle.h:1550 |
| General/refuling.wav | 22050 | 2.10 s | 0x427da0 (0x443414) | game +0x1678 | refuelling loop: vehicle.h:1107 |
| General/skidhard.wav | 22050 | 1.04 s | 0x427da0 (0x4433fc) | game +0x167c | skid loop: vehicle.h:1120 |
| General/boom.wav | **44100** | 3.09 s | 0x427da0 (0x4433e8) | game +0x1680 | bomb about to go off: render.h:420 |
| General/wcrashs.wav | 22050 | 0.84 s | 0x427da0 (0x4433d4) | game +0x1684 | soft wall hit: vehicle.h:1147 |
| General/wcrashh.wav | 22050 | 1.20 s | 0x427da0 (0x4433c0) | game +0x1688 | hard wall hit: vehicle.h:1144 |
| General/vcrashs.wav | 22050 | 1.11 s | 0x427da0 (0x4433ac) | game +0x168c | soft impulse (car hit): vehicle.h:1155 |
| General/vcrashh.wav | 22050 | 1.22 s | 0x427da0 (0x443398) | game +0x1690 | hard impulse: vehicle.h:1152 |
| Menu/select.wav | 22050 | 0.10 s | 0x4298b0 (0x4434f4) | menu +0x78 | menu.h:499, 516, 525, 550 |
| Menu/enter.wav | 22050 | 0.33 s | 0x4298b0 (0x4434e4) | menu +0x7c | menu.h:543 (Return) |
| Menu/exit.wav | 22050 | 0.09 s | 0x4298b0 (0x4434d4) | menu +0x80 | menu.h:543 (Escape) |
| Menu/error.wav | 22050 | 0.67 s | 0x4298b0 (0x4434c4) | menu +0x84 | menu.h:494, 511 |
| Vehicles/Cars/City.wav | 22050 | 0.91 s | 0x432930 (0x443a58 `Vehicles\%s\%s.wav`) | type +0x44 | engine loop: vehicle.h:582-592, 1063-1078 |
| Vehicles/Cars/Company.wav | 22050 | 0.91 s | same | type +0x44 | same |
| Vehicles/Cars/Family.wav | 22050 | 0.91 s | same | type +0x44 | same |
| Vehicles/Cars/Mini.wav | 22050 | 0.91 s | same | type +0x44 | same |
| Vehicles/Cars/Pop.wav | 22050 | 0.91 s | same | type +0x44 | same |
| Vehicles/Cars/Sport.wav | 22050 | 0.91 s | same | type +0x44 | same |
| Vehicles/Cars/Truck.wav | 22050 | 0.91 s | same | type +0x44 | same |
| Vehicles/Cars/Utility.wav | 22050 | 0.91 s | same | type +0x44 | same |
| Vehicles/Cars/Van.wav | 22050 | 0.91 s | same | type +0x44 | same |
| Vehicles/buss/bus.wav | 22050 | 0.91 s | same (folder `buss`, stem `bus`; the "turismo" password) | type +0x44 | same |
| General/bomb.wav | 22050 | 2.05 s | **never loaded** | | |
| General/empty.wav | 22050 | 1.57 s | **never loaded** | | |
| General/money.wav | 22050 | 3.23 s | **never loaded** | | |
| General/skidsoft.wav | 22050 | 1.02 s | **never loaded** | | |

- The 10 engine WAVs are byte-identical (one MD5, bd89e9a7...): every car sounds the same,
  only the pitch formula's inputs (gear ratios from the .vcfg) differ.
- No string in Pickup.exe or the disc's DLLs names bomb, empty, money or skidsoft (`strings`
  search); they are leftovers. Thunder Race's bomb uses boom.wav (and timeblip).
- Loaded names missing from the disc: only `Vehicles\%s\%s.avs` (the car preview's sound;
  there are no .avi files either, so it is never asked for). Every other name exists.
- Each menu loads its own copy of the four menu WAVs (2.1.3). The general sounds are
  loaded once into the game's sound object +0x1180 (startup.cpp:514, after the menus).

### 2.3 Device, settings, listener, stop/free

#### 2.3.1 Creation (0x412490, startup.cpp:446-462)

1. `operator new(0x8c)` + 0x40a220: SoundDevice3D (+0x05 = 1). Slot 1 (0x40a240) with the
   window: shutdown, base init, `DirectSoundCreate` (dsound ordinal 1), `GetCaps`,
   `SetCooperativeLevel` (a second try on failure), `SetSpeakerConfig`, a primary buffer
   (`CreateSoundBuffer`, `SetFormat`, `Play` looping), its IDirectSound3DListener with
   rolloff 1.0, Doppler 1.0, distance factor 1.0. Log "Sound - Using 3D" (0x442768).
2. If slot 1 fails: the 3D device is destroyed (0x408620), `operator new(0x88)` + 0x40a000:
   SoundDevice2D, slot 1 (0x40a020). Log "Sound - Using 2D" (0x442788) or, if that fails
   too, "Sound - Off" (0x44277c). **The device object stays** either way; with no
   IDirectSound (+0x80) no sample gets a DirectSound buffer, and every play returns 0.
3. Slot 4 (master volume) = settings +0x28 (`config_get_28_0x40f350`), which the loader
   copies from PickupExpress.cfg header +0x88, "effects volume" (settings.cpp:175,
   docs/formats/pickupexpress-cfg.md:45).
4. Slot 9: the game's sound object at +0x1180 (general sounds and the .avs).

There is no command-line switch or setting to choose 2D: it is 3D whenever the 3D init
works. Natively (platform_stubs.cpp, "the sound device") slot 1 always fails, so the port
logs "Sound - Off".

2D vs 3D per buffer: a buffer is truly 3D only when the device is 3D and the call asked for
3D (+0x1d = device +0x05 AND +0x1c). On the 3D device such a buffer gets an
IDirectSound3DBuffer: `SetPosition`, `SetVelocity` (Doppler), `SetMinDistance`,
`SetMaxDistance` (0x409910 tail). On the 2D device, a "3D" request is simulated in 0x409910:
the distance to the listener (device +0x14..+0x1c) decides the volume (full within min
distance, silent, -10000, beyond max, attenuated between) and a pan from the listener's
rotation (device +0x24..). The exact attenuation and pan formulas are **unverified** (Ghidra
loses the x87 stack there).

#### 2.3.2 Settings

| Setting | Where | Effect |
|---|---|---|
| Effects volume, cfg +0x88 (settings +0x28) | startup.cpp:461 read; startup.cpp:564 written back from device +0x0c at quit | master volume, multiplies every buffer's volume |
| Menu action case 40 (menu.cpp:1592-1614) | code 4 (right): +0x0c + 0.1 (0x43d5d0), at most 1.0; code 3 (left): - 0.1, at least 0.0; code 8: the bar (states.h:452) | slot 4; all buffers re-levelled on the next update (device +0x5c) |
| CD volume, cfg +0x8c | menu case 41 (menu.cpp:1616), the mixer's CD line | not the sound device (milestone 6) |

#### 2.3.3 Listener update (0x414960 step 9, render.cpp:538-550)

Every rendered frame, after the bodies' slot 4 (so after all the cars' sound passes):
slot 6 = the camera's world position with its room; slot 8 = the camera's world rotation
(first 11 dwords of the SRT); slot 5 = 0.0 when paused (+0x161c) else 1.0; slot 3 = update.
The listener velocity (slot 7) is never set: it stays 0. The whole frame function does
nothing while the window is inactive or the device is not ready (render.cpp:402), so no
sound updates happen then (playing buffers keep playing).

#### 2.3.4 Pause

Slot 5 sets device +0x10, which is **a global pitch factor, not a volume** (0x409cb0:
`fild sample+0x20; fmul device+0x10; fmul buffer+0x30`). At 0.0 every buffer's frequency is
below 100 Hz, so 0x409910 `Stop`s it and marks it halted (+0x59), which keeps it alive (the
free test in 0x4088e0 skips halted buffers). Back at 1.0 the buffers are played again from
where they stopped. The comment "volume 0 when paused" in render.cpp:395 is therefore
inexact. Pause = +0x161c, set by: the in-race menu (input.h:1123, 1143) and the P key
(input.h:1150), **never in a network game** (+0x2a4 == 2), where sounds keep playing.

#### 2.3.5 Stop and free

| When | What | Port |
|---|---|---|
| A car is deleted (race end, Thunder Race bomb, restart) | its engine, refuel, skid and horn buffers `Stop`ped (freed by the next update); the crash buffer is left to finish | vehicle.cpp:12-19 (0x433710) |
| Leaving state 3 (any race mode, to the menus or results) | every buffer of the device freed (0x4088a0: each 0x409880 = unlink, release the 3D buffer, Stop the sample's own buffer or release a duplicate) | frame.h:81, modes.h:24-29 |
| A menu deleted (rebuilt by `new_menu`, or quit) | its sound object and its four samples (0x408ae0 → 0x408d80 each) | menu.h:384-388 |
| Car preview video closed | +0x1298 sample freed | modes.h:41 (0x4296c0) |
| Vehicle type deleted (quit) | its sound object and engine sample | content.h:146-148 |
| Quit (0x4134a0 shutdown) | the 14 general samples, sound object +0x1180, then the device (0x408620 + delete) | startup.cpp:581-592, 617-621 |
| A one-shot ends | freed by the device's next update | 0x4088e0 |

Nothing stops the countdown, delivery or menu one-shots early; pause halts everything.

### 2.4 The car's sound pass (slot 4, 0x435ee0, vehicle.h:1059-1174, 1536-1557)

Runs for every body of the town in every rendered frame (render.cpp:429-431), so for every
car, AI included. Car fields used (docs/game/vehicle.md): +0x1108 engine buffer id, +0x110c
refuel id, +0x1110 skid id, +0x1114 crash id, +0x1118 horn id; `position(buf)` = the car's
slot 6 (CcPosition), `velocity(buf)` = slot 11.

**Step 2, engine (0x436420..0x43657d), sample = the type's +0x44, id +0x1108.**
- Created in the car ctor (vehicle.h:582-592, 0x432d10): 0x409320(sample, 3D) gives the id;
  position, velocity (+0x120c), pitch 0.3, distances 50..200, then 0x409d90(loop 1), which
  starts it. Volume is never set: 1.0 (times the master volume).
- Each pass, found: pitch = `engine_pitch`, position, velocity.
- Not found (stopped or freed, e.g. after 0x4088a0, or no buffer): recreated the same way
  but with the pitch already computed; with no sound device this retries every frame.
- `engine_pitch` (vehicle.h:966-976, 0x43643d / 0x436517): with the shift timer +0x140 = 0,
  `|forward speed +0x148| / gear ratio +0x138 x 0.02 + 0.3`; while shifting (+0x140 counts
  down from 40,000 ticks), `|speed| / previous ratio +0x13c x (+0x140 x 1e-5) x 0.05 + 0.3`
  (0x43dc7c = 0.05), which starts at the old gear's pitch and slides to 0.3 (idle) during the
  0.4 s shift. Pitch 0.3 at rest = the WAV at 0.3 x 22050 Hz.

**Step 3, horn (0x43657d..0x436616), game +0x1664 horny.wav, id +0x1118.**
- Found (playing): position and velocity follow the car; +0x15b cleared.
- Else if +0x15b: 0x409590(pos, vel, dmin 10, dmax 50, volume 1, pitch 1, loop 0), +0x15b
  cleared. One-shot; holding the key does not loop it, it can sound again once it ends.
- +0x15b is set by 0x433db0 (Space: input.h:1182; AI when it closes on a body faster than
  4.167 with its horn timer at 0: ai.h:440-443) unless the horn is already playing, which
  also sends message 3 to the host and everyone; peers set +0x15b on message 3
  (vehicle.h:652-658, 0x4382c0).
- Natively and in our exe, `horn()` (input.h, ai.h) was `pux::vehicle::set_horn`, which only
  set +0x15b: no "already playing" test and no message 3, so a host never sent its computer
  drivers' horns (found in 7.4 replaying net4's host with our exe). Since 2026-12-04 every
  build calls `vehicle_horn_0x433db0` (vehicle.h).

**Step 4, refuelling (0x436616..0x4366ca), game +0x1678 Refuling.wav, id +0x110c.**
- While +0x15e (set by the car update when within 5 m of a pump and actually buying fuel this
  step: src/vehicle/update.h:399-421): found → position and velocity; not found →
  0x4094c0(pos, vel, loop 1), 3D looping with the default distances 10..100, volume 1,
  pitch 1 (the second 0x409710 lookup's result is unused, as the original).
- +0x15e clear and found: 0x409dc0(buf, 0) = Stop. The port's comments call this "the skid
  sound" (vehicle.h:991, 1098): **it is the refuel sound**.

**Step 5, skid (0x4366ca..0x436800), game +0x167c skidhard.wav, id +0x1110.**
- While the skid intensity sum +0x14c > 0 (summed over the wheels' slip, src/vehicle/wheels.h:97,
  322-328): if not found, 0x409590(pos, vel, 50, 200, volume 1, pitch 1, loop 1). Then each
  pass: volume = `+0x14c x 0.5`, 1.0 when above 1; pitch = `(+0x14c - 2) x 0.02 + 1`
  (0x43d760, 0x43d930, 0x43d550); position, velocity.
- +0x14c <= 0 and found: Stop. The port's comments call this "the scrape sound" (vehicle.h:993,
  1114): **it is the tyre skid**.

**Step 6, crash (0x436800..0x4369c2), one per car at a time, id +0x1114.**
- Only when `0x408850(device, +0x1114)` finds nothing (the previous crash sound ended).
- Pitch = `1 + (rand() - 0x3fff) x 1e-5`, clamped to 0.9..1.1 (rand() is called every time,
  even when nothing plays: it advances the CRT's sequence).
- Peak wall-impact speed +0x1134 (src/vehicle/collide.h:274-275): > 20 → wcrashh, volume
  `(s - 15) x 0.1`; > 7.5 → wcrashs, `(s - 6) x 0.1`.
- Else peak impulse +0x1138 (ApplyImpulse, src/vehicle/slots.h:190-197; car-car contact,
  inferred from the "v" names): > 20000 → vcrashh, `(j - 10000) x 5e-5`; > 10000 →
  vcrashs, `(j - 5000) x 1e-4`.
- Volume clamped to 0..1; 0x409590(sample, the car's position, velocity 0, dmin 25, dmax 50,
  volume, pitch, loop 0).
- +0x1134 and +0x1138 are cleared every pass whether or not a sound played, so a hit during
  a playing crash sound is dropped.

**Step 9, low fuel (0x437f89..0x43829d), game +0x1674 LowFuel.wav.** Reached only when the
HUD is shown (+0x161d, vehicle.h:1177), for the camera's car (vehicle.h:1227), with the
town's gauge texture (vehicle.h:1430) and in Delivery Express (vehicle.h:1481). When fuel
+0x1128 < 10, the warning texture (record +0x34) exists and the car's game time +0x4c has an
odd whole second: the icon is drawn and, on the frame it appears (+0x15f was 0),
0x409350(0, 0) plays the 2D beep; +0x15f = 1. Otherwise +0x15f = 0. So one beep every 2 s.

### 2.5 Unverified (uses)

- The 2D device's distance attenuation and pan formulas for 3D requests (2.3.1).
- The primary buffer's format (0x40a240 / 0x40a020 build it on the stack; not decoded).
- That +0x1138 comes mainly from car-car hits (the impulse is kept for any ApplyImpulse).
- Network-only paths (player.h:390/586, package.h:444/456, package.cpp:169, the horn message)
  were read from the code, not observed.

## 3. For the port

| Step | What it needs from this map |
|---|---|
| 5.2 port the engine | the classes and fields of 1.1 (layouts) as they are (the game reads `game+0x12f0`'s fields and the buffers' ids); the functions of 1.2 one for one; every DirectSound call of 1.3 behind a DirectSound-shaped interface, with the same arguments, so the Windows backend can make the original's calls and a trace can compare them; the quirks kept (`1000·ln`, `_ftol` truncation, `SetFrequency(0)` on the first frame after Play, the volume clamp without the dirty flag, the counts that only grow, `SetVolume(-9999)`, the loader returning true when `CreateSoundBuffer` fails) |
| 5.3 Windows backend | real DirectSound (`DirectSoundCreate` is ordinal 1 of dsound.dll): our exe then makes the original's calls, and `pxrec`'s `GetStatus` and creation records (4.12) apply to it unchanged once it is hooked the same way |
| 5.4 native backend | an SDL3 mixer that behaves as DirectSound does for these calls: static mono buffers at their own rate, `SetFrequency` (100..100,000 Hz, 0 = the file's rate), `SetVolume` / `SetPan` in hundredths of a dB, looping, `GetStatus` from the voice's own playback position; for 3D voices DirectSound3D's model (inverse-distance rolloff from the min distance, muted beyond the max with `MUTE3DATMAXDISTANCE`, Doppler from the velocities, the listener's orientation); a 22,050 Hz stereo 16-bit primary as the original sets |
| 5.5 replays of our exe | the voices' lifetimes from the recording: `GetStatus` (and creation) fed back as `pxrec` does for the original |
| 5.6 volume | the master volume (device +0x0c, settings +0x28 from `PickupExpress.cfg` +0x88), the menu's action case 40 (±0.1, 0..1) |

Case-insensitive file names: a port on a case-sensitive file system must open
`General\Pickup.wav` as `General/pickup.wav` (the native game's `crt::fopen` already
matches names as Windows does: [game-port.md](../port/game-port.md)).

## 4. The port (5.2, 2026-12-02)

`src/game/sound.h` ports all 54 functions of the range from the assembly (two helpers,
`0x408a90` and `0x408be0`, inlined where they are called), with the original's classes and
fields as they are: the game reads them directly. `src/game/sound.cpp` gives the native
vtables and the names the game calls (`src/game/pending/platform.def`), and
`src/pxgame/subst/sound.inc` the 51 substitutes in the original's conventions.

- **DirectSound** goes through `com()` on the interfaces' vtables, on the objects
  `sys::ds_create` gives:
  - in the substitution build, the exe's `DirectSoundCreate` (import slot `0x43d2a4`), so
    `pxrec`'s hooks see our calls as the original's
  - in our standalone exe, nothing yet (5.3: dsound.dll)
  - natively, nothing yet (5.4: an emulation over SDL audio)

  Where there is none, `DirectSoundCreate` fails with `DSERR_NODRIVER` and the game runs
  with "Sound - Off", as before.
- **The x87 parts** are written with `X` (long double in the 32-bit builds, so
  bit-identical under the game's precision control): the volume `1000 · ln`, the 2D
  emulation's distance (the z difference kept unrounded, as in the original's x87 stack)
  and pan (`ln(1 − c²) / ln 2`, both through `fldln2; fyl2x`: `game/fpu.h` `ln`), the
  frequency, and `_ftol` truncation.
- **The quirks are kept**:
  - `SetFrequency(0)` before every Play
  - the volume clamps that set no dirty flag
  - the voice counts that only grow
  - `SetVolume(-9999)` on every new voice
  - the loader's `true` after a failed `CreateSoundBuffer`
  - a pending Play that first stops and rewinds the voice
- **Natively**, a `DSBUFFERDESC`'s `lpwfxFormat` is a 32-bit word, so the
  `WAVEFORMATEX` it points to is put in the arena (`sound_detail::Scratch`), not on the
  stack.

**Checked on XP** (`race7.pxr`, race6's script recorded with the sound status). The
original replayed it twice: alone, and with all 493 of our functions substituted (the
442 from before and these 51). Both runs had `PXDSLOG=1`.

| | Original alone | All 493 substituted |
|---|---|---|
| steps, forces, AI control blocks | 16,848 / 206,106 / 16,848, none differ | the same, none differ |
| `rand` values | 5,632, none differ | 5,632, none differ |
| buffers created | 95, as recorded | 95, as recorded |
| DirectSound calls (`pxds.log`) | 30,802 | **30,802, identical** (`diff`: no difference) |

So our engine makes exactly the original's DirectSound calls, with the same arguments
(volumes, pans, frequencies, positions, flags) in the same order, from
`DirectSoundCreate` through the 3D primary, the listener and every voice's per-frame
updates to their Stops and Releases. The log's first lines show the 3D path the VM takes:
GetCaps, the cooperative level 3 (exclusive), `SetSpeakerConfig(5)`, a 0x24-byte primary
(flags `0x11`) at 22,050 Hz 16-bit stereo, the listener with its three factors, then one
static buffer per sample (flags `0x600b2`) filled with one Lock and Unlock.

**Our standalone exe (5.3, 2026-12-02).** `sys::ds_create` is dsound.dll's
`DirectSoundCreate` (`src/pickup/defs/dsound.def`; imported by name, where the original
uses ordinal 1), so our `Pickup.exe` plays its sound through DirectSound with the engine
above. `pxrec` hooks that import by name, so the recorded buffer status and creations
apply to our exe as to the original. `race7.pxr` replayed on XP by the original and by our
exe (`refrep.bat` with `PXDSLOG=1`):

| | Original | Our exe |
|---|---|---|
| steps, forces | 16,848 / 206,106, none differ | the same, none differ |
| AI control blocks written back | 0 | **0** (2,447 to 2,896 while it was silent) |
| `rand` values | 5,632, none differ | 5,632, none differ |
| buffers created | 95 | 95 |
| DirectSound calls | 30,802 | **30,802, identical** |

That the sound is heard as in the original follows from the identical calls; it was not
listened to over VNC (the VM's sound card is VMware's emulated one).

## 5. The native backend (5.4, 2026-12-02)

Natively the game's DirectSound is emulated (`src/game/sys_sound.cpp`, as DirectInput is
in `sys.cpp`), and `src/game_main/main.cpp` plays the result through an SDL3 audio stream
(44,100 Hz stereo float). `pux_game` itself does not depend on SDL: its audio thread calls
`sys::sound_mix`.

**Listened to (2026-12-05, 10.1):** the user played the Windows build made by `install.cmd`
on the Windows 11 laptop (SDL's WASAPI output): the effects and the CD music right, no
distortion. Until then the native sound had only been measured.

The emulated objects are COM-shaped, in the arena (the game keeps their 32-bit words):
- the IDirectSound
- its buffers: the primary, and static secondary buffers whose duplicates share their data
- their IDirectSound3DBuffer interfaces
- the primary's IDirectSound3DListener

They implement every method the game calls (section 1.3); the other slots answer
`E_NOTIMPL`. `DirectSoundCreate` fails with `DSERR_NODRIVER` (so the game shows
"Sound - Off", as before) until the program has opened an output.

The mixing follows DirectSound's documented model. It is **not** measured against XP's
mixer:

| What | How |
|---|---|
| volume, pan | hundredths of a decibel: gain 10^(v/2000); a positive pan lowers the left channel, a negative one the right |
| frequency | 0 = the buffer's own rate; linear resampling to the output rate |
| play, stop | Stop pauses at the position; a one-shot that reaches its end stops and rewinds; GetStatus reports PLAYING (and LOOPING) |
| 3D distance | inverse-distance rolloff from the min distance (`min / (min + rolloff · (d − min))`), muted at the max distance (the game's buffers have `DSBCAPS_MUTE3DATMAXDISTANCE`) |
| 3D pan | the direction's component on the listener's right axis (top × front, left-handed), equal-power |
| Doppler | the source's and listener's velocities along the direction, speed of sound 343 units/s (distance factor 1), clamped to ×¼..×4. The game moves only the sources (cars' body velocities); the listener's velocity stays 0 |
| deferred settings | the game's 3D calls are all `DS3D_DEFERRED`: applied at `CommitDeferredSettings` (every frame) |
| the window's focus (10.9) | without it every buffer is muted: it keeps playing (its position moves, GetStatus says PLAYING) and is not heard; with the focus back it is heard from where it got to. The game's buffers have neither `DSBCAPS_GLOBALFOCUS` (0x8000) nor `DSBCAPS_STICKYFOCUS` (0x4000), which DirectSound's documentation says makes them inaudible while another window has the focus; the original on XP does so (10.9.3). The CD music (MCI, not DirectSound) keeps playing. `sys::sound_focus`, from the window's focus events (`src/game_main/run.inc`) |

The game's volumes, pans and frequencies are the original's exactly (sections 4 and the
port's identical DirectSound calls); only what DirectSound does with them is ours.

**Sound in native runs** (`PUX_SOUND`): on by default, **off with `PUX_HIDDEN`**. With
sound, the number of `rand` calls follows real playback time, as in the original (a car's
crash sound, [replay.md](../dev/replay.md)). So scripted, unattended runs stay silent and keep
the silent game's behaviour unless `PUX_SOUND=1` is given. Replays of the native game
taking the buffers' lifetimes from a recording were planned (5.5) but have nothing to act
on: `pux-game` has no replay of recordings (`pxrec` is for the Windows builds; native runs
follow the real clock), and its float physics drifts from a recording of the original
after a while anyway (decision B, `tests/vehicle_replay_check.cpp`). Where replays exist
(the original, our standalone exe) the recorded buffer status is fed back (sections 4 and
[replay.md](../dev/replay.md)). Closed that way on 2026-12-02.

**Checked** (2026-12-02, macOS):
- `race2.txt` hidden with `PUX_SOUND=1`, `SDL_AUDIO_DRIVER=dummy` (the mix pulled in real
  time, silently) and `PUX_SOUND_WAV`. The game says "Sound - Using 3D" and runs to the
  end.
- The 45 s WAV has the menu's short sounds, centred (−31 to −23 dB RMS per second), and
  the race's engines, louder (about −13 dB) with small left/right differences from the 3D
  pan. 211 of 3,952,640 samples clip, all in one second (a crash, likely).
- Not yet listened to, and the 2D device ("Sound - Using 2D", `SetPan` from the game's
  own panning) not exercised.

**The window's focus checked** (2026-12-11, 10.9, macOS): `pux-game-sound-check` (a
looping buffer: heard, muted without the focus with its position moving, heard again) and
`pux-game-cd-check` (the music heard without the focus). Then a race on the PT-BR disc
(`tools/native/express-end.txt` to frame 1700, then `2500 blur 10000`, `3500 quit`; hidden,
`PUX_SOUND=1`, `PUX_SOUND_WAV`), the mix's RMS per 2.5 s:

| Run | before the blur | the 10 s without the focus | after it |
|---|---|---|---|
| effects only (no music folder) | 8,614-9,624 | 0.0 (every sample 0) | 3,461 (the first window, partly before), then 8,230-10,541 |
| effects and the CD music (`PUX_MUSIC`) | 8,534-8,897 | 3,701-4,256 (the music alone) | 8,685-9,118 |

The original, listened to on the XP VM by the user the same day (10.9.3): without the focus
the music only, the effects back with it; the port does the same.

The game itself presents no frames without the focus (its active flag `+0x25`, cleared by
`WM_ACTIVATE`, skips the frame's rendering: `src/game/render.cpp`), so a script's `blur`
takes its length in milliseconds.

## 6. The volume setting (5.6, 2026-12-02)

The effects volume needed no new code. It was ported in milestone 4:
- **the menu** (Configurações → Volume do Som, action case 40, `menu.cpp`): Left −0.1
  (at least 0), Right +0.1 (at most 1.0), through the device's slot 4
- **start-up** sets it from the settings (`startup.cpp`: settings +0x28, `PickupExpress.cfg`
  +0x88)
- **quit** saves the device's +0x0c back

The sound engine (sections 4 and 5) turns it into every voice's
`SetVolume(_ftol(1000 · ln(master × volume)))`. Checked:

| Where | How | Result |
|---|---|---|
| XP, the original vs our exe | `volume1.pxr` (`tools/xp/scripts/volume1.txt`: four Lefts, 1.0 → 0.6, then race2's race), replayed by both with `PXDSLOG=1` | both replays exact (24,696 steps, 5,737 `rand`, 105 buffers); **33,034 DirectSound calls, identical**; the lowered level appears as `SetVolume(-510)` (`_ftol(1000 ln 0.6)`) 133 times |
| native, the menu | `menus1.txt` with three more Lefts instead of the Right, `PUX_SOUND_WAV` | the same menu sound peaks at 9623, 8527, 7444, 6387, 5349 for 1.0 … 0.6: DirectSound's 10^(1000 ln v / 2000) to the sample |
| native, saved and read back | the next run from that settings folder | its first sounds already at 0.6 (5349) |

The music volume (case 41) is the CD mixer line: [cd-music.md](cd-music.md) (milestone 6).

