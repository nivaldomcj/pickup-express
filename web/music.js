// The CD music on the web page (ROADMAP 10.7.5, docs/port/web.md). Only a .cue/.bin
// or CloneCD image has the CD-audio tracks. While the dropped image is at hand (the
// session that installs the copy, or one where the player gives it again):
//   - the game reads a track straight from the image (its spans, File.slice), as a
//     WAV (has, read: the game's Module.puxMusic, src/web/music.cpp)
//   - a few workers (music-worker.js) encode the tracks not saved yet to Ogg Vorbis,
//     stored as Music/TrackNN.ogg beside the game's files; track 2 (the menus) first,
//     and a track the game asks for moves to the front (a town's, when a race starts)
// Later visits play the saved tracks from the game's folder; the others are silent,
// as the original without its CD.
import * as store from "./store.js";

const QUALITY = 0.6;  // libvorbis's VBR quality: about 190 kbps on this music (10.10)

const name = (n) => `Music/Track${String(n).padStart(2, "0")}.ogg`;

// How many tracks to encode at once: the game's thread keeps a core; phones one.
function workerCount() {
  if (/Mobi|Android|iPhone|iPad/i.test(navigator.userAgent)) return 1;
  return Math.max(1, Math.min(3, (navigator.hardwareConcurrency || 2) - 2));
}

export class Music {
  // db, info: the stored copy (store.js); files: the dropped files [{ path, file }];
  // tracks: the image's tracks (install-worker.js musicSpans); onchange(): the page's
  // notice to update.
  constructor(db, info, files, tracks, onchange) {
    this.db = db;
    this.info = info;
    this.files = new Map(files.map((f) => [f.path.normalize("NFC"), f.file]));
    this.tracks = new Map(tracks.map((t) => [t.n, t]));
    this.queue = tracks.map((t) => t.n).filter((n) => !info.saved.includes(n));
    this.busy = new Set();
    this.failed = [];
    this.onchange = onchange;
  }

  // For the game (Module.puxMusic).
  has(n) {
    return this.tracks.has(n);
  }
  async read(n) {
    const t = this.tracks.get(n);
    if (!t) return null;
    this.prioritize(n);
    const bytes = t.spans.reduce((a, s) => a + s.bytes, 0);
    const wav = new Uint8Array(44 + bytes);
    const v = new DataView(wav.buffer);
    wav.set([82, 73, 70, 70], 0);   // RIFF
    v.setUint32(4, 36 + bytes, true);
    wav.set([87, 65, 86, 69, 102, 109, 116, 32], 8);  // WAVEfmt
    v.setUint32(16, 16, true);
    v.setUint16(20, 1, true);       // PCM
    v.setUint16(22, 2, true);       // stereo
    v.setUint32(24, 44100, true);
    v.setUint32(28, 176400, true);
    v.setUint16(32, 4, true);
    v.setUint16(34, 16, true);
    wav.set([100, 97, 116, 97], 36);  // data
    v.setUint32(40, bytes, true);
    let at = 44;
    for (const s of t.spans) {
      if (s.path !== "-") {
        const part = new Uint8Array(await this.files.get(s.path).slice(s.offset, s.offset + s.bytes).arrayBuffer());
        if (part.length !== s.bytes) throw new Error(`${s.path} ends early`);
        if (s.bigEndian) for (let i = 0; i + 1 < part.length; i += 2) [part[i], part[i + 1]] = [part[i + 1], part[i]];
        wav.set(part, at);
      }
      at += s.bytes;
    }
    return wav;
  }

  prioritize(n) {
    const i = this.queue.indexOf(n);
    if (i > 0) this.queue.unshift(...this.queue.splice(i, 1));
  }

  // What is left: { saved, of, busy } (tools/web/run.mjs reads it as pux.music).
  state() {
    return { saved: this.info.saved.length, of: this.info.tracks.length, busy: this.busy.size + this.queue.length,
             failed: this.failed.length };
  }

  start() {
    for (let i = workerCount(); i > 0; --i) this.next();
    this.onchange();
  }

  next() {
    const n = this.queue.shift();
    if (n === undefined) return;
    const t = this.tracks.get(n);
    this.busy.add(n);
    const files = [...new Set(t.spans.map((s) => s.path).filter((p) => p !== "-"))].map((path) => ({ path, file: this.files.get(path) }));
    const w = new Worker(new URL("./music-worker.js", import.meta.url), { type: "module" });
    const t0 = performance.now();
    w.onmessage = async (ev) => {
      const m = ev.data;
      if (m.progress !== undefined) return;
      w.terminate();
      if (m.done) {
        await store.put(this.db, [[name(n), m.done]]);
        if (!this.info.saved.includes(n)) this.info.saved.push(n);
        this.info.saved.sort((a, b) => a - b);
        await store.setCopy(this.db, this.info);
        console.log(`music: track ${n} saved, ${(m.done.length / 1e6).toFixed(1)} MB in ${((performance.now() - t0) / 1000).toFixed(1)} s`);
      } else {
        this.failed.push(n);
        console.log(`music: track ${n}: ${m.failed}`);
      }
      this.busy.delete(n);
      this.onchange();
      this.next();
    };
    w.onerror = (e) => w.onmessage({ data: { failed: e.message || "the encoder failed" } });
    w.postMessage({ n, files, spans: t.spans, quality: QUALITY });
  }

  // The page's notice.
  notice() {
    const { saved, of, busy } = this.state();
    if (busy) return `Music: ${saved} of ${of} tracks saved in this browser, the others being saved. Keep this page open until then; the game plays them from your image meanwhile.`;
    if (this.failed.length) return `Music: ${saved} of ${of} tracks saved; tracks ${this.failed.join(", ")} could not be.`;
    return `Music: all ${of} tracks saved in this browser.`;
  }
}
