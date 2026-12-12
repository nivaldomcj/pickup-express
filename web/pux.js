// The web page of the port (ROADMAP 10.7, docs/port/web.md): finds the game's
// files, writes them into the game's file system and starts it.
//
// The player's copy is asked for once (10.7.3): dropped (or picked) as a disc image
// (.cue with its .bin files, CloneCD .ccd/.img/.sub, .iso) or the disc's folder,
// installed by pux-install in a worker (install-worker.js) and kept in IndexedDB
// (store.js); later visits start from the stored copy.
//
//   ?forget              forgets the stored copy and the game's settings
//   ?relay=<host:port>   network play through pux-relay (10.7.6; docs/port/relay.md):
//   &code=<code>         PUX_RELAY and PUX_RELAY_CODE, over WebSocket (wss:// from an
//                        https page); or ?relay=ws[s]://host[:port]/path, the URL itself
//   ?play                starts the game as soon as the stored copy is there
//                        (a test; a person clicks Play)
// The address also takes the native runner's debugging aids (src/game_main/run.inc):
//   ?dev=<name>          the game folder <name> of the development server
//                        (tools/web/serve.py), never on the published site
//   &script=<url>        PUX_SCRIPT, fetched (e.g. /scripts/express-end.txt)
//   &shot=<frame>:<name>[,...]  PUX_SHOT, into /shots/<name> (pux.read)
//   &settings=<url>      a ?dev run's PickupExpress.cfg, fetched (e.g. one with the modes
//                        unlocked, tools/pucfg.py --unlock, for formula-end.txt)
//   &hidden              PUX_HIDDEN=1: no real input, no sound, start at once
//   &args=<options>      the game's options (e.g. "-language english")
//   &env=<K=V;K=V>       more variables (GTGL_LOG=1 ...)
// What a test harness reads (tools/web/run.mjs): window.pux.log (every line of
// output), window.pux.exit (the exit code, once the game has ended; 1 after a crash), pux.read(path)
// (a file of the game's file system, base64), pux.state ("asking", "installing",
// "ready", "playing"), pux.failed (why the last install failed), pux.hashes() (the
// stored files' SHA-256 list, as `shasum -a 256` prints it for the folder),
// pux.music() (the CD music being saved: { saved, of, busy, failed }, or null),
// pux.crash (the crash report's text, once the game has crashed; 10.10.2).
import createPuxGame from "./pux-game.mjs";
import { Music } from "./music.js";
import * as store from "./store.js";

const q = new URLSearchParams(location.search);
const $ = (id) => document.getElementById(id);
const say = (text) => { $("status").textContent = text; };

const pux = { log: [], exit: undefined, module: null, state: "loading" };
let music = null;  // this session's image, for the CD music (music.js)
pux.music = () => (music ? music.state() : null);
function musicChanged() {
  const text = music ? music.notice() : "";
  $("note").textContent = text;
  if (pux.state === "ready" && $("music")) $("music").textContent = text;
}
window.pux = pux;
pux.read = (path) => {
  const data = pux.module.FS.readFile(path);
  let s = "";
  for (let i = 0; i < data.length; i += 0x8000) s += String.fromCharCode.apply(null, data.subarray(i, i + 0x8000));
  return btoa(s);
};

function out(line) {
  pux.log.push(line);
  console.log(line);
}

// ---- the game's files

// Development: the folder the local server lists (tools/web/serve.py).
async function devFiles(name, progress) {
  const base = `/dev-game/${encodeURIComponent(name)}/`;
  const list = await (await fetch(base + ".files.json")).json();
  const files = new Map();
  let done = 0, next = 0;
  async function worker() {
    while (next < list.length) {
      const f = list[next++];
      const at = base + f.path.split("/").map(encodeURIComponent).join("/");
      let r;
      for (let tries = 0; ; ++tries) {
        try {
          r = await fetch(at);
          break;
        } catch (e) {
          if (tries == 3) throw e;
          await new Promise((ok) => setTimeout(ok, 500));
        }
      }
      if (!r.ok) throw new Error(`${f.path}: ${r.status}`);
      files.set(f.path, new Uint8Array(await r.arrayBuffer()));
      progress(++done, list.length);
    }
  }
  await Promise.all(Array.from({ length: 16 }, worker));
  return files;
}

function writeTree(FS, root, files) {
  FS.mkdirTree(root);
  for (const [path, data] of files) {
    const slash = path.lastIndexOf("/");
    if (slash > 0) FS.mkdirTree(`${root}/${path.slice(0, slash)}`);
    FS.writeFile(`${root}/${path}`, data, { canOwn: true });
  }
}

// ---- the game

async function start(files, options = []) {
  pux.state = "playing";
  const hidden = q.has("hidden");
  const env = {};
  if (hidden) env.PUX_HIDDEN = "1";
  // The game's log lines on its output too, for a crash report's last lines
  // (natively the crash log keeps them itself, src/crash).
  env.PUX_LOG = "1";
  for (const kv of (q.get("env") || "").split(";").filter(Boolean)) {
    const i = kv.indexOf("=");
    if (i > 0) env[kv.slice(0, i)] = kv.slice(i + 1);
  }
  let script = null;
  if (q.get("script")) {
    const r = await fetch(q.get("script"));
    if (!r.ok) throw new Error(`script ${q.get("script")}: ${r.status}`);
    script = new Uint8Array(await r.arrayBuffer());
  }
  let cfg = null;
  if (q.get("settings") && q.get("dev")) {
    const r = await fetch(q.get("settings"));
    if (!r.ok) throw new Error(`settings ${q.get("settings")}: ${r.status}`);
    cfg = new Uint8Array(await r.arrayBuffer());
  }
  const shots = (q.get("shot") || "").split(",").filter(Boolean).map((s) => {
    const i = s.indexOf(":");
    return `${s.slice(0, i)}:/shots/${s.slice(i + 1)}`;
  });

  say("Starting…");
  const canvas = $("canvas");
  // The files and the environment go in before the C runtime starts (preRun):
  // Emscripten makes the environment once, when the module is ready.
  const relay = q.get("relay");
  if (relay) {
    let host = relay, url = `${location.protocol === "https:" ? "wss" : "ws"}://${relay}/`;
    if (/^wss?:\/\//.test(relay)) {
      const u = new URL(relay);
      url = relay;
      host = `${u.hostname}:${u.port || (u.protocol === "wss:" ? 443 : 80)}`;
    }
    env.PUX_RELAY = host;
    env.PUX_RELAY_URL = url;
    if (q.get("code")) env.PUX_RELAY_CODE = q.get("code");
  }
  // The settings (and records) file: in IDBFS, kept between visits (store.SETTINGS),
  // except for a development run, which starts from none as the native checks do.
  const settings = q.get("dev") ? "/settings" : store.SETTINGS;
  env.PUX_SETTINGS_DIR = settings;
  if (script) env.PUX_SCRIPT = "/script.txt";
  if (shots.length) env.PUX_SHOT = shots.join(",");
  const module = await createPuxGame({
    canvas,
    puxMusic: music || undefined,
    print: out,
    printErr: out,
    preRun: [(m) => {
      writeTree(m.FS, "/game", files);
      m.FS.mkdirTree(settings);
      if (cfg) m.FS.writeFile(`${settings}/PickupExpress.cfg`, cfg);
      if (settings === store.SETTINGS) {
        m.FS.mount(m.IDBFS, { autoPersist: true }, settings);
        m.addRunDependency("settings");
        m.FS.syncfs(true, (err) => {
          if (err) out(`settings: ${err}`);
          m.removeRunDependency("settings");
        });
      }
      m.FS.mkdirTree("/shots");
      if (script) m.FS.writeFile("/script.txt", script);
      Object.assign(m.ENV, env);
    }],
    onAbort: (what) => crashed(what),
    onExit: (code) => {
      out(`pux-game: exit ${code}`);
      // A trap ends the module with an exit (0) and then its abort: the exit
      // settles after the abort had its turn, and a crash's is 1.
      setTimeout(() => {
        if (pux.crash) return;  // the crash's message stays
        pux.exit = code;
        canvas.hidden = true;
        $("bar").hidden = true;
        $("panel").hidden = false;
        say(code === 0 ? "The game has ended. Reload the page to play again." : `The game stopped (exit ${code}). Its messages are in the browser's console.`);
      }, 0);
    },
  });
  pux.module = module;

  $("panel").hidden = true;
  canvas.hidden = false;
  $("bar").hidden = hidden;
  canvas.focus();
  const args = ["/game", ...options, ...(q.get("args") || "").split(" ").filter(Boolean)];
  module.callMain(args);
}

// ---- a crash (10.10.2)

// The page's crash report: WebAssembly has no signals, so a fault in the game
// is a trap (a RuntimeError) that ends the module. Like the native crash log
// (docs/port/crash-log.md): the build, the system, the fault and its stack,
// and the game's last lines; the player saves it as a file.
function crashed(what) {
  if (pux.crash || pux.state !== "playing") return;
  const first = pux.log.find((l) => /^PickUp Express \S+$/.test(l));
  const build = first ? first.slice("PickUp Express ".length) : "(unknown)";
  // A trap gives its error; abort() (a fatal error, its reason the last line
  // printed) only maybe a text, and no stack of the game's.
  const err = what instanceof Error ? what : null;
  const fault = err ? `${err.name}: ${err.message}` : `aborted${what ? `: ${what}` : ""} (the reason: the last lines below)`;
  const last = pux.log.slice(-200);
  pux.crash = [
    `PickUp Express ${build} crash report`,
    `system: the web version, ${navigator.userAgent}`,
    "",
    `fault: ${fault}`,
    "",
    "stack (the newest first):",
    ...String((err && err.stack) || "(none)").split("\n").map((l) => `  ${l.trim()}`),
    "",
    `the game's last lines (${last.length} of ${pux.log.length}):`,
    ...last.map((l) => `  ${l}`),
    "",
  ].join("\n");
  out(`pux-game: crashed: ${fault}`);
  pux.exit = 1;
  $("canvas").hidden = true;
  $("bar").hidden = true;
  $("panel").hidden = false;
  say(`The game crashed (build ${build}). A report of it, for whoever looks into it, can be saved as a file.`);
  const stamp = new Date().toISOString().replace(/[-:]/g, "").replace("T", "-").slice(0, 15);
  $("actions").replaceChildren(button("Save the report…", () => {
    const a = document.createElement("a");
    a.href = URL.createObjectURL(new Blob([pux.crash], { type: "text/plain" }));
    a.download = `crash-${stamp}.log`;
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 1000);
  }));
}
// A trap after the game has yielded (Asyncify) arrives as the page's error.
window.addEventListener("error", (e) => { if (e.error instanceof WebAssembly.RuntimeError) crashed(e.error); });
window.addEventListener("unhandledrejection", (e) => { if (e.reason instanceof WebAssembly.RuntimeError) crashed(e.reason); });

// ---- the player's copy

function button(text, onclick) {
  const b = document.createElement("button");
  b.type = "button";
  b.textContent = text;
  b.onclick = onclick;
  return b;
}
const mb = (n) => `${(n / 1e6).toFixed(0)} MB`;

pux.hashes = async () => {
  const db = await store.open();
  const files = await store.readAll(db);
  const lines = [];
  for (const [path, data] of files) {
    const h = new Uint8Array(await crypto.subtle.digest("SHA-256", data));
    lines.push(`${Array.from(h, (b) => b.toString(16).padStart(2, "0")).join("")}  ./${path}`);
  }
  // shasum's order for `find . -print0 | sort -z`: by path, byte for byte
  const key = (l) => new TextEncoder().encode(l.slice(66));
  lines.sort((a, b) => {
    const x = key(a), y = key(b);
    for (let i = 0; i < Math.min(x.length, y.length); ++i) if (x[i] !== y[i]) return x[i] - y[i];
    return x.length - y.length;
  });
  return lines.join("\n") + "\n";
};

// What was dropped: files, or folders read through their entries, each with its
// path from what was dropped.
async function dropped(items) {
  const out = [];
  const readAllEntries = (reader) => new Promise((ok, fail) => {
    const all = [];
    const next = () => reader.readEntries((batch) => (batch.length ? (all.push(...batch), next()) : ok(all)), fail);
    next();
  });
  async function walkEntry(entry, prefix) {
    if (entry.isFile) {
      const file = await new Promise((ok, fail) => entry.file(ok, fail));
      out.push({ path: prefix + entry.name, file });
    } else if (entry.isDirectory) {
      for (const e of await readAllEntries(entry.createReader())) await walkEntry(e, `${prefix}${entry.name}/`);
    }
  }
  const entries = [...items].map((i) => i.webkitGetAsEntry && i.webkitGetAsEntry()).filter(Boolean);
  for (const e of entries) await walkEntry(e, "");
  return out;
}

function ask(db, why) {
  pux.state = "asking";
  say((why ? `${why}\n\n` : "") +
      "To play, give the page your own copy of PickUp Express, once: the CD's image (a .cue with its .bin files, " +
      "a CloneCD .ccd with its .img and .sub, or an .iso), or the CD's folder. The page takes the game's files from it " +
      "and keeps them in this browser; nothing is uploaded. The CD music comes only from a .cue/.bin or CloneCD image.");
  const drop = document.createElement("div");
  drop.id = "drop";
  drop.textContent = "Drop the image's files or the CD's folder here";
  const files = document.createElement("input");
  files.type = "file";
  files.multiple = true;
  files.id = "files";
  files.hidden = true;
  files.onchange = () => install(db, [...files.files].map((f) => ({ path: f.name, file: f })));
  const folder = document.createElement("input");
  folder.type = "file";
  folder.webkitdirectory = true;
  folder.id = "folder";
  folder.hidden = true;
  folder.onchange = () => install(db, [...folder.files].map((f) => ({ path: f.webkitRelativePath || f.name, file: f })));
  drop.ondragover = (e) => { e.preventDefault(); drop.classList.add("over"); };
  drop.ondragleave = () => drop.classList.remove("over");
  drop.ondrop = async (e) => {
    e.preventDefault();
    drop.classList.remove("over");
    install(db, await dropped(e.dataTransfer.items));
  };
  $("actions").replaceChildren(drop, files, folder, button("Choose the image's files…", () => files.click()),
                               button("Choose the CD's folder…", () => folder.click()));
}

async function install(db, list) {
  if (!list.length) return;
  pux.state = "installing";
  pux.failed = undefined;
  $("actions").replaceChildren();
  const size = list.reduce((n, f) => n + f.file.size, 0);
  // Room for the game's files (about 150 MB), and a request that the browser keep
  // them when the disk fills (Chrome and Edge decide alone, Firefox asks the player:
  // not waited for, so the install goes on while its prompt is open).
  if (navigator.storage) {
    try {
      const { quota, usage } = await navigator.storage.estimate();
      if (quota && quota - usage < 200e6) return ask(db, `The browser offers this page ${mb(quota - usage)}; the game's files need about 150 MB.`);
      navigator.storage.persist().then((kept) => out(`storage: persist() ${kept}`), (e) => out(`storage: ${e}`));
    } catch (e) {
      out(`storage: ${e}`);
    }
  }
  say(`Reading ${list.length} file${list.length > 1 ? "s" : ""} (${mb(size)})…`);
  const result = await installWorker({ files: list });
  if (result.failed) {
    if (result.stack) out(result.stack);
    pux.failed = result.failed;
    return ask(db, `That did not work: ${result.failed}`);
  }
  if (result.music.length) {
    music = new Music(db, result.done, list, result.music, musicChanged);
    music.start();
  }
  ready(db, result.done);
}

function installWorker(message) {
  const worker = new Worker(new URL("./install-worker.js", import.meta.url), { type: "module" });
  return new Promise((ok) => {
    worker.onmessage = (ev) => {
      const m = ev.data;
      if (m.line !== undefined) {
        out(m.line);
        if (m.line.startsWith("copying")) say("Taking the game's files from your copy…");
      } else if (m.stored !== undefined) {
        say(`Storing the game's files in this browser: ${m.stored} of ${m.of}`);
      } else {
        ok(m);
      }
    };
    worker.onerror = (e) => ok({ failed: e.message || "the installer failed" });
    worker.postMessage(message);
  }).finally(() => worker.terminate());
}

// A later visit with music still to save: the image given again, its tracks read
// and the missing ones saved (the game plays them from the image meanwhile).
async function imageAgain(db, info, list) {
  if (!list.length) return;
  say("Reading the image's tracks…");
  const result = await installWorker({ files: list, musicOnly: true });
  const tracks = (result.music || []).filter((t) => info.tracks.includes(t.n));
  if (!tracks.length) {
    ready(db, info);
    say(`${$("status").textContent}\n\nThose files have no CD-audio tracks of this copy.`);
    return;
  }
  music = new Music(db, info, list, tracks, musicChanged);
  music.start();
  ready(db, info);
}

function ready(db, info) {
  pux.state = "ready";
  info.tracks ??= [];
  info.saved ??= [];
  const safari = /^((?!chrome|android).)*safari/i.test(navigator.userAgent);
  const missing = info.tracks.length - info.saved.length;
  say(`Your copy: ${info.name}, ${info.files} files (${mb(info.bytes)}), kept in this browser.` +
      (!info.tracks.length ? "\nNo CD music: an .iso or the CD's folder has none. For the music, forget this copy and give the CD's .cue/.bin or CloneCD image." :
       !missing ? `\nThe CD music: ${info.tracks.length} tracks, saved.` :
       music ? "" : `\nThe CD music: ${info.saved.length} of ${info.tracks.length} tracks saved; the others are silent until you give the image again.`) +
      (safari ? "\n\nSafari deletes what a site keeps after 7 days without a visit, unless the page is added to the Dock or the Home Screen." : ""));
  const play = (options) => async () => {
    say("Loading the game's files…");
    $("actions").replaceChildren();
    const files = await store.readAll(db, (n, of) => say(`Loading the game's files: ${n} of ${of}`));
    start(files, options);
  };
  const forget = document.createElement("a");
  forget.href = "?forget";
  forget.textContent = "Forget this copy";
  const actions = info.release === 3
    ? [button("Play (svenska)", play([])), button("Play (English)", play(["-language", "english"]))]
    : [button("Play", play([]))];
  const extra = [];
  if (missing && !music) {
    const again = document.createElement("input");
    again.type = "file";
    again.multiple = true;
    again.id = "again";
    again.hidden = true;
    again.onchange = () => imageAgain(db, info, [...again.files].map((f) => ({ path: f.name, file: f })));
    extra.push(again, button("Give the image again, to save the music…", () => again.click()));
  }
  const note = document.createElement("p");
  note.id = "music";
  $("actions").replaceChildren(...actions, ...extra, note, forget);
  musicChanged();
  if (q.has("play")) actions[0].click();
}

$("fullscreen").onclick = () => $("canvas").requestFullscreen?.();

async function main() {
  try {
    if (q.get("dev")) {
      const files = await devFiles(q.get("dev"), (n, of) => say(`Loading the game's files: ${n} of ${of}`));
      if (q.has("hidden")) return start(files);
      say(`${files.size} files ready.`);
      const b = document.createElement("button");
      b.textContent = "Play";
      b.onclick = () => start(files);
      $("actions").replaceChildren(b);
      return;
    }
    if (q.has("forget")) {
      await store.forget();
      history.replaceState(null, "", location.pathname);
      out("forgotten");
    }
    const db = await store.open();
    const info = await store.copy(db);
    if (info) return ready(db, info);
    ask(db, q.has("forget") ? "The stored copy and the settings are forgotten." : "");
  } catch (e) {
    say(`Something went wrong: ${e.message}`);
    out(String(e && e.stack || e));
    pux.exit = -1;
  }
}
main();
