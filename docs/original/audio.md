# Soundtrack

The music is stored as standard CD-audio tracks (Red Book), so the discs play in a
normal CD player. Track 1 is game data. The official FAQ warned to keep the volume
down when playing the CD in a stereo, because track 1 is data, and said the CD has
to stay in the drive for music while playing.

## Rip

For the port the track files come from `tools/cdtracks.py` (no ffmpeg; cue sheets and
CloneCD images; identical samples: [cd-music.md](../game/cd-music.md#the-track-files-toolscdtrackspy-65-2026-12-03)).
`tools/rip.py` reads track boundaries from the cue sheet and pipes raw PCM
(16-bit LE, 44.1 kHz, stereo) into ffmpeg. Output: `audio/<zip-name>/Track NN.wav`.

| Disc | Tracks | Durations |
|---|---|---|
| `Pickup-Express_Win_SV_CD` (PUE1) | 02–07 | 304.2, 297.6, 289.2, 310.6, 267.3, 323.0 s |
| `Pickup-Express_Win_PT-BR_CD` | 02–07 | 306.2, 299.6, 291.2, 312.6, 269.3, 322.8 s |
| `PickUp-Express-2_Win_EN-SV_CD` (PUE2) | 02–06 | 304.2, 297.6, 289.2, 310.6, 269.3 s |

The PT-BR cue only marks a pregap on track 2, so its tracks 03–07 start with
about 2 s of inter-track silence.

## It's one soundtrack

`tools/cmp.py` aligned each track against the Swedish PUE1 rip:

- PUE2 is offset by **+1140 samples** (26 ms) and PT-BR by **+1903 samples** (43 ms)
  (PT-BR Track 07: +167). These are mastering/ripping offsets.
- After alignment, the audio is identical except for a few samples:

| Track | PUE2 vs SV | PT-BR vs SV |
|---|---|---|
| 03, 05 | identical | identical |
| 02, 04 | 1 sample | 471 samples |
| 06 | 160 samples | 160 samples, same positions |
| 07 | — | 539 samples |

(Out of about 12–14 million samples per track.) On Track 06 both other discs
disagree with SV at the same positions, so these are rip/read errors, not different
music.

Result: PUE1 shipped 6 songs, PUE2 reused the first 5, and the Brazilian release
used all 6. Best sources: the PUE2 rip for 02–06, and PT-BR or SV for 07.

## Composer

**Christian Björklund**, UDS's lead musician and sound designer from 1997 to 2003, wrote
all the music and the sound effects (checked 2026-12-06). The discs carry no credits; the
sources are his own pages:

- his portfolio, <https://qaw.se/games.html>: "Pickup Express / All music and sfx / Type:
  Car racing / Platform: PC / Developer: UDS / Publisher Addgames / Year: 2000";
- his CV, <https://qaw.se/cv.html>: "1997 - 2003 / Unique Development Studios (UDS),
  Norrköping / Lead Musician / Sound designer"; the same credit for other UDS games of the
  time (Ignition, Mall Maniacs, Airfix Dogfighter, Hot Wheels Micro Racers, Sno-Cross);
- Wikidata Q11881949 (the game) gives him as composer (P86 → Q123036421), without a
  reference;
- the YouTube upload "PickUp Express Soundtrack - Docks"
  (<https://www.youtube.com/watch?v=BaeVBrdx12g>) credits him, as seen in a search
  snippet only.

His credit names PUE1 (2000). PUE2 and the PT-BR release reuse PUE1's songs (above), so
the music is his on all three discs (inferred from that reuse; no source names PUE2).
MobyGames' credits page refuses automated requests and was not read.
