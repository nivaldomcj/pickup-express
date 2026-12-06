# Versioning (decided 2026-12-06)

The user's decision, from Claude's proposal. Work starts with improvement 10.3
([improvements.md](improvements.md)). Before that, only the tag `v0.1.0` exists.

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
no UDP, but plays as the original), the idiomatic C++ and the code format (10.9, 10.8, as
long as the behaviour stays the same), the music in the packages (10.10), the GCC build
(10.11), no `Pickup.exe` in the installed game (10.6). The mobile touch controls (11.11)
add something on screen, but only where the original had no way to play: either way,
decided when it ships. Everything else in section 11 is 1.x or later. The user's
working order (2026-12-06, an order of work, not reserved numbers): PUE1, PUE2, the web
build, the idiomatic C++ and code format, then the behaviour changes from `1.0.0`.

**The public release** (ROADMAP 12.1) is not tied to a number; it can be any `0.x`.

| Tag | What |
|---|---|
| `v0.1.0` | the faithful port, before any improvement: plays as the original, reads and writes the original's files, plays the original on a LAN (2026-12-06; moved the same day from `8622854` to the commit that writes this line, so it has the versioning docs and the roadmap) |

## Builds: `git describe`

Every build is named by `git describe --tags`: a tagged commit gives `v0.2.0`; 14 commits
later, `v0.2.0-14-gabc1234` (`abc1234` the commit); with uncommitted changes, add
`--dirty`. The tag gives the order, and the hash gives the exact code. Then a bug report
names its build.

Where it goes:

- **The game:** written as the log's first line; from `1.0.0` also shown small on the
  main menu (the original's menu has none, so 0.x keeps it out).
- **The packages:** today their version is fixed: the Linux deb and rpm say `1.0` with
  the build's time as the release (`scripts/linux/build.sh`, `pack.sh`), and the macOS app
  says `1.0` / `1` (`install.sh`'s `Info.plist`). They would take the tag's numbers and,
  between tags, the commit count.
- **The web build** (10.7): the same name on the page, so a cached old page is easy to
  spot.

Not chosen as the version: a date (it says nothing about compatibility, and `DDMMYYYY`
does not sort; a date would have to be `YYYY.MM.DD`), or the commit hash alone (it has no
order).

## Two internal numbers

Beside the release, two plain integers, raised only when their format changes:

- **The network protocol version.** The original's messages have no version (as far as
  [network-protocol.md](network-protocol.md) shows). Once the relay lists public rooms
  (11.16), players will run different builds. A join then carries the protocol version,
  and a mismatch gets a clear "update your game" message instead of a broken session.
  It goes up at every MAJOR from 2 on; 0.x speaks the original's protocol unchanged.
- **The settings file version.** The original's `PickupExpress.cfg` starts with the
  magic `PCF3` (checked by the loader; `src/game/settings.cpp`), most likely format 3
  (inferred). The next format, when 11.20 changes what is saved, gets a new magic (`PCF4`,
  or one of our own), and an older file is converted instead of misread.
