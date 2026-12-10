// The web page's installer (ROADMAP 10.7.3, docs/port/web.md): pux-install itself,
// compiled to WebAssembly (pux-install-web.mjs), run in this worker on the files the
// player dropped. They are read where they are (Emscripten's WORKERFS: only the parts
// asked for, never copied whole); the game folder pux-install writes is stored in
// IndexedDB (store.js) and nothing leaves the browser.
//
// In:  { files: [{ path, file }], musicOnly }  the dropped files, paths relative to
//      what was dropped ("PUE2.cue", "PUE2 (Track 1).bin"; "Pickup/Pickup.exe" for a
//      folder); musicOnly: only the CD-audio tracks' spans
// Out: { line }  pux-install's output, line by line
//      { stored, of }  files stored so far
//      { done: info, music: tracks } or { failed: message }; { music: tracks }
import createPuxInstall from "./pux-install-web.mjs";
import * as store from "./store.js";

const post = (m) => self.postMessage(m);

// The copy pux-install takes: one file itself (an .iso of any name), the one top
// folder dropped, or else the folder the files were dropped in (pux-install finds
// the image or the disc's tree in it).
function source(paths) {
  if (paths.length === 1 && !paths[0].includes("/")) return `/in/${paths[0]}`;
  const tops = new Set(paths.map((p) => p.split("/")[0]));
  const folders = new Set(paths.filter((p) => p.includes("/")).map((p) => p.split("/")[0]));
  if (tops.size === 1 && folders.size === 1) return `/in/${[...folders][0]}`;
  return "/in";
}
// pux-install's message, the worker's folder left out.
const plain = (l) => l.replace(/^\/in: /, "the files given: ").replace(/\/in\//g, "");

function walk(FS, dir, base, out) {
  for (const name of FS.readdir(dir)) {
    if (name === "." || name === "..") continue;
    const full = `${dir}/${name}`;
    const rel = base ? `${base}/${name}` : name;
    if (FS.isDir(FS.stat(full).mode)) walk(FS, full, rel, out);
    else out.push(rel);
  }
  return out;
}

// One run of pux-install (a module runs its main once) on the dropped files at /in.
async function run(files, args, lines, show) {
  let exit = null;
  const m = await createPuxInstall({
    print: (l) => { lines.push(l); if (show) post({ line: l }); },
    printErr: (l) => { lines.push(l); if (show) post({ line: l }); },
    onExit: (code) => { exit = code; },
  });
  m.FS.mkdir("/in");
  m.FS.mount(m.WORKERFS, { blobs: files.map((f) => ({ name: f.path, data: f.file })) }, "/in");
  try {
    m.callMain(args(source(files.map((f) => f.path))));
  } catch (e) {
    if (!(e && e.name === "ExitStatus")) throw e;
  }
  return { FS: m.FS, exit: exit ?? 0 };
}

// The CD-audio tracks of an image (pux-install --music-spans): [{ n, spans: [{ path,
// offset, bytes, bigEndian }] }], a span's path that of a dropped file ("-": silence).
async function musicSpans(files) {
  const lines = [];
  const { exit } = await run(files, (from) => ["--music-spans", from], lines, false);
  if (exit !== 0) return [];
  const tracks = new Map();
  for (const l of lines) {
    const w = l.split(" ");
    if (w[0] === "music-track") tracks.set(+w[1], { n: +w[1], spans: [] });
    if (w[0] !== "music-span" || !tracks.has(+w[1])) continue;
    const path = w.slice(6).join(" ");
    tracks.get(+w[1]).spans.push({ path: w[2] === "silence" ? "-" : path.replace(/^\/in\//, ""),
                                   offset: +w[3], bytes: +w[4], bigEndian: w[5] === "1" });
  }
  return [...tracks.values()];
}

self.onmessage = async (ev) => {
  const lines = [];
  try {
    // Names composed (NFC), as the disc's ISO 9660 names come out of an image: a
    // macOS folder gives them decomposed ("a" + U+0308), and the game's file system
    // here matches names byte for byte.
    const files = ev.data.files.map((f) => ({ path: f.path.normalize("NFC"), file: f.file }));
    // { musicOnly: true }: only the tracks, for a copy already stored (pux.js).
    if (ev.data.musicOnly) {
      post({ music: await musicSpans(files) });
      return;
    }
    const { FS, exit } = await run(files, (from) => ["--no-music", from, "/out"], lines, true);
    if (exit !== 0) {
      const why = lines.filter((l) => l.startsWith("pux-install: ")).map((l) => plain(l.slice(13))).join("\n");
      post({ failed: why || `pux-install stopped (exit ${exit})` });
      return;
    }
    // "<release>: <n> files of the game, <MB> MB, in /out"
    const summary = lines.find((l) => / files of the game, /.test(l)) || "";
    const name = summary.slice(0, summary.lastIndexOf(": ", summary.indexOf(" files of the game")));
    // The release, from pux-exe.dat's header (docs/formats/pux-exe-dat.md): 1 PT-BR,
    // 2 PUE1, 3 PUE2 (which asks for its language).
    const dat = FS.readFile("/out/pux-exe.dat");
    const release = new DataView(dat.buffer, dat.byteOffset).getUint32(12, true);
    const paths = walk(FS, "/out", "", []);
    const db = await store.open();
    await store.clear(db);
    let bytes = 0, batch = [], stored = 0;
    for (const p of paths) {
      const data = FS.readFile(`/out/${p}`);
      bytes += data.length;
      batch.push([p, data]);
      if (batch.length === 40) {
        await store.put(db, batch);
        stored += batch.length;
        batch = [];
        post({ stored, of: paths.length });
      }
      FS.unlink(`/out/${p}`);
    }
    if (batch.length) await store.put(db, batch);
    // The CD music: the tracks the image has (none from an .iso or a folder); the
    // page saves them as Music/TrackNN.ogg (music-worker.js).
    const music = await musicSpans(files);
    const info = { release, name, files: paths.length, bytes, tracks: music.map((t) => t.n), saved: [],
                   when: new Date().toISOString() };
    await store.setCopy(db, info);
    db.close();
    post({ done: info, music });
  } catch (e) {
    post({ failed: String(e && e.message || e), stack: String(e && e.stack || "") });
  }
};
