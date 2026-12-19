import http from "node:http";
import fs from "node:fs";
import path from "node:path";
import { spawn } from "node:child_process";

export const root = path.resolve(import.meta.dirname, "..");
export const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const types = { ".js": "text/javascript", ".wasm": "application/wasm", ".html": "text/html" };

export async function openPlay(query, { flags = [], url, script } = {}) {
  const server = http.createServer((req, res) => {
    const p = decodeURIComponent(new URL(req.url, "http://x").pathname);
    const file = p === "/" ? path.join(import.meta.dirname, "page.html") : p.startsWith("/elf/") || p.startsWith("/jogo/") ? path.join(root, p) : path.join(root, "builds", p);
    res.setHeader("Cross-Origin-Opener-Policy", "same-origin");
    res.setHeader("Cross-Origin-Embedder-Policy", "require-corp");
    res.setHeader("Cross-Origin-Resource-Policy", "same-origin");
    res.setHeader("Cache-Control", "no-store");
    if (req.method === "POST" && p.startsWith("/salvar/")) {
      const out = fs.createWriteStream(path.join(root, "jogo", path.basename(p)));
      req.pipe(out);
      return out.on("finish", () => res.end());
    }
    if (!fs.existsSync(file)) { res.statusCode = 404; return res.end(); }
    res.setHeader("Content-Type", types[path.extname(file)] ?? "application/octet-stream");
    const { size } = fs.statSync(file);
    const range = req.headers.range?.match(/bytes=(\d+)-(\d+)/);
    const start = range ? +range[1] : 0, end = range ? Math.min(+range[2], size - 1) : size - 1;
    res.setHeader("Content-Length", end - start + 1);
    if (range) { res.statusCode = 206; res.setHeader("Content-Range", `bytes ${start}-${end}/${size}`); }
    if (req.method === "HEAD") return res.end();
    fs.createReadStream(file, { start, end }).pipe(res);
  });
  await new Promise((r) => server.listen(0, "127.0.0.1", r));
  const userDir = fs.mkdtempSync(path.join(root, "chrome-"));
  const chrome = spawn(process.env.NAVEGADOR ?? "C:/Program Files/Google/Chrome/Application/chrome.exe", [
    "--headless=new", "--remote-debugging-port=0", `--user-data-dir=${userDir}`, "--no-first-run", "--no-default-browser-check",
    ...(url ? [] : ["--autoplay-policy=no-user-gesture-required"]), "--mute-audio", "--window-size=1280,800", "--disable-background-timer-throttling",
    ...flags, "about:blank"], { stdio: ["ignore", "ignore", "pipe"] });
  const wsUrl = await new Promise((r) => { let b = ""; chrome.stderr.on("data", (d) => { b += d; const m = b.match(/ws:\/\/\S+/); if (m) r(m[0]); }); });
  const ws = new WebSocket(wsUrl);
  await new Promise((r) => (ws.onopen = r));
  let id = 0;
  const pend = new Map();
  const threads = [];
  ws.onmessage = (ev) => {
    const m = JSON.parse(ev.data);
    if (m.id) { const p = pend.get(m.id); pend.delete(m.id); m.error ? p.rej(new Error(JSON.stringify(m.error))) : p.res(m.result); return; }
    if (m.method === "Target.attachedToTarget") { threads.push({ s: m.params.sessionId, type: m.params.targetInfo.type }); if (process.env.ERROS) send("Runtime.enable", {}, m.params.sessionId); }
    if (m.method === "Runtime.exceptionThrown") console.error("EXCECAO", m.params.exceptionDetails.exception?.description ?? m.params.exceptionDetails.text);
  };
  const send = (method, params = {}, sessionId) => new Promise((res, rej) => { const i = ++id; pend.set(i, { res, rej }); ws.send(JSON.stringify({ id: i, method, params, sessionId })); });
  const { targetId } = await send("Target.createTarget", { url: "about:blank" });
  const { sessionId } = await send("Target.attachToTarget", { targetId, flatten: true });
  await send("Target.setAutoAttach", { autoAttach: true, waitForDebuggerOnStart: false, flatten: true }, sessionId);
  await send("Page.enable", {}, sessionId);
  if (script) await send("Page.addScriptToEvaluateOnNewDocument", { source: script }, sessionId);
  await send("Page.navigate", { url: url ?? `http://127.0.0.1:${server.address().port}/?${new URLSearchParams(query)}` }, sessionId);
  const ev = async (expression) => {
    const r = await send("Runtime.evaluate", { expression, returnByValue: true, awaitPromise: true }, sessionId);
    if (r.exceptionDetails) throw new Error(r.exceptionDetails.exception?.description ?? r.exceptionDetails.text);
    return r.result.value;
  };
  for (let i = 0; i < (url ? 0 : 120); i++) { await sleep(250); const s = await ev("window.state"); if (s && s !== "loading") break; }
  const close = async () => {
    await send("Browser.close").catch(() => {});
    await new Promise((r) => (chrome.exitCode !== null ? r() : chrome.on("exit", r)));
    server.close();
    for (let i = 0; i < 10; i++) { try { fs.rmSync(userDir, { recursive: true, force: true }); break; } catch { await sleep(500); } }
  };
  return { send, ev, sessionId, threads, close };
}
