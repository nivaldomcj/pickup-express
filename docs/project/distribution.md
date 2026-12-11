# Distribution

What goes public and what never does, and how a player gets the game.

## Distribution plan (decided 2026-12-06)

The user's decision, after a discussion of the legal side (**not checked by a
lawyer**). It follows `../skifree`: our code in public, the player's own
copy of the game, nothing of the game hosted.

| What | Public | How |
|---|---|---|
| Our code, docs and tools | yes | the public repository (after 12.1) |
| A web version on GitHub Pages (`nivaldomcj.github.io/pickup-express`), with touch controls for phones | yes | 10.7, 11.11; no ads, nothing sold |
| The game's assets: images, scenes, sounds, music, fonts | **no** | read from the player's disc |
| The game's text: `.lang` files, string tables, help, credits | **no** | read from the player's disc; a few quoted in docs are fine (citation, Lei 9.610/98 art. 46, III) |
| Third-party code built into our programs (SDL3, libFLAC, dr_flac, stb_vorbis; libogg and libvorbis in the web version) | yes, their own licenses | each kept under its license; `THIRD-PARTY-LICENSES.md` (its texts, 10.8.3) goes with `LICENSE` into every install, package and the web site's folder |
| `Pickup.exe`, `Cc.dll`, `gt*.dll` | **no** | the installed game keeps no `Pickup.exe` (10.6, done 2026-12-10: `pux-install` writes the exe's data as `game/pux-exe.dat` from the player's copy, [pux-exe-dat.md](../formats/pux-exe-dat.md)); its data is never written into our sources |
| Decompiler output (`analysis/`), the original's recordings (`captures/pxrec/`) | **no** | local only, git-ignored; never in the repository |

**The player's copy:** an ISO, CUE/BIN, a CloneCD image or the physical disc in a CD
drive. Natively `pux-install` reads it ([install.md](../port/install.md)); the web page reads
it in the browser and never uploads it, as SkiFree's page does with `ski32.exe`. The
page asks for it once and keeps the game's files in the player's own browser storage,
so later visits need nothing (10.7): the player's copy, stored on the player's device.
The site itself holds none of the game: `build.sh --target=web` makes it from our code
alone ([web.md](../port/web.md)).

**The packages** (`build.sh`, [install.md](../port/install.md)) are made by a player from
their own copy and carry that copy's game, since v0.6.0 with its CD music as FLAC (10.8),
to another computer of theirs or a tester's. They are never published: no release of this
repository carries one.

**Where to find a copy.** There is no official download (unlike SkiFree's
`ski32.exe` from its author). The README and the page say (the user's wording):

> The game isn't sold anymore; you need your own copy of the disc (an ISO, CUE/BIN,
> CloneCD image or the physical disk inside a CD drive), or try your luck in archive
> sources such as [Internet Archive](https://duckduckgo.com/?q=%22pickup+express%22+site%3Aarchive.org)
> or [My Abandonware](https://duckduckgo.com/?q=%22pickup+express%22+site%3Amyabandonware.com).

The links are DuckDuckGo searches, not links to files. The user accepts that the
MyAbandonware one is close to a direct referral to a download site: **if anyone
complains, the line is removed.**

**Considered and set aside:** hosting the game's assets on Pages or in the repository; direct
download links (replaced by the search links above). **Still open:** asking the rights
holders for permission, which would remove the risk.
