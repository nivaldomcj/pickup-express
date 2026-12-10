// The page's music encoder (ROADMAP 10.7.5, docs/port/web.md): one CD-audio track
// of the dropped image to Ogg Vorbis, by pux-oggenc compiled to WebAssembly
// (pux-oggenc-web.mjs), reading only the track's spans of the image's files
// (WORKERFS). The page keeps a few of these busy, one track each.
//
// In:  { n, files: [{ path, file }], spans: [{ path, offset, bytes, bigEndian }], quality }
// Out: { progress }  percent; { done: Uint8Array } (transferred) or { failed: message }
import createPuxOggenc from "./pux-oggenc-web.mjs";

self.onmessage = async (ev) => {
  const { files, spans, quality } = ev.data;
  const lines = [];
  try {
    let exit = null;
    const m = await createPuxOggenc({
      print: (l) => {
        if (l.startsWith("progress ")) self.postMessage({ progress: +l.slice(9) });
        else lines.push(l);
      },
      printErr: (l) => lines.push(l),
      onExit: (code) => { exit = code; },
    });
    m.FS.mkdir("/in");
    // the files by index: their names may hold anything
    m.FS.mount(m.WORKERFS, { blobs: files.map((f, i) => ({ name: `f${i}`, data: f.file })) }, "/in");
    const index = new Map(files.map((f, i) => [f.path, `/in/f${i}`]));
    const args = ["/track.ogg", String(quality)];
    for (const s of spans) args.push(s.path === "-" ? "-" : index.get(s.path), String(s.offset), String(s.bytes), s.bigEndian ? "1" : "0");
    try {
      m.callMain(args);
    } catch (e) {
      if (!(e && e.name === "ExitStatus")) throw e;
    }
    if ((exit ?? 0) !== 0) {
      self.postMessage({ failed: lines.join("\n") || `pux-oggenc stopped (exit ${exit})` });
      return;
    }
    const ogg = m.FS.readFile("/track.ogg");
    self.postMessage({ done: ogg }, [ogg.buffer]);
  } catch (e) {
    self.postMessage({ failed: String((e && e.message) || e) });
  }
};
