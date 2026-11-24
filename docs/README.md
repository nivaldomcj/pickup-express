# PickUp Express — exploration notes

Research and reverse-engineering notes on **PickUp Express** (Unique Development
Studios, Sweden, 2000), its sequel **PickUp Express 2** (2001), and the Brazilian
release by **Gugu Games / SBT** (2002) known as "o jogo do Gugu".

| Doc | Contents |
|---|---|
| [archives.md](archives.md) | The 5 source ZIPs, disc images, how they were extracted, what's on each disc |
| [audio.md](audio.md) | CD-audio soundtrack rip and cross-disc comparison |
| [cheats.md](cheats.md) | The 9 secret passwords, confirmed in `Pickup.exe` |
| [re-feasibility.md](re-feasibility.md) | Binary analysis and plan for a cross-platform port + online multiplayer |
| [stack-research.md](stack-research.md) | Language/library options for the port and the recommended stack |

## Repo layout

```
*.zip                     original downloads (git-ignored)
extracted/<zip-name>/     unpacked ZIPs, track1.iso, disc/ file tree (git-ignored)
audio/<zip-name>/         ripped CD-audio tracks as WAV (git-ignored)
tools/                    helper scripts (bin2iso, audio rip, audio compare)
docs/                     these notes
docs/sources/             raw HTML saved from the Wayback Machine
```

## Tools

- `tools/bin2iso.py <raw.bin> <out.iso>` — converts a raw 2352-byte/sector data track
  (Mode 1 or Mode 2 XA) to a 2048-byte ISO.
- `tools/rip.py <cue> <outdir>` — rips every AUDIO track from a cue/bin to WAV via ffmpeg.
- `tools/cmp.py <ref.wav> <other.wav>...` — finds the sample offset between two rips
  and checks if the aligned audio is identical.
