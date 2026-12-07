// CD music, 0x424fc0..0x425322 (docs/game/cd-music.md): the MCI "cdaudio" device
// opened with its time format and the mixer's CD volume control found, a
// track played, and the track resumed after a pause. Every call goes through
// sys:: (the exe's imports in the substitution build; natively and in our exe
// the stand-ins until milestone 6's emulation).
//
// The game's fields: +0x08 the MCI device id, +0x0c the track playing (0:
// none), +0x10 the disc's number of tracks, +0x14 the position saved by the
// pause (TMSF), +0x18 (byte) paused, +0x1c the mixer's CD volume control,
// +0x21 (byte) no CD audio (-disablemusic), +0x2c the window (MCI_NOTIFY).
//
// The MCI structures are filled as the original's: only the fields the flags
// read (the rest of its stack buffers is never initialised; ours are zeroed).
// TMSF positions are packed track | minutes << 8 | seconds << 16 | frames << 24;
// a track's length (MCI_STATUS_LENGTH with MCI_TRACK) comes back as MSF,
// minutes | seconds << 8 | frames << 16, so "the end of track t" is
// (length & 0xffffff) << 8 | t.
#pragma once

#include "game/core.h"
#include "game/exe.h"
#include "game/sys.h"

namespace pux::pue1::game {

struct Game;

namespace cd {
// mmsystem.h
constexpr u32 kOpen = 0x803, kClose = 0x804, kPlay = 0x806, kStop = 0x808, kSet = 0x80d, kStatus = 0x814;
constexpr u32 kWait = 0x2, kNotify = 0x1, kFrom = 0x4, kTo = 0x8, kOpenType = 0x2000, kSetTimeFormat = 0x400,
              kStatusItem = 0x100, kTrack = 0x10;
constexpr u32 kAllDevices = 0xffffffffu, kTimeFormatTmsf = 10;
constexpr u32 kItemLength = 1, kItemPosition = 2, kItemTracks = 3, kItemMode = 4;
constexpr u32 kComponentCompactDisc = 0x1005;  // MIXERLINE_COMPONENTTYPE_SRC_COMPACTDISC
constexpr u32 kControlVolume = 0x50030001;    // MIXERCONTROL_CONTROLTYPE_VOLUME
constexpr u32 kLineByComponent = 3, kControlsOneByType = 2;
// The end of track t, from its MSF length.
inline u32 track_end(u32 length_msf, u32 t) { return (length_msf & 0xffffff) << 8 | (t & 0xff); }
}  // namespace cd

// 0x424fc0: with CD audio (+0x21 clear): a device left open stopped and
// closed (all devices, MCI_WAIT), then "cdaudio" opened by type (the first CD
// drive), its time format TMSF (failing: closed again), the track, count and
// pause cleared, and the mixer's CD line (by component type) and its volume
// control (one, by type) looked up into +0x1c. False when a call fails (the
// device stays open after a mixer failure); true without CD audio.
inline bool cd_open_0x424fc0(Game* g) {
    if (at<u8>(g, 0x21)) return true;
    if (const u32 dev = at<u32>(g, 0x8)) {
        u32 generic[1] = {0};  // MCI_GENERIC_PARMS
        sys::mci_send_command(dev, cd::kStop, 0, generic);
        at<u32>(g, 0xc) = 0;
        at<u8>(g, 0x18) = 0;
    }
    if (at<u32>(g, 0x8)) sys::mci_send_command(cd::kAllDevices, cd::kClose, cd::kWait, nullptr);
    at<u32>(g, 0x8) = 0;
    at<u32>(g, 0x1c) = 0;
    u32 open[5] = {};  // MCI_OPEN_PARMS: callback, device id, device type, element, alias
    open[2] = pux::cc::ptr_bits(const_cast<char*>(exe::str(0x4430c8)));  // "cdaudio"
    if (sys::mci_send_command(0, cd::kOpen, cd::kOpenType, open)) return false;
    at<u32>(g, 0x8) = open[1];
    u32 set[3] = {0, cd::kTimeFormatTmsf, 0};  // MCI_SET_PARMS: callback, time format, audio
    if (sys::mci_send_command(open[1], cd::kSet, cd::kSetTimeFormat, set)) {
        sys::mci_send_command(at<u32>(g, 0x8), cd::kClose, 0, nullptr);
        at<u32>(g, 0x8) = 0;
        return false;
    }
    u32 line[0x2a] = {};  // MIXERLINEA (0xa8)
    at<u32>(g, 0xc) = 0;
    at<u32>(g, 0x10) = 0;
    at<u8>(g, 0x18) = 0;
    line[0] = 0xa8;
    line[6] = cd::kComponentCompactDisc;  // dwComponentType
    if (sys::mixer_get_line_info(0, line, cd::kLineByComponent)) return false;
    Scratch<0x94> control_buf;  // MIXERCONTROLA, its address a 32-bit field of MIXERLINECONTROLSA
    u8* control = control_buf.get();
    u32 controls[6] = {};  // MIXERLINECONTROLSA: size, line, control type, count, control size, controls
    at<u32>(control, 0) = 0x94;
    controls[4] = 0x94;
    controls[5] = pux::cc::ptr_bits(control);
    controls[0] = 0x18;
    controls[1] = line[3];  // dwLineID
    controls[2] = cd::kControlVolume;
    controls[3] = 1;
    if (sys::mixer_get_line_controls(0, controls, cd::kControlsOneByType)) return false;
    at<u32>(g, 0x1c) = at<u32>(control, 4);  // dwControlID
    return true;
}

// 0x425150 (track): with CD audio and the device open: the CD stopped (the
// track and pause cleared), the disc's number of tracks into +0x10, the
// track's length asked, then played from its start to its end (TMSF); the
// track into +0xc. False when the device is not open or a call fails; true
// without CD audio. (The game's frame restarts it when MCI reports it stopped.)
inline bool cd_play_0x425150(Game* g, u32 track) {
    if (at<u8>(g, 0x21)) return true;
    if (!at<u32>(g, 0x8)) return false;
    u32 generic[1] = {0};
    sys::mci_send_command(at<u32>(g, 0x8), cd::kStop, 0, generic);
    at<u32>(g, 0xc) = 0;
    at<u8>(g, 0x18) = 0;
    u32 status[4] = {0, 0, cd::kItemTracks, 0};  // MCI_STATUS_PARMS: callback, return, item, track
    if (sys::mci_send_command(at<u32>(g, 0x8), cd::kStatus, cd::kStatusItem, status)) return false;
    at<u32>(g, 0x10) = status[1];
    status[2] = cd::kItemLength;
    status[3] = track;
    if (sys::mci_send_command(at<u32>(g, 0x8), cd::kStatus, cd::kStatusItem | cd::kTrack, status)) return false;
    u32 play[3] = {0, track & 0xff, cd::track_end(status[1], track)};  // MCI_PLAY_PARMS: callback, from, to
    if (sys::mci_send_command(at<u32>(g, 0x8), cd::kPlay, cd::kFrom | cd::kTo, play)) return false;
    at<u32>(g, 0xc) = track;
    return true;
}

// 0x425270: after a pause (+0x18, its position +0x14 kept by the menu's
// pause), with CD audio and the device open: the paused track's length asked,
// then played from the saved position to the track's end, MCI_NOTIFY to the
// game's window; the track into +0xc. The pause is cleared first, whatever
// happens.
inline void cd_resume_0x425270(Game* g) {
    if (at<u8>(g, 0x21) || !at<u32>(g, 0x8) || !at<u8>(g, 0x18)) return;
    const u32 track = at<u8>(g, 0x14);
    at<u8>(g, 0x18) = 0;
    u32 status[4] = {0, 0, cd::kItemLength, track};
    if (sys::mci_send_command(at<u32>(g, 0x8), cd::kStatus, cd::kStatusItem | cd::kTrack, status)) return;
    u32 play[3] = {at<u32>(g, 0x2c), at<u32>(g, 0x14), cd::track_end(status[1], track)};
    if (sys::mci_send_command(at<u32>(g, 0x8), cd::kPlay, cd::kNotify | cd::kFrom | cd::kTo, play)) return;
    at<u32>(g, 0xc) = track;
}

}  // namespace pux::pue1::game
