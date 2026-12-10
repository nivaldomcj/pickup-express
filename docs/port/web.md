# The web version (ROADMAP 10.7)

The game in a browser: the same C++ as the native `pux-game`, compiled to WebAssembly with
Emscripten, and a page that asks the player for their own copy once, keeps the game's
files in the browser and plays them on later visits. Nothing of the game is on the site:
the page reads the copy the player gives it, in the player's browser, and never sends it
anywhere. The step's plan, decisions and every check:
[10.7-web.md](../project/roadmap/10.7-web.md).

## Playing

| | |
|---|---|
| Browsers | Chrome, Firefox and Safari on a computer (checked on macOS: Chrome 159, Firefox 162, Safari 27.2, 10.7.7); the keyboard plays, as the original. Phones and touch screens: ROADMAP 11.11 |
| The copy | a `.cue` with its `.bin`s, a CloneCD `.ccd` with its `.img` (and `.sub`), an `.iso`, or the disc's folder (a mounted CD, an installed copy): dropped on the page or chosen with its two pickers (files, folder) |
| What is kept | the game folder `pux-install --no-music` makes from it (about 140 MB for PT-BR), in the browser's IndexedDB (database `pickup-express`); the settings and records (`PickupExpress.cfg`) in the database `/pickup-express-settings` |
| The CD music | only from a `.cue`/`.bin` or CloneCD image (an `.iso` or a folder has no audio tracks a browser can read): the first visit plays the tracks straight from the image while it saves them as Ogg Vorbis in the background; later visits play the saved tracks |
| Forgetting | the page's "forget" link, or the address with `?forget`: the copy, its music and the settings deleted |
| Network games | through `pux-relay` only (a browser has no UDP and no LAN broadcast): `?relay=<host:port>&code=<code>`, the relay's WebSocket on the same port number as its UDP one ([relay.md](relay.md)); a web game and a native one play together there |

The page asks the browser to keep its data (`navigator.storage.persist()`; Firefox asks
the player, and the install does not wait for the answer) and checks the free space first
(`estimate()`, 200 MB). Safari deletes a site's data after 7 days without
a visit unless the page is added to the Dock or the home screen; the page says so on Safari.

The game draws at the browser's frame rate (`requestAnimationFrame`), so it pauses in a
background tab (a timer then runs it at about one frame a second) and, in Safari, while
the display sleeps (found in 10.7.7: Safari then runs nothing of the page).

PickUp Express 2 starts in Swedish, as the original; the page has a second button, Play
(English), which passes `-language english`.

## Building and serving

```sh
./build.sh --target=web [--output=<folder>]      # default dist/web
```

builds in Docker (`tools/docker/web.sh`: Emscripten 7.0.4, nothing installed on the
computer) and writes the site's twelve files (9.2 MB: the page, its scripts and styles,
the game, the installer and the music encoder, each a `.mjs` with its `.wasm`). The
folder works as it is on any static server, under any path (every address in it is
relative): GitHub Pages, `python3 -m http.server`. Browsers allow module workers and
IndexedDB only on `https://` or `http://localhost`/`127.0.0.1`.

For development, `tools/docker/web.sh build` puts the site in `build-web/site/` and
`tools/web/serve.py` serves it with installed game folders beside it (`?dev=<name>`:
a folder the server lists, so a run needs no install; never published).

| Address option | What it does |
|---|---|
| `?forget` | deletes the stored copy, its music and the settings |
| `?play` | starts the stored copy at once (tests) |
| `?relay=<host:port>`, `&code=<code>` | the relay and the host's code (`PUX_RELAY`, `PUX_RELAY_CODE`); `?relay=wss://...` for a relay behind TLS |
| `?dev=<name>` | a development game folder from `serve.py` instead of the stored copy |
| `&settings=<url>` | a `?dev` run's `PickupExpress.cfg`, fetched (e.g. one with the modes unlocked, `tools/pucfg.py --unlock`, which PT-BR's `formula-end.txt` and `thunder-end.txt` need) |
| `?hidden`, `?script=<url>`, `?shot=<frame>:<name>`, `?env=K=V;K=V` | the native debugging aids ([viewer.md](viewer.md), `src/game_main/run.inc`): no window, a scripted run, frames saved, environment variables |

`window.pux` on the page: `state`, `exit` (the game's exit code once it ended), `log`,
`failed`, `read(path)`, `hashes()` (the stored files' SHA-256), `music()` (the tracks'
state). `tools/web/run.mjs` drives the page without a person: Chrome through its DevTools
protocol (headless), Firefox through WebDriver BiDi (headless) and Safari through
`safaridriver` (a window, which needs the display on; "Allow Remote Automation" once,
`safaridriver --enable`), all from Node with no packages:

| Option | What |
|---|---|
| `--browser firefox\|safari` | the other browsers (default Chrome) |
| `--install <file>` (repeated), `--install-folder <dir>`, `--drop <path>` | the files given to the page's file input, its folder input, or dropped on it (Chrome); the run ends with the stored files' SHA-256 (`hashes.txt`) |
| `--wait-music`, `--wait-exit`, `--then <address>` | after an install: until the music is saved, until the game's exit (`?play` in the address), or the next address in the same browser (Firefox, Safari) |
| `--get <path>`, `--eval <expression>` | a file of the game's file system copied out; an expression's value (`eval.txt`) |
| `--debugger`, `--pause-eval <expression>` | a page whose thread loops is paused, its call stack written to `console.txt` (and the expression evaluated in its frames); each DevTools call gives up after 30 s |

A scripted run counts presented frames, so in a browser that draws faster than 60 frames
a second (headless Firefox: 75) it passes `env=GTGL_FPS=60`, the native frame cap.

## How the native game became a page

| The native game has | The browser | The web build |
|---|---|---|
| a blocking main loop (the original's `WinMain`) | gives the page's thread back only when code returns | Asyncify: the loop yields at each presented frame (paced by `requestAnimationFrame`) and in `Sleep` (`src/web/yield.cpp`) |
| fixed-function OpenGL 2.1 (`src/render/gtgl.cpp`) | WebGL2 | the GL 1.x subset gtgl uses, written on WebGL2 (`src/render/gtgl_webgl.cpp`); the projection 1/256 pixel up and left, for D3D's top-left rule |
| 64-bit pointers and the arena that keeps the original's 32-bit fields | wasm32 | `Ptr32<T>` is `T*`, as in the 32-bit Windows builds; no arena |
| the player's files on disk | a dropped file can be read, nothing written beside it | `pux-install` in a Web Worker (`web/install-worker.js`), the dropped files mounted with `WORKERFS`; its folder kept in IndexedDB (`web/store.js`) |
| the CD's audio tracks as WAVs | the image's bytes (`File.slice`) | the game asks the page for a track (`src/web/music.cpp`); the page answers from the image or from the saved `.ogg` (`web/music.js`); workers encode with libvorbis (`src/oggenc`, `web/music-worker.js`) |
| UDP sockets and the link threads (pthreads) | WebSocket only; threads need cross-origin isolation, which GitHub Pages cannot set | the sockets over a WebSocket to `pux-relay`; the link threads as Emscripten fibers, switched where a thread would block (`src/web/net.cpp`) |
| SDL's audio thread | Web Audio, after a click | SDL3's Emscripten audio; the page's Play button is the click |

Build settings that matter (`cmake/web.cmake`): `-sASYNCIFY`; no `-fexceptions` in the game
(its `invoke_*` wrappers break Asyncify's rewinds); `-sEMULATE_FUNCTION_POINTER_CASTS=1`
(the game calls vtable slots with another signature than the slot's function, which
WebAssembly traps on); the link at `-O1` (Binaryen's `wasm-opt` aborts at `-O2` and above
with both); SDL's `main` wrapper off (`SDL_MAIN_HANDLED`), and the web `main` ends with
`emscripten_force_exit` (after a network game, `main` returns inside a fiber-resumed
context that Emscripten does not take for `main`'s). The fibers' stacks are 16-byte
aligned (`aligned_alloc`): Emscripten's `malloc` aligns to 8, and a fiber on such a stack
made musl's stdio loop for ever (10.7.6).

## The CD music

The game plays `Music/TrackNN.ogg` (stb_vorbis, 44.1 kHz stereo) where there is no
`TrackNN.wav`, natively too (`src/game/cd_emulation.cpp`), and on the web asks the page
for a track it has neither of. `pux-install --music-spans <copy>` lists where each audio
track's samples are in the image's files (offset, length, byte order; the pregap silence),
which the page reads with `File.slice`. The page saves the tracks as Ogg Vorbis
(quality 0.6, about 190 kbps, 44 MB for PT-BR's six), menus' track first and the chosen
town's next, up to three workers at a time (one on a phone); a track decodes to the WAV's
exact length. `pux-oggenc` (native, `-DPUX_OGGENC=ON`) and `pux-ogg-check` are the same
encoder and its check on the command line. Details: [cd-music.md](../game/cd-music.md).

## Network games

`pux-relay` accepts WebSocket connections (RFC 6455, binary messages, one datagram each) on
a TCP port of the same number as its UDP port, and relays between both kinds of client. In
the page, every socket the game opens is a WebSocket to the relay (`PUX_RELAY_URL`, or
`ws://` + `PUX_RELAY`); the link threads (the client's receive thread, the host's receive
and ping threads) run as fibers on the game's thread, resumed after each frame and while
the game's thread sleeps. Checked: a web game and a native one through a local relay, each
as host and as client, a race to the Bonus screen and the client leaving, both exit 0
(10.7.6). See [relay.md](relay.md).
