// The player's copy of the game kept in the browser (ROADMAP 10.7.3, docs/port/web.md):
// the game folder pux-install made from the dropped image, one IndexedDB record per
// file, never uploaded. Used by the page (pux.js) and the install worker.
//
// The database is "pickup-express": the site's origin (nivaldomcj.github.io) is
// shared with other projects, so the name is the project's. The game's settings
// file lives in its own database, the one Emscripten's IDBFS makes for the folder
// SETTINGS (named after it).
export const DB = "pickup-express";
export const SETTINGS = "/pickup-express-settings";

const req = (r) => new Promise((ok, fail) => { r.onsuccess = () => ok(r.result); r.onerror = () => fail(r.error); });
const done = (t) => new Promise((ok, fail) => { t.oncomplete = () => ok(); t.onerror = () => fail(t.error); t.onabort = () => fail(t.error); });

export function open() {
  const r = indexedDB.open(DB, 1);
  r.onupgradeneeded = () => {
    const db = r.result;
    db.createObjectStore("files", { keyPath: "path" });  // { path, data: Blob }
    db.createObjectStore("meta");                       // "copy": what is stored (below)
  };
  return req(r);
}

// What is stored, once every file is: { release, name, files, bytes, music, when, by }.
export async function copy(db) {
  return req(db.transaction("meta").objectStore("meta").get("copy"));
}

export async function clear(db) {
  const t = db.transaction(["files", "meta"], "readwrite");
  t.objectStore("files").clear();
  t.objectStore("meta").clear();
  await done(t);
}

// entries: [[path, Uint8Array], ...], written in one transaction.
export async function put(db, entries) {
  const t = db.transaction("files", "readwrite");
  const s = t.objectStore("files");
  for (const [path, data] of entries) s.put({ path, data: new Blob([data]) });
  await done(t);
}

export async function setCopy(db, info) {
  const t = db.transaction("meta", "readwrite");
  t.objectStore("meta").put(info, "copy");
  await done(t);
}

// Every stored file: Map path -> Uint8Array.
export async function readAll(db, progress) {
  const records = await req(db.transaction("files").objectStore("files").getAll());
  const files = new Map();
  let n = 0;
  for (const r of records) {
    files.set(r.path, new Uint8Array(await r.data.arrayBuffer()));
    if (progress && ++n % 50 === 0) progress(n, records.length);
  }
  return files;
}

// Forgets the copy and the settings (the page's ?forget).
export async function forget() {
  for (const name of [DB, SETTINGS]) {
    await new Promise((ok) => {
      const r = indexedDB.deleteDatabase(name);
      r.onsuccess = r.onerror = r.onblocked = () => ok();
    });
  }
}
