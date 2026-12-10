// run.mjs --browser firefox|safari (ROADMAP 10.7.7, docs/port/web.md): the scripted
// runs in the other browsers, through their WebDriver protocols with Node's own
// fetch and WebSocket (no packages): Firefox headless over WebDriver BiDi, Safari
// over WebDriver (safaridriver; a visible window, Safari has no headless mode, and
// its "Allow Remote Automation" must be on: `safaridriver --enable` once).
// Fewer features than Chrome's DevTools path: the page's address, its exit, its log
// (window.pux.log, the console lines it wrote), --get files, a screenshot; --install
// (the files given to the page's file input, then the stored files' hashes and, with
// --wait-music, the music saved) and --then <address> (opened after the install, in
// the same browser: e.g. ?play with a script, on the stored copy).
import { spawn } from "node:child_process";
import { mkdtempSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

async function firefox(show) {
  const profile = mkdtempSync(join(tmpdir(), "pux-firefox-"));
  // the autoplay rule off (the sound), as Chrome's --autoplay-policy
  writeFileSync(join(profile, "user.js"), 'user_pref("media.autoplay.default", 0);\nuser_pref("media.autoplay.blocking_policy", 0);\n');
  const args = ["-profile", profile, "-no-remote", "--remote-debugging-port", "0"];
  if (!show) args.push("-headless");
  const proc = spawn("/Applications/Firefox.app/Contents/MacOS/firefox", args, { stdio: ["ignore", "ignore", "pipe"] });
  let err = "";
  const at = await new Promise((ok, fail) => {
    proc.stderr.on("data", (d) => {
      err += d;
      const m = /WebDriver BiDi listening on (ws:\/\/\S+)/.exec(err);
      if (m) ok(m[1]);
    });
    setTimeout(() => fail(new Error(`Firefox did not start: ${err.slice(0, 1000)}`)), 20000);
  });
  const ws = new WebSocket(`${at}/session`);
  await new Promise((r, j) => { ws.onopen = r; ws.onerror = j; });
  let next = 1;
  const pending = new Map();
  ws.onmessage = (ev) => {
    const m = JSON.parse(ev.data);
    if (m.id && pending.has(m.id)) pending.get(m.id)(m), pending.delete(m.id);
  };
  const send = (method, params = {}) => new Promise((r) => {
    const id = next++;
    pending.set(id, r);
    ws.send(JSON.stringify({ id, method, params }));
  });
  await send("session.new", { capabilities: {} });
  const tree = await send("browsingContext.getTree", {});
  const context = tree.result.contexts[0].context;
  await send("browsingContext.setViewport", { context, viewport: { width: 1400, height: 1100 } });
  const value = (v) => {
    if (!v) return undefined;
    if (v.type === "array") return v.value.map(value);
    if (v.type === "null" || v.type === "undefined") return undefined;
    return v.value;
  };
  return {
    name: "Firefox",
    navigate: (url) => send("browsingContext.navigate", { context, url, wait: "none" }),
    evaluate: async (expression) => {
      const r = await send("script.evaluate", { expression, target: { context }, awaitPromise: true, resultOwnership: "none" });
      return r.result && r.result.type === "success" ? value(r.result.result) : undefined;
    },
    screenshot: async () => (await send("browsingContext.captureScreenshot", { context })).result?.data,
    setFiles: async (selector, files) => {
      const r = await send("script.evaluate", { expression: `document.querySelector(${JSON.stringify(selector)})`, target: { context }, awaitPromise: false, resultOwnership: "root" });
      const sharedId = r.result?.result?.sharedId;
      if (!sharedId) return `no ${selector}`;
      const s = await send("input.setFiles", { context, element: { sharedId }, files });
      return s.error ? `${s.error}: ${s.message}` : null;
    },
    close: async () => {
      await send("session.end", {});
      proc.kill();
      await sleep(500);
      try { rmSync(profile, { recursive: true, force: true }); } catch {}
    },
  };
}

async function safari() {
  const port = 4444 + Math.floor(Math.random() * 1000);
  const proc = spawn("/usr/bin/safaridriver", ["-p", String(port)], { stdio: ["ignore", "ignore", "pipe"] });
  const base = `http://127.0.0.1:${port}`;
  let session;
  for (let i = 0; i < 50 && !session; ++i) {
    await sleep(200);
    try {
      const r = await (await fetch(`${base}/session`, { method: "POST", body: JSON.stringify({ capabilities: { alwaysMatch: { browserName: "safari" } } }) })).json();
      if (r.value && r.value.sessionId) session = r.value.sessionId;
      else if (r.value && r.value.error) throw new Error(`safaridriver: ${r.value.message}`);
    } catch (e) {
      if (String(e.message).startsWith("safaridriver")) throw e;
    }
  }
  if (!session) throw new Error("safaridriver did not start");
  const call = async (method, path, body) =>
    (await (await fetch(`${base}/session/${session}${path}`, { method, body: body ? JSON.stringify(body) : undefined })).json()).value;
  await call("POST", "/window/rect", { width: 1400, height: 1100 });
  return {
    name: "Safari",
    navigate: (url) => call("POST", "/url", { url }),
    evaluate: async (expression) => {
      const v = await call("POST", "/execute/async", { script: `const done = arguments[0]; Promise.resolve(${expression}).then(done, (e) => done(undefined));`, args: [] });
      return v && v.error ? undefined : v;
    },
    screenshot: () => call("GET", "/screenshot"),
    setFiles: async (selector, files) => {
      const e = await call("POST", "/element", { using: "css selector", value: selector });
      const id = e && e["element-6066-11e4-a52e-4f735466cecf"];
      if (!id) return `no ${selector}: ${JSON.stringify(e)}`;
      const r = await call("POST", `/element/${id}/value`, { text: files.join("\n") });
      return r && r.error ? `${r.error}: ${r.message}` : null;
    },
    close: async () => {
      await call("DELETE", "");
      proc.kill();
    },
  };
}

export async function run({ browser, url, outDir, timeout, gets, show, installs = [], then: thenUrl = null, waitMusic = false }) {
  let then = thenUrl;
  const b = browser === "firefox" ? await firefox(show) : await safari();
  const t0 = Date.now();
  const at = () => `${((Date.now() - t0) / 1000).toFixed(0)} s`;
  const notes = [];
  await b.navigate(url);
  if (installs.length) {
    while (Date.now() - t0 < timeout && (await b.evaluate("window.pux && pux.state")) !== "asking") await sleep(500);
    const err = await b.setFiles("#files", installs);
    if (err) notes.push(`run.mjs: setFiles: ${err}`);
    let state;
    while (Date.now() - t0 < timeout) {
      await sleep(1000);
      state = await b.evaluate("pux.failed ? 'failed: ' + pux.failed : pux.state");
      if (state === "ready" || state === "playing" || String(state).startsWith("failed")) break;
    }
    notes.push(`run.mjs: install ${state} after ${at()}`);
    if (state !== "ready" && state !== "playing") {
      notes.push(`run.mjs: the page says: ${String(await b.evaluate("document.body.innerText")).replace(/\s+/g, " ").slice(0, 600)}`);
      notes.push(...((await b.evaluate("pux.log")) || []).map((l) => `  ${l}`));
      then = null;
    }
    if (waitMusic) {
      let m;
      while (Date.now() - t0 < timeout) {
        m = await b.evaluate("JSON.stringify(pux.music())");
        if (!m || m === "null" || JSON.parse(m).busy === 0) break;
        await sleep(1000);
      }
      notes.push(`run.mjs: music ${m} after ${at()}`);
    }
    writeFileSync(join(outDir, "hashes.txt"), (await b.evaluate("pux.hashes()")) || "");
    if (then) {
      notes.push(`run.mjs: then ${then}`);
      await b.navigate(then);
      await sleep(2000);
    }
  }
  let exit;
  while (Date.now() - t0 < timeout) {
    await sleep(1000);
    exit = await b.evaluate("window.pux && window.pux.exit");
    if (exit !== undefined && exit !== null) break;
  }
  const lines = [`run.mjs: ${b.name}, ${await b.evaluate("navigator.userAgent")}`, ...notes];
  lines.push(...((await b.evaluate("window.pux ? pux.log : []")) || []));
  for (const g of gets) {
    const data = await b.evaluate(`(() => { try { return pux.read(${JSON.stringify(g)}); } catch (e) { return null; } })()`);
    if (data) writeFileSync(join(outDir, g.split("/").pop()), Buffer.from(data, "base64"));
    else lines.push(`run.mjs: no file ${g}`);
  }
  for (const s of (new URL(then || url).searchParams.get("shot") || "").split(",").filter(Boolean)) {
    const name = s.slice(s.indexOf(":") + 1);
    const data = await b.evaluate(`(() => { try { return pux.read("/shots/${name}"); } catch (e) { return null; } })()`);
    if (data) writeFileSync(join(outDir, name), Buffer.from(data, "base64"));
  }
  const png = await b.screenshot();
  if (png) writeFileSync(join(outDir, "page.png"), Buffer.from(png, "base64"));
  writeFileSync(join(outDir, "console.txt"), lines.join("\n") + "\n");
  await b.close();
  const done = exit !== undefined && exit !== null;
  console.log(done ? `exit ${exit} after ${((Date.now() - t0) / 1000).toFixed(0)} s` : `did not end in ${timeout / 1000} s`);
  return done ? Number(exit) : 2;
}
