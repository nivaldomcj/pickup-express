#!/usr/bin/env python3
"""cdtracks.py: the CD music's audio tracks from the player's disc image, as WAV files.

usage: python3 -I tools/cdtracks.py <image.cue | image.ccd> <out folder> [--check]

Writes <out folder>/TrackNN.wav (16-bit stereo 44,100 Hz, the disc's samples unchanged)
for every audio track, and prints each track's length as MCI reports it (mm:ss:ff,
75 frames a second). A track spans what the original game plays with MCI (MCI_PLAY from
track:00:00:00 to track:<length>): from its INDEX 01 to the next track's INDEX 01 (the
next track's pregap included), the last one to the disc's end (docs/game/cd-music.md,
"Track spans"). --check only prints the lengths.

Inputs:
  .cue  a cue sheet: FILE (BINARY little-endian, MOTOROLA big-endian, WAVE), TRACK
        (AUDIO, MODE1/2048, MODE1/2352, MODE2/2336, MODE2/2352, CDG), INDEX, PREGAP and
        POSTGAP (silence that is not in the files); one file or several.
  .ccd  a CloneCD control file beside its .img (raw 2,352-byte sectors from LBA 0): the
        TOC's track starts (points 1-99, data tracks by their control bit) and lead-out
        (point 0xa2).

Python standard library only; reads the image by path (run with python3 -I).
"""
import configparser
import os
import re
import sys
import wave

SECTOR = 2352       # an audio sector: 588 stereo 16-bit frames
SECTOR_FRAMES = 588
SECTOR_SIZES = {'AUDIO': 2352, 'CDG': 2448, 'MODE1/2048': 2048, 'MODE1/2352': 2352, 'MODE2/2336': 2336,
                'MODE2/2352': 2352, 'CDI/2336': 2336, 'CDI/2352': 2352}


def msf(text):
    m, s, f = (int(x) for x in text.split(':'))
    return (m * 60 + s) * 75 + f


def msf_text(sectors):
    return f'{sectors // 4500:02d}:{sectors // 75 % 60:02d}:{sectors % 75:02d}'


class Source:
    """A file of the image: sector reads (audio sectors as little-endian PCM)."""

    def __init__(self, path, kind):
        self.path, self.kind = path, kind
        if kind == 'WAVE':
            w = wave.open(path, 'rb')
            if (w.getnchannels(), w.getsampwidth(), w.getframerate()) != (2, 2, 44100):
                sys.exit(f'{path}: not 16-bit stereo 44,100 Hz')
            self.wave, self.size = w, w.getnframes() * 4
        else:
            self.wave, self.size = None, os.path.getsize(path)
            self.file = open(path, 'rb')

    def read(self, offset, n):
        if self.wave:
            self.wave.setpos(offset // 4)
            data = self.wave.readframes(n // 4)
        else:
            self.file.seek(offset)
            data = self.file.read(n)
        if self.kind == 'MOTOROLA':  # big-endian samples
            b = bytearray(data)
            b[0::2], b[1::2] = data[1::2], data[0::2]
            data = bytes(b)
        if len(data) < n:
            sys.exit(f'{self.path}: ends {n - len(data)} bytes early')
        return data


def from_cue(path):
    """The disc as segments (start sector, sectors, source or None for silence, byte
    offset, sector size) and the tracks (number, audio, INDEX 01 sector)."""
    base = os.path.dirname(path)
    files = []  # [source, [tracks]]
    track = None
    for line in open(path, encoding='latin-1'):
        line = line.strip()
        if m := re.match(r'FILE\s+"(.+)"\s+(\S+)', line) or re.match(r'FILE\s+(\S+)\s+(\S+)', line):
            kind = m.group(2).upper()
            if kind not in ('BINARY', 'MOTOROLA', 'WAVE'):
                sys.exit(f'{path}: FILE type {kind} not supported (BINARY, MOTOROLA, WAVE)')
            files.append([Source(os.path.join(base, m.group(1)), kind), []])
        elif m := re.match(r'TRACK\s+(\d+)\s+(\S+)', line):
            mode = m.group(2).upper()
            if mode not in SECTOR_SIZES:
                sys.exit(f'{path}: track mode {mode} not supported')
            track = {'n': int(m.group(1)), 'mode': mode, 'size': SECTOR_SIZES[mode], 'index': {}, 'pregap': 0, 'postgap': 0}
            files[-1][1].append(track)
        elif m := re.match(r'INDEX\s+(\d+)\s+(\S+)', line):
            track['index'][int(m.group(1))] = msf(m.group(2))
        elif m := re.match(r'PREGAP\s+(\S+)', line):
            track['pregap'] = msf(m.group(1))
        elif m := re.match(r'POSTGAP\s+(\S+)', line):
            track['postgap'] = msf(m.group(1))
    segments, tracks, disc = [], [], 0
    for source, ftracks in files:
        # Within a file, a track's sectors (of its size) start at its first index
        # (INDEX 00 when the file holds its pregap); the cue's times count sectors.
        byte, at, size = 0, 0, ftracks[0]['size'] if ftracks else SECTOR

        def take(upto):
            nonlocal byte, at, disc
            if upto > at:
                segments.append((disc, upto - at, source, byte, size))
                disc += upto - at
                byte += (upto - at) * size
                at = upto

        for t in ftracks:
            if 1 not in t['index']:
                sys.exit(f'{path}: track {t["n"]} has no INDEX 01')
            take(min(t['index'].values()))  # the previous track's sectors
            size = t['size']
            take(t['index'][1])  # this track's INDEX 00 part (its pregap in the file)
            if t['pregap']:  # PREGAP: silence not in the file
                segments.append((disc, t['pregap'], None, 0, SECTOR))
                disc += t['pregap']
            tracks.append((t['n'], t['mode'] == 'AUDIO', disc))
        rest = (source.size - byte) // size
        if rest > 0:
            segments.append((disc, rest, source, byte, size))
            disc += rest
        for t in ftracks:
            if t['postgap']:  # (after the file's last sectors: rare enough to place there)
                segments.append((disc, t['postgap'], None, 0, SECTOR))
                disc += t['postgap']
    return segments, tracks, disc


def from_ccd(path):
    img = os.path.splitext(path)[0] + '.img'
    if not os.path.exists(img):
        sys.exit(f'{img}: not found (the CloneCD image beside its .ccd)')
    cfg = configparser.ConfigParser(strict=False)
    cfg.read(path, encoding='latin-1')
    tracks, leadout = [], None
    for section in cfg.sections():
        if not section.lower().startswith('entry'):
            continue
        e = cfg[section]
        point, lba = int(e.get('Point'), 0), int(e.get('PLBA'))
        if point == 0xa2:
            leadout = lba
        elif 1 <= point <= 99:
            tracks.append((point, not int(e.get('Control', '0'), 0) & 4, lba))
    if leadout is None or not tracks:
        sys.exit(f'{path}: no track entries or lead-out in the TOC')
    tracks.sort()
    source = Source(img, 'BINARY')
    if source.size < leadout * SECTOR:
        sys.exit(f'{img}: {source.size} bytes, the TOC needs {leadout * SECTOR}')
    return [(0, leadout, source, 0, SECTOR)], tracks, leadout


def audio(segments, start, count):
    """The disc's sectors start .. start + count as PCM (silence where no file has them)."""
    out = bytearray()
    for seg_start, seg_len, source, byte, size in segments:
        lo, hi = max(start, seg_start), min(start + count, seg_start + seg_len)
        if lo >= hi:
            continue
        if source is None:
            out += bytes((hi - lo) * SECTOR)
        elif size != SECTOR:
            sys.exit('an audio track over sectors of another size (a data track?)')
        else:
            out += source.read(byte + (lo - seg_start) * SECTOR, (hi - lo) * SECTOR)
    if len(out) != count * SECTOR:
        sys.exit('the image does not cover a track')
    return bytes(out)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    check = '--check' in sys.argv
    if len(args) != (1 if check else 2):
        sys.exit(__doc__.split('\n\n')[1])
    image = args[0]
    segments, tracks, end = from_ccd(image) if image.lower().endswith('.ccd') else from_cue(image)
    if not check:
        os.makedirs(args[1], exist_ok=True)
    for i, (n, is_audio, start) in enumerate(tracks):
        stop = tracks[i + 1][2] if i + 1 < len(tracks) else end
        length = stop - start
        line = f'track {n}: {"audio" if is_audio else "data "} length {msf_text(length)} ({length} sectors)'
        if is_audio and not check:
            out = os.path.join(args[1], f'Track{n:02d}.wav')
            with wave.open(out, 'wb') as w:
                w.setnchannels(2)
                w.setsampwidth(2)
                w.setframerate(44100)
                w.writeframes(audio(segments, start, length))
            line += f' -> {out}'
        print(line)


if __name__ == '__main__':
    main()
