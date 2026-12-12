# Versioning (decided 2026-12-06)

The user's decision, from Claude's proposal. Built in improvement 10.3
([improvements.md](improvements.md), 2026-12-07): the builds' names and the packages'
versions; the two internal numbers below wait for 11.16 and 11.20.

## Releases: Semantic Versioning

A release is an annotated git tag `vMAJOR.MINOR.PATCH`, as [semver.org](https://semver.org).
Numbers are given in the order releases ship, never reserved for a feature ahead of time.

**What the MAJOR number means** (the user, 2026-12-06):

| MAJOR | Every release in it |
|---|---|
| **0** | is still **faithful** to the original game (plays as it does) and still **compatible** with it (reads and writes its files, plays it on a LAN) |
| **1** | no longer aims to be 100 % faithful: from `1.0.0` the game changes (section 11's behaviour changes). Releases of 1.x play with each other |
| **2, 3, …** | each a break with the MAJOR before: a `2.x` cannot play with a `1.x`, or its saved settings are not read by it |

So `1.0.0` is the first release with a change that the original does not have, whichever
comes first (widescreen, the arrow by road, controllers, …). Within a MAJOR:

| Part | Goes up when | Example |
|---|---|---|
| MINOR | something new; plays with, and reads the files of, every release of the same MAJOR | in 0.x, the other releases' faithful ports (10.4, 10.5); in 1.x, controllers (11.25) |
| PATCH | fixes only | a crash fixed |

**What fits in 0.x** (faithful, nothing the player sees changes; ROADMAP section 10, with when to tag a new MINOR): the faithful ports of PUE1
and PUE2 (10.4, 10.5), the web build (10.7; it can't reach the original on a LAN, a browser has
no UDP, but plays as the original), the music in the packages (10.8), the GCC build
(10.11), no `Pickup.exe` in the installed game (10.6). The mobile touch controls (11.11)
add something on screen, but only where the original had no way to play: either way,
decided when it ships. Everything else in section 11 is 1.x or later, the code format and
idiomatic C++ too (11.0, was 10.12 and 10.13: they change no behaviour, but the user moved
them on 2026-12-11, since nearly every player will run 1.x). The user's
working order (2026-12-06, an order of work, not reserved numbers): PUE1, PUE2, the web
build, the idiomatic C++ and code format, then the behaviour changes from `1.0.0` (the
code format and idiomatic C++ are 11.0 since 2026-12-11, in section 11).

**The public release** (ROADMAP 12.1) is not tied to a number; it can be any `0.x`.

| Tag | What |
|---|---|
| `v0.1.0` | the faithful port, before any improvement: plays as the original, reads and writes the original's files, plays the original on a LAN (2026-12-06; moved the same day from `8622854` to `4d1e24d`, so it had the versioning docs and the roadmap; on 2026-12-07, the user, moved to the commit that writes this line, so it also has the builds' names (10.3), the docs in folders, the GPL-3.0 license and the shorter README; signed) |
| `v0.2.0` | the Swedish PickUp Express (PUE1, 2000) played as its own program does, beside the Brazilian release: its game tree, an engine exact to its own `Cc.dll`, its install and packages, its LAN against the original (ROADMAP 10.4, 2026-12-08; [pue1.md](../port/pue1.md)) |
| `v0.3.0` | PickUp Express 2, the English/Swedish release (PUE2, 2001), played as its own program does: its game tree, every function checked inside the original, PT-BR's engine (its `Cc.dll` is the same code), its install and packages, its LAN against the original (ROADMAP 10.5, 2026-12-10; [pue2.md](../port/pue2.md)) |
| `v0.4.0` | no `Pickup.exe` in the installed game: `pux-install` writes the exe's data as `game/pux-exe.dat` and the game reads it, for the three releases; a disc tree or an older install still plays from its exe (ROADMAP 10.6, 2026-12-10; [pux-exe-dat.md](../formats/pux-exe-dat.md)) |
| `v0.5.0` | the web version: the same game compiled to WebAssembly, in Chrome, Firefox and Safari on a computer; the player's copy asked once and kept in the browser, never uploaded; the CD music played from the image and saved as Ogg Vorbis (natively the game plays `.ogg` too); network games through `pux-relay`'s WebSocket front, web and native together; `build.sh --target=web` makes the site (ROADMAP 10.7, 2026-12-10; [web.md](../port/web.md)) |
| `v0.6.0` | the CD music in every package, as FLAC: `pux-install` writes the image's tracks lossless (`--music=flac\|wav\|none`, FLAC the default; `PUX_MUSIC`, `-Music` in the install scripts), the game plays them decoding as it goes; the third-party licenses in the repository and every package (ROADMAP 10.8, 2026-12-10; [install.md](../port/install.md#the-cd-music-flac-108-v060), [cd-music.md](../game/cd-music.md#flac-and-the-tracks-decoded-as-they-play-108-2026-12-10)) |
| `v0.6.1` | a PATCH: the effects silent while another window has the focus and the CD music on, as the original on XP (ROADMAP 10.9, 2026-12-11; [10.9](roadmap/10.9-sound-out-of-focus.md)); the streamed music's files closed when the game closes its CD device |
| `v0.7.0` | a crash log: on a crash the game writes a report (the build, the fault, the stack by function name, the game's last log lines) and says where it is; the web page offers its report as a file. And a GCC build: GCC 12 to 15 build the game and compute as clang, and `install.sh` takes GCC on Linux when there is one (ROADMAP 10.10, 10.11, 2026-12-12; [crash-log.md](../port/crash-log.md), [10.11](roadmap/10.11-gcc.md)) |

## Builds: `git describe`

Every build is named by `git describe --tags`: a tagged commit gives `v0.2.0`; 14 commits
later, `v0.2.0-14-gabc1234` (`abc1234` the commit); with uncommitted changes, add
`--dirty`. The tag gives the order, and the hash gives the exact code. Then a bug report
names its build.

**How a build gets it** (10.3): `cmake/version.cmake` runs at every build and writes the
name into the build folder (`version/pux_version.h`, `version/pux-version.txt`), only
when it changed, so a new commit rebuilds one small file (`src/version/version.cpp`,
`pux::version()`). The name comes from the first of these that answers:

1. `-DPUX_VERSION=<name>`: the Docker builds copy the tree without `.git`, so the host
   passes its name (`tools/docker/linux.sh`, `windows.sh`, `scripts/linux/build.sh`);
2. `git describe --tags --match 'v[0-9]*' --dirty --always` in a clone (a clone without
   the tags, a shallow one, gets the commit's hash alone);
3. `.git-archival.txt`, which `git archive` fills in (`export-subst` in `.gitattributes`):
   a ZIP of the repository from GitHub names its commit too;
4. `unknown`.

`scripts/version.sh` gives the same name to the shell scripts, and the packages' forms of
it.

Where it goes:

- **The programs:** `pux-game` writes `PickUp Express v0.1.0-14-gabc1234` as its log's
  first line (stderr); `pux-relay` names it in its first line; `pux-game --version`,
  `pux-relay --version` and `pux-install --version` print it. From `1.0.0` also shown
  small on the main menu (the original's menu has none, so 0.x keeps it out).
- **The packages** (until 10.3 fixed at `1.0`, with the build's time as the release):

  | Package | Tagged build | 14 commits later, uncommitted changes |
  |---|---|---|
  | deb (`pack.sh`) | `0.1.0` | `0.1.0+14.gabc1234.dirty` (dpkg sorts `+` after the tag) |
  | rpm (`pack.sh`) | `0.1.0`, release 1 | `0.1.0^14.gabc1234.dirty` (rpm 4.15+ sorts `^` after the tag) |
  | macOS app (`install.sh`) | `0.1.0` (`0.1.0`) | `0.1.0` (`0.1.0-14-gabc1234-dirty`): Finder's Get Info shows both |

  A build without a tag is `0.0.0` with its name after it. A deb or rpm from before 10.3
  (`1.0-…`) sorts above these: remove it before installing a newer one.
- **The web build** (10.7): the same name on the page, so a cached old page is easy to
  spot.

Not chosen as the version: a date (it says nothing about compatibility, and `DDMMYYYY`
does not sort; a date would have to be `YYYY.MM.DD`), or the commit hash alone (it has no
order).

## Two internal numbers

Beside the release, two plain integers, raised only when their format changes:

- **The network protocol version.** The original's messages have no version (as far as
  [network-protocol.md](../game/network-protocol.md) shows). Once the relay lists public rooms
  (11.16), players will run different builds. A join then carries the protocol version,
  and a mismatch gets a clear "update your game" message instead of a broken session.
  It goes up at every MAJOR from 2 on; 0.x speaks the original's protocol unchanged, so
  the number can live only in our relay's frames, which already start with `PXR1`
  ([relay.md](../port/relay.md)): the relay's protocol, version 1. The check and its message
  come with 11.16 (the user, 2026-12-07), which needs a screen to show it on.
- **The settings file version.** The original's `PickupExpress.cfg` starts with the
  magic `PCF3` (checked by the loader; `src/game/settings.cpp`), most likely format 3
  (inferred). The next format, when 11.20 changes what is saved, gets a new magic (`PCF4`,
  or one of our own), and an older file is converted instead of misread.
