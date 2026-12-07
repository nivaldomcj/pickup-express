# Source archives and discs

Five ZIPs downloaded from the web, kept in `originals/` (git-ignored). Each was
extracted to `extracted/<zip-name>/`.

| ZIP | Contents | Identification |
|---|---|---|
| `Pickup-Express_Win_SV_CD.zip` | BIN/CUE, 1 data + 6 audio tracks | **PickUp Express 1**, Swedish. Data track is Mode 2/2352 (XA). `PickUp.exe` built 2000-04-06. |
| `PickUp-Express-2_Win_EN-SV_CD.zip` | Split BINs + CUE, 1 data + 5 audio; `Covers/` scans | **PickUp Express 2**, English/Swedish. `Pickup2.exe` built 2001-10-24. |
| `Pickup-Express_Win_PT-BR_CD.zip` | BIN/CUE, 1 data + 6 audio | **Brazilian release** (Gugu Games). `Pickup.exe` built 2002-10-15. |
| `pickupexpress.zip` | CloneCD `.img/.ccd/.sub`, cover/CD scans, Internet Archive metadata | Internet Archive item `pickupexpress` (uploaded 2019-10-06). **Data track is byte-identical to the PT-BR CD.** |
| `PickUp-Express-2_Mod_Win_EN_2002-Toyota-Corolla.zip` | Folders `Corolla 2002/`, `Old Corolla/` | PUE2 car mod: `.ccf` (car config), `.vcfg`, `.wav` engine sound, `.gti` textures. |

PE build timestamps were read from the exe headers (`TimeDateStamp`).

## Extraction

The data tracks are raw 2352-byte sectors, which 7-Zip can't open directly.
`tools/bin2iso.py` strips the sync/header/ECC to make `extracted/*/track1.iso`;
7-Zip then unpacked those into `extracted/*/disc/`. All are ISO 9660 + Joliet:

| Disc | Volume ID | Volume size (sectors) |
|---|---|---|
| SV (PUE1) | `PICKUP_EXPRESS` | 116255 |
| PUE2 | `PUE2` | 186623 |
| PT-BR | `PICKUP_EXPRESS` | 89993 |

For development, a disc goes the same way (Python 3, 7-Zip; ffmpeg for the audio rip;
`extracted/` and `audio/` are git-ignored). The player's install does none of this:
`pux-install` reads the image itself ([install.md](../port/install.md)).

```bash
unzip originals/Pickup-Express_Win_PT-BR_CD.zip -d extracted/Pickup-Express_Win_PT-BR_CD
python3 tools/bin2iso.py extracted/Pickup-Express_Win_PT-BR_CD/PICKUP_EXPRESS.BIN \
                         extracted/Pickup-Express_Win_PT-BR_CD/track1.iso
7z x -oextracted/Pickup-Express_Win_PT-BR_CD/disc extracted/Pickup-Express_Win_PT-BR_CD/track1.iso
python3 tools/rip.py extracted/Pickup-Express_Win_PT-BR_CD/PICKUP_EXPRESS.CUE \
                     audio/Pickup-Express_Win_PT-BR_CD
```

## Disc layout

Full inventory and release-by-release differences: [disc-inventory.md](disc-inventory.md).

Common to all versions:

- `Pickup.exe` / `PickUp.exe` / `Pickup2.exe` — the game; `Setup.exe` + `autorun.inf` (`open=setup.exe`).
- Renderer plugins: `gt3DFX.dll`, `gtDirect3D.dll`, `gtSoftware.dll`
  (PT-BR adds `gtDirect3D2.dll`, `gtDirect3D8.dll`).
- `Cc.dll`, `MSVCRT.DLL`, `dsetup*.dll`, `directx/` (SV: `directx7/`).
- `<language>.lang` — UI strings (`swedish`, `english`, `portuguese`).
- `Towns/` — Chinatown, Docks, Downtown, Suburb (PUE2 adds `UpnDown`).
- `Vehicles/` — `Toyota/`, `buss/`, `default.gti`.
- `Characters/` — driver portraits at 32/64/128 px (`*.gti`).
- `Packages/` — delivery items, mostly product placement.
- `Posters/` — billboards (`skylt_*.gti`, Swedish for "sign").
- `Menu/`, `Fonts/`, `General/`.

PUE2 only: `TELE2.EXE` (Tele2 telecom sponsor), `Internet Explorer 5.5 SP2/`, `NT4 Service Pack 6/`.

PT-BR only: `Sponsors/` — each sponsor has a `.gti` logo and a `.spn` file holding
`Open: <url>`:

| Sponsor | URL |
|---|---|
| Gugu Games | www.gugugames.com.br |
| SBT | www.sbt.com.br |
| Beto Carrero | www.betocarrero.com.br |
| Bob's | www.bobs.com.br |
| Shell | www.shell.com.br |
| Banco Panamericano | www.panamericano.com.br |
| Varig Log | www.variglog.com.br |
| Jornal Agora | www.uol.com.br/agora |
| O Fuxico | www.ofuxico.com.br |
| Monkey | www.monkey.com.br |
| AMD Comunicação | www.amdcomunicacao.com.br |
| GlobalFun | www.globalfun.com |

The PT-BR `Packages/` still contains Swedish leftovers (Aftonbladet, Löfbergs, Stimorol).

## The CloneCD image (Internet Archive)

`extracted/pickupexpress/PickUp Express.{ccd,img,sub}` is a complete raw image
of the PT-BR disc, data **and** audio, which makes it the image to mount in the
XP VM (Virtual CloneDrive plays its audio tracks through MCI; see
[vm-ground-truth.md](../dev/vm-ground-truth.md#cd-audio-game-music)).

- `.img`: 529,846,800 bytes = 225,275 raw sectors × 2352 (lead-out at LBA 225,275).
- `.ccd` TOC: first track 1, last track 7; track 1 data (`Control=0x04`) at LBA 0,
  tracks 2–7 audio (`Control=0x00`) at LBA 90143, 113107, 135580, 157417, 180862, 201063.
- `.sub`: 21,626,400 bytes = 96 bytes of subchannel per sector.

Mounted on XP, the data track's volume label is `PICKUP_EXPRESS` (serial `73C1-16CA`)
and MCI reports the same 7 tracks (lengths in the VM doc).

## Why the PT-BR disc looks like PUE2

Although it is sold as "PickUp Express" with the PUE1 soundtrack, the PT-BR build:

- has a newer exe (Oct 2002) than PUE2 (Oct 2001);
- has PUE2-era characters (Diana, Johnny, Sarah) and a Direct3D8 renderer;
- has cheat strings for **Up'nDownTown**, the 5th town introduced in PUE2 (see [cheats.md](cheats.md));
- its FAQ lists the towns "Country/Downtown/Chinatown/Docks/Up´n Downtown".

Conclusion (inference): a Brazil-specific localization on the PUE2 engine.

## Asset formats (first look)

- `.gti` — chunked container, magic `GtIm`, followed by tagged chunks such as `CRC0`, `Imag`.
- `.ccf` — car configuration (binary). `.vcfg` — vehicle config, starts with `PEV7` + name.
- `.spn` — plain-text sponsor link (`Open: <url>`).

Not decoded yet.
