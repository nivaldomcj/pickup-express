# Disc inventory: PUE1 (SV), PUE2 (EN/SV), PT-BR

Every file type on the three game discs, what each is, and how the releases
differ. Source discs and extraction: [archives.md](archives.md). Tool:
`tools/inventory.py types|compare|magic`. Paths compared case-insensitively.

## File types

| Type | PUE1 SV | PUE2 | PT-BR | What | Doc / status |
|---|---|---|---|---|---|
| `.gti` | 691 | 797 | 830 | images, `GtIm` | [formats/gti.md](../formats/gti.md) — decoded |
| `.ccf` | 52 | 54 | 60 | scenes, `CcFf` | [formats/ccf.md](../formats/ccf.md) — decoded |
| `.wav` | 33 | 32 | 32 | sound effects, engine sounds (RIFF WAVE) | standard |
| `.ccm` | 13 | 15 | 15 | surface materials, text; **not read by the game** | [formats/ccm.md](../formats/ccm.md) — decoded |
| `.vcfg` | 11 | 10 | 10 | vehicle configs, magic `PEV7` | [formats/vcfg.md](../formats/vcfg.md) — layout decoded; physics fields named in milestone 3 |
| `.tcfg` | 9 | 11 | 11 | town variant config, magic `PET0` | [formats/tcfg.md](../formats/tcfg.md) — decoded |
| `.fnt` | 6 | 6 | 6 | bitmap fonts | [formats/fnt.md](../formats/fnt.md) — decoded |
| `.pnt` | – | 9 | 6 | pickup points: text, `pickup <null name>` + `allow pkg::pkg::…` | PT-BR: all five `town.pnt` are **empty**; package lists live in the `PKP1` null data of the `.ccf` |
| `.lang` | 1 | 2 | 1 | UI strings | [formats/lang.md](../formats/lang.md) — decoded |
| `.spn` | – | – | 12 | sponsor link `Open: <url>` | [formats/lang.md](../formats/lang.md#spn-pt-br-only) |
| `.avi` / `.avs` | 5 / 5 | 5 / 5 | – | car intro videos (103 MB) / their WAV soundtrack | `Vehicles\%s\%s.avi/.avs` still in the PT-BR exe, files dropped |
| `.tga` | – | 2 | 2 | font sources (`font150.tga`) | not loaded? |
| `.cab` | 1 | 59 | – | DirectX / IE / NT4 installers | not game data |
| `.dll`, `.exe` | | | | game, engine, renderer plugins, setup, DirectX/IE installers | |
| leftovers | | `.psd`, `.dir`, `.dat`, `.ini`, `.htm` | `.gti_old` 3, `.bak` 3, `font150_old.gti`, `Kopia av town.pnt` | developer files shipped by mistake | ignore |

Totals: PUE1 844 files / 237 MB, PUE2 1,036 / 380 MB, PT-BR 1,009 / 182 MB.

## What changed between releases

| Folder | PUE1 → PUE2 (same / changed / only PUE1 / only PUE2) | PUE2 → PT-BR (same / changed / only PUE2 / only PT-BR) |
|---|---|---|
| Towns | 428 / 53 / 1 / 121 | 269 / 85 / 248 / 263 |
| Vehicles | 81 / 9 / 5 / 2 | 3 / 0 / 89 / 70 |
| Packages | 33 / 8 / 64 / 69 | 10 / 11 / 89 / 104 |
| Posters | 0 / 32 / 0 / 0 | 0 / 32 / 0 / 0 |
| Characters | 9 / 0 / 16 / 15 | 18 / 0 / 6 / 6 |
| Menu | 32 / 11 / 0 / 1 | 28 / 14 / 2 / 4 |
| Fonts | 12 / 0 / 0 / 0 | 7 / 5 / 0 / 5 |
| General | 28 / 3 / 0 / 0 | 27 / 4 / 0 / 2 |
| Sponsors | – | 0 / 0 / 0 / 24 |

**Towns.** PUE1: Chinatown, Docks, Downtown, Suburb. PUE2 adds UpnDown. PT-BR renames
Suburb → **Country** and UpnDown → **UpnDownTown**. Variants (`.tcfg`): every town
has `-express` and `-bomb`; Downtown also `-stunt`.

**Vehicles.** PUE1/PUE2 ship a Toyota line-up in `Vehicles\Toyota\` (PUE1: Avensis,
Camry, Celica, Corolla, Hiace, Hilux, Land Cruiser, Prius, Yaris, Yaris Verso; PUE2
drops the Camry) plus the bus. **PT-BR removes the brand** but keeps the models,
in `Vehicles\Cars\` (matched by texture names and mesh sizes; the `.vcfg` files are byte-identical to PUE2's and still name the Toyota models):

| PT-BR | Model | PT-BR | Model |
|---|---|---|---|
| City | Corolla | Sport | Celica |
| Company | Prius | Truck | Hilux |
| Family | Avensis | Utility | Land Cruiser 100 |
| Mini | Yaris | Van | Hiace |
| Pop | Yaris Verso | `buss` → `bus` | bus |

The car videos are dropped too (the exe still has the `.avi`/`.avs` path strings).

**Packages** are product placement and change with every release: Swedish brands
(Aftonbladet, Polar, Heinz, Philips, Pippi, …) in PUE1/PUE2; PT-BR adds Brazilian
ones (Bob's as `hamburgarebob`, Banco Panamericano as `banco`, Varig Log as `velog`,
Monkey, Helix, Stimorol, …), most in three versions (`x`, `x2`, `x3`).

**Posters** (`skylt_1`…`skylt_31`, billboards in the towns) differ on every disc: the
localized ads. **Characters**: PUE1 has benny, cecil, kitty, penny, preacher, …; PUE2
Diana, Johnny, Silvio, Spike, Yio, …; PT-BR mixes both sets.

**Fonts** were edited in October 2002 for PT-BR (`font150`, `fontdel`, `minifont`,
with `.bak` copies), presumably for Portuguese accented characters.

**DirectX**: PUE1 ships DirectX 7 (`directx7\`), PUE2 DirectX 8.0 (EN/SV), PT-BR
DirectX 8.0/8.1 Brazilian installers (`DX80brz.exe`, `DX81brz.exe`, `DX81NTbrz.exe`).

## For the port

- Game data the port reads: `.gti`, `.ccf`, `.tcfg`, `.vcfg`, `.lang`, `.fnt`,
  `.wav`, `.spn`, CD-audio tracks, and the `.ccf` null data. Not needed: `.ccm`
  (baked into `.ccf`), `.pnt` on PT-BR (empty), leftovers, installers.
- Names differ by release (town and car folders, character sets), so the port should
  discover content from the disc the way the exe does (`Towns\*\*.tcfg`,
  `Vehicles\*\*.vcfg`, `Sponsors\*.gti`) rather than hard-code it.
