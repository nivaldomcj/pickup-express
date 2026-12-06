# Versioning (decided 2026-12-06)

The user's decision, from Claude's proposal. Work starts with improvement 11.26
([improvements.md](improvements.md)). Before that, only the tag `v0.1.0` exists.

## Releases: Semantic Versioning

A release is an annotated git tag `vMAJOR.MINOR.PATCH`, as [semver.org](https://semver.org).
For this game the numbers mean:

| Part | Goes up when | Example |
|---|---|---|
| MAJOR | players on different versions can no longer play together, or saved settings stop loading | a new network protocol for the relay's rooms (11.16) |
| MINOR | something new, still able to play with and read what the same MAJOR made | the direction arrow by road (11.12), controllers (11.25) |
| PATCH | fixes only | a crash fixed |

While the version is `0.x`, SemVer allows any change in any release. **`1.0.0` is the public
release** (TODO 12.1).

| Tag | What |
|---|---|
| `v0.1.0` | the faithful port, before any improvement: plays as the original, reads and writes the original's files, plays the original on a LAN (2026-12-06, `8622854`). The improvements after it are not backwards compatible ([improvements.md](improvements.md)) |

## Builds: `git describe`

Every build is named by `git describe --tags`: a tagged commit gives `v0.2.0`; 14 commits
later, `v0.2.0-14-gabc1234` (`abc1234` the commit); with uncommitted changes, add
`--dirty`. The tag gives the order, and the hash gives the exact code. Then a bug report
names its build.

Where it goes:

- **The game:** shown small on the main menu and written as the log's first line.
- **The packages:** today their version is fixed: the Linux deb and rpm say `1.0` with
  the build's time as the release (`scripts/linux/build.sh`, `pack.sh`), and the macOS app
  says `1.0` / `1` (`install.sh`'s `Info.plist`). They would take the tag's numbers and,
  between tags, the commit count.
- **The web build** (11.7): the same name on the page, so a cached old page is easy to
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
  This is what a MAJOR bump means for players.
- **The settings file version.** The original's `PickupExpress.cfg` starts with the
  magic `PCF3` (checked by the loader; `src/game/settings.cpp`), most likely format 3
  (inferred). The next format, when 11.20 changes what is saved, gets a new magic (`PCF4`,
  or one of our own), and an older file is converted instead of misread.
