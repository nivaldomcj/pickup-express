#!/usr/bin/env node
// The web build in a browser without a person (ROADMAP 10.7.2, docs/port/web.md):
// starts Chrome headless (or visible with --show), opens the page, and waits for
// the game to end (window.pux.exit); writes the page's output and the shots the
// address asked for (&shot=<frame>:<name>) into the out folder. Talks to Chrome
// through its DevTools protocol, with Node's own WebSocket: no packages.
//
//   node tools/web/run.mjs <url> <out folder> [--timeout <s>] [--show] [--chrome <path>] [--get <path> ...]
//                          [--profile <dir>] [--install <file> ... | --install-folder <dir>]
//                          [--browser firefox|safari]
//
// e.g. node tools/web/run.mjs 'http://127.0.0.1:8000/?dev=ptbr&hidden&script=/scripts/express-end.txt&shot=600:menu.ppm' captures/web/run1
// Exit status: the game's, or 2 when it did not end in time.
import { spawn } from "node:child_process";
import { mkdtempSync, mkdirSync, writeFileSync, readFileSync, existsSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";

const argv = process.argv.slice(2);
const opt = (name, def) => {
  const i = argv.indexOf(name);
  if (i < 0) return def;
  const v = argv[i + 1];
  argv.splice(i, 2);
  return v;
};
const flag = (name) => {
  const i = argv.indexOf(name);
  if (i < 0) return false;
  argv.splice(i, 1);
  return true;
};
const timeout = Number(opt("--timeout", "900")) * 1000;
const chrome = opt("--chrome", "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome");
// --browser firefox|safari: the other browsers (webdriver.mjs): a scripted run only
// (the exit, the page's log, --get, the shots, a screenshot).
const browser = opt("--browser", "chrome");
// --debugger: Chrome's debugger on from the start (slower wasm), so a page whose
// thread loops can still be paused and its call stack written (a hung run).
const debuggerOn = flag("--debugger");
const pauseEval = opt("--pause-eval", null);
const show = flag("--show");
const gets = [];  // --get <path>: a file of the game's file system, copied out at the end
for (let g; (g = opt("--get", null)) !== null;) gets.push(g);
// --profile <dir>: Chrome's profile kept there (the page's IndexedDB across runs),
// else a new one each run.
const keepProfile = opt("--profile", null);
// --install <file> (repeatable) or --install-folder <dir>: given to the page's file
// input (#files, or the folder one) once it asks; then the run waits for the copy to
// be stored and writes the stored files' SHA-256 list (hashes.txt) and ends.
const installs = [];
for (let g; (g = opt("--install", null)) !== null;) installs.push(g);
const installFolder = opt("--install-folder", null);
// --input <selector>: the file input --install fills (default #files, #folder for
// --install-folder), once it exists; e.g. #again, the stored copy's "give the image
// again" (then only --wait-music applies).
const input = opt("--input", null);
// --drop <path> (repeatable): files or folders dropped on the page's drop zone
// instead (a real drag and drop, DevTools' Input.dispatchDragEvent).
const drops = [];
for (let g; (g = opt("--drop", null)) !== null;) drops.push(g);
// --until <state>: ends (exit 0) once pux.state is that, instead of waiting for the
// game's exit. --eval <expression> (repeatable): evaluated at the end (promises
// awaited), the results in eval.txt, one JSON line each.
const until = opt("--until", null);
// After an install: --wait-exit waits for the game's exit too (an address with
// ?play starts it), --wait-music until the page has saved the CD music.
const waitExit = flag("--wait-exit");
const waitMusic = flag("--wait-music");
// --then <address> (Firefox, Safari): opened after an install, in the same browser.
const then = opt("--then", null);
const evals = [];
for (let g; (g = opt("--eval", null)) !== null;) evals.push(g);
const [url, outDir] = argv;
if (!url || !outDir) {
  console.error("usage: run.mjs <url> <out folder> [--timeout <s>] [--show] [--chrome <path>]");
  process.exit(64);
}
mkdirSync(outDir, { recursive: true });
if (browser !== "chrome") {
  const { run } = await import("./webdriver.mjs");
  process.exit(await run({ browser, url, outDir, timeout, gets, show, installs, then, waitMusic }));
}

const profile = keepProfile || mkdtempSync(join(tmpdir(), "pux-chrome-"));
if (keepProfile) {
  mkdirSync(keepProfile, { recursive: true });
  try { rmSync(join(keepProfile, "DevToolsActivePort")); } catch {}
}
const args = [`--user-data-dir=${profile}`, "--remote-debugging-port=0", "--no-first-run", "--no-default-browser-check",
  "--autoplay-policy=no-user-gesture-required", "--disable-background-timer-throttling",
  "--disable-renderer-backgrounding", "--disable-backgrounding-occluded-windows", "--window-size=1400,1100"];
if (!show) args.push("--headless=new");
args.push("about:blank");
const proc = spawn(chrome, args, { stdio: ["ignore", "ignore", "pipe"] });
let chromeErr = "";
proc.stderr.on("data", (d) => { chromeErr += d; });

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
let port = 0;
for (let i = 0; i < 100 && !port; ++i) {
  await sleep(100);
  const f = join(profile, "DevToolsActivePort");
  if (existsSync(f)) port = Number(readFileSync(f, "utf8").split("\n")[0]);
}
if (!port) {
  console.error("Chrome did not start:", chromeErr.slice(0, 2000));
  process.exit(3);
}
const targets = await (await fetch(`http://127.0.0.1:${port}/json/list`)).json();
const page = targets.find((t) => t.type === "page");
const ws = new WebSocket(page.webSocketDebuggerUrl);
await new Promise((r, j) => { ws.onopen = r; ws.onerror = j; });
let nextId = 1;
const pending = new Map();
const lines = [];
const t0 = Date.now();
ws.onmessage = (ev) => {
  const m = JSON.parse(ev.data);
  if (m.id && pending.has(m.id)) {
    pending.get(m.id)(m);
    pending.delete(m.id);
  } else if (m.method === "Runtime.consoleAPICalled") {
    const text = m.params.args.map((a) => a.value ?? a.description ?? "").join(" ");
    lines.push(`[${((Date.now() - t0) / 1000).toFixed(1)}] ${text}`);
  } else if (m.method === "Runtime.exceptionThrown") {
    lines.push(`[exception] ${m.params.exceptionDetails.exception?.description ?? m.params.exceptionDetails.text}`);
  } else if (m.method === "Debugger.paused") {
    // a hung page paused (below): where its thread was
    lines.push("run.mjs: the page's thread, paused:");
    for (const f of m.params.callFrames.slice(0, 40)) lines.push(`  ${f.functionName || "?"} (${f.url.split("/").pop()}:${f.location.lineNumber}:${f.location.columnNumber})`);
    // --pause-eval <expression>: evaluated in the top frame (its locals)
    // (in each of the first five JavaScript frames)
    if (pauseEval) {
      m.params.callFrames.slice(0, 5).forEach((f, n) => {
        const id = nextId++;
        pending.set(id, (r) => lines.push(`run.mjs: in paused frame ${n} (${f.functionName}): ${JSON.stringify(r.result?.result?.value ?? r.result?.result?.description ?? r.error).slice(0, 300)}`));
        ws.send(JSON.stringify({ id, method: "Debugger.evaluateOnCallFrame", params: { callFrameId: f.callFrameId, expression: pauseEval, returnByValue: true } }));
      });
    }
  } else if (m.method === "Log.entryAdded") {
    lines.push(`[${m.params.entry.level}] ${m.params.entry.text}${m.params.entry.url ? ` (${m.params.entry.url})` : ""}`);
  }
};
// A call the page does not answer in 30 s (its thread spinning) gives an error, so
// the run still ends and writes what it has.
let hung = false;
const send = (method, params = {}) => new Promise((r) => {
  const id = nextId++;
  const timer = setTimeout(() => {
    pending.delete(id);
    if (!hung) lines.push(`run.mjs: the page does not answer (${method})`);
    hung = true;
    r({ error: { message: "the page does not answer" } });
  }, 30000);
  pending.set(id, (m) => {
    clearTimeout(timer);
    r(m);
  });
  ws.send(JSON.stringify({ id, method, params }));
});
const evaluate = async (expression) => (await send("Runtime.evaluate", { expression, returnByValue: true })).result?.result?.value;

await send("Runtime.enable");
await send("Log.enable");
await send("Page.enable");
if (debuggerOn) await send("Debugger.enable");
await send("Page.navigate", { url });

let exit;
if (input) {
  await send("DOM.enable");
  while (Date.now() - t0 < timeout && !(await evaluate(`!!document.querySelector(${JSON.stringify(input)})`))) await sleep(200);
  const doc = await send("DOM.getDocument", {});
  const node = await send("DOM.querySelector", { nodeId: doc.result.root.nodeId, selector: input });
  const r = await send("DOM.setFileInputFiles", { nodeId: node.result.nodeId, files: installs });
  if (r.error) lines.push(`run.mjs: setFileInputFiles: ${r.error.message}`);
  let m;
  await sleep(1000);
  while (Date.now() - t0 < timeout) {
    m = await evaluate("JSON.stringify(pux.music())");
    if (m !== "null" && JSON.parse(m).busy === 0) break;
    await sleep(1000);
  }
  lines.push(`run.mjs: music ${m} after ${((Date.now() - t0) / 1000).toFixed(0)} s`);
  exit = m !== "null" && JSON.parse(m).busy === 0 ? 0 : 1;
} else if (installs.length || installFolder || drops.length) {
  await send("DOM.enable");
  while (Date.now() - t0 < timeout && (await evaluate("window.pux && pux.state")) !== "asking") await sleep(200);
  if (drops.length) {
    const box = await evaluate("(() => { const r = document.getElementById('drop').getBoundingClientRect(); return [r.x + r.width / 2, r.y + r.height / 2]; })()");
    const data = { items: [], files: drops, dragOperationsMask: 1 };
    for (const type of ["dragEnter", "dragOver", "drop"]) {
      const r = await send("Input.dispatchDragEvent", { type, x: box[0], y: box[1], data });
      if (r.error) lines.push(`run.mjs: ${type}: ${r.error.message}`);
    }
  } else {
    const doc = await send("DOM.getDocument", {});
    const node = await send("DOM.querySelector", { nodeId: doc.result.root.nodeId, selector: installFolder ? "#folder" : "#files" });
    const r = await send("DOM.setFileInputFiles", { nodeId: node.result.nodeId, files: installFolder ? [installFolder] : installs });
    if (r.error) lines.push(`run.mjs: setFileInputFiles: ${r.error.message}`);
  }
  let state;
  while (Date.now() - t0 < timeout) {
    await sleep(1000);
    state = await evaluate("pux.failed ? 'failed: ' + pux.failed : pux.state");
    if (state === "ready" || state === "playing" || state.startsWith("failed")) break;
  }
  lines.push(`run.mjs: install ${state} after ${((Date.now() - t0) / 1000).toFixed(0)} s`);
  if (state === "ready" || state === "playing") {
    exit = 0;
    if (waitExit) {
      exit = undefined;
      while (Date.now() - t0 < timeout && (exit === undefined || exit === null)) {
        await sleep(1000);
        exit = await evaluate("pux.exit");
      }
      lines.push(`run.mjs: game exit ${exit} after ${((Date.now() - t0) / 1000).toFixed(0)} s`);
    }
    if (waitMusic) {
      let m;
      while (Date.now() - t0 < timeout) {
        m = await evaluate("JSON.stringify(pux.music())");
        if (m === "null" || JSON.parse(m).busy === 0) break;
        await sleep(1000);
      }
      lines.push(`run.mjs: music ${m} after ${((Date.now() - t0) / 1000).toFixed(0)} s`);
    }
    const r2 = await send("Runtime.evaluate", { expression: "pux.hashes()", awaitPromise: true, returnByValue: true });
    writeFileSync(join(outDir, "hashes.txt"), r2.result?.result?.value ?? "");
  } else {
    exit = 1;
  }
} else if (until) {
  let state;
  while (Date.now() - t0 < timeout) {
    await sleep(250);
    state = await evaluate("window.pux && pux.state");
    if (state === until) break;
  }
  lines.push(`run.mjs: state ${state} after ${((Date.now() - t0) / 1000).toFixed(0)} s`);
  exit = state === until ? 0 : 1;
} else {
  while (Date.now() - t0 < timeout && !hung) {
    await sleep(1000);
    exit = await evaluate("window.pux && window.pux.exit");
    if (exit !== undefined && exit !== null) break;
  }
  if (hung) {
    // the debugger interrupts even a loop in the wasm: its call stack, then the run ends
    for (const method of debuggerOn ? ["Debugger.pause"] : ["Debugger.enable", "Debugger.pause"]) {
      const id = nextId++;
      pending.set(id, (m) => lines.push(`run.mjs: ${method}: ${JSON.stringify(m.error || m.result).slice(0, 200)}`));
      ws.send(JSON.stringify({ id, method, params: {} }));
    }
    await sleep(15000);
    if (!lines.some((l) => l.startsWith("run.mjs: the page's thread, paused"))) {
      lines.push("run.mjs: no pause; Runtime.terminateExecution");
      ws.send(JSON.stringify({ id: nextId++, method: "Runtime.terminateExecution", params: {} }));
      await sleep(5000);
    }
  }
}
if (evals.length) {
  const results = [];
  for (const e of evals) {
    const r = await send("Runtime.evaluate", { expression: e, awaitPromise: true, returnByValue: true });
    results.push(JSON.stringify(r.result?.result?.value ?? r.result?.exceptionDetails?.text ?? null));
  }
  writeFileSync(join(outDir, "eval.txt"), results.join("\n") + "\n");
}
const shotList = new URL(url).searchParams.get("shot");
if (shotList) {
  for (const item of shotList.split(",")) {
    const name = item.slice(item.indexOf(":") + 1);
    const b64 = await evaluate(`(() => { try { return pux.read("/shots/${name}"); } catch (e) { return null; } })()`);
    if (b64) writeFileSync(join(outDir, name), Buffer.from(b64, "base64"));
    else lines.push(`run.mjs: no shot ${name}`);
  }
}
for (const path of gets) {
  const b64 = await evaluate(`(() => { try { return pux.read(${JSON.stringify(path)}); } catch (e) { return null; } })()`);
  if (b64) writeFileSync(join(outDir, path.split("/").pop()), Buffer.from(b64, "base64"));
  else lines.push(`run.mjs: no file ${path}`);
}
lines.push(`run.mjs: canvas ${await evaluate("(() => { const c = document.getElementById('canvas'); const g = c.getContext('webgl2'); return `${c.width}x${c.height}, drawing buffer ${g ? g.drawingBufferWidth + 'x' + g.drawingBufferHeight : '?'}, css ${c.clientWidth}x${c.clientHeight}, dpr ${devicePixelRatio}`; })()")}`);
// The page as it looks at the end (the canvas scaled by the page: not the game's pixels).
const png = await send("Page.captureScreenshot", { format: "png" });
if (png.result?.data) writeFileSync(join(outDir, "page.png"), Buffer.from(png.result.data, "base64"));
writeFileSync(join(outDir, "console.txt"), lines.join("\n") + "\n");
const secs = ((Date.now() - t0) / 1000).toFixed(0);
console.log(exit === undefined || exit === null ? `did not end in ${timeout / 1000} s` : `exit ${exit} after ${secs} s`);
ws.close();
proc.kill();
await sleep(500);
if (!keepProfile) try { rmSync(profile, { recursive: true, force: true }); } catch {}
process.exit(exit === undefined || exit === null ? 2 : exit);
