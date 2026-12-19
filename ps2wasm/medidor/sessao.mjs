import http from "node:http";
import fs from "node:fs";
import path from "node:path";
import { openPlay, root, sleep } from "./chrome.mjs";

const args = Object.fromEntries(process.argv.slice(2).map((a) => a.replace(/^--/, "").split("=")));
const dir = path.join(root, "capturas", "jogo", args.tag ?? "sessao");
fs.mkdirSync(dir, { recursive: true });
const play = await openPlay({ build: args.build, disc: args.disc ?? "nfsmw.iso", unlimited: args.unlimited ?? "0", ...(args.state ? { state: args.state } : {}) });
const { send, ev, sessionId, threads, close } = play;
const event = (type, code) => ev(`document.getElementById("outputCanvas").dispatchEvent(new KeyboardEvent("${type}",{code:"${code}",key:"${code}",bubbles:true}))`);
let count = 0;
const commands = {
  async key(code, hold = "200") { await event("keydown", code); await sleep(+hold); await event("keyup", code); return "ok"; },
  async down(code) { await event("keydown", code); return "ok"; },
  async up(code) { await event("keyup", code); return "ok"; },
  async shot(name) {
    const { data } = await send("Page.captureScreenshot", { format: "jpeg", quality: 85, clip: { x: 0, y: 0, width: 854, height: 480, scale: 1 } }, sessionId);
    const file = path.join(dir, `${name ?? String(count++).padStart(4, "0")}.jpg`);
    fs.writeFileSync(file, Buffer.from(data, "base64"));
    return file;
  },
  async fps(n = "5") { return ev(`JSON.stringify({fps: window.samples.slice(-${n}).map(x=>+x.fps.toFixed(1)), reads: window.discReads, bytes: window.discBytes, state: window.state.slice(0,300)})`); },
  async logs(n = "20") { return ev(`window.logs.slice(-${n}).map(l=>String(l).slice(0,400)).join("\\n")`); },
  async stdout() { return ev("window.ps2stdout()"); },
  async save(name) { return ev(`window.saveState("${name}")`); },
  async load(name) { return ev(`window.loadState("${name}")`); },
  async ev(expression) { return String(await ev(expression)); },
  async wait(ms) { await sleep(+ms); return "ok"; },
  async profile(secs = "5") {
    const workers = threads.filter((t) => t.type === "worker");
    const targets = [{ s: sessionId, type: "page" }, ...workers];
    for (const t of targets) { await send("Profiler.enable", {}, t.s); await send("Profiler.start", {}, t.s); }
    await sleep(+secs * 1000);
    const result = [];
    for (const t of targets) result.push((await send("Profiler.stop", {}, t.s)).profile);
    const file = path.join(dir, "perfil.json");
    fs.writeFileSync(file, JSON.stringify(result));
    return file;
  },
  async quit() { setTimeout(async () => { await close(); process.exit(0); }, 50); return "tchau"; },
};
http.createServer(async (req, res) => {
  let body = "";
  for await (const part of req) body += part;
  const out = [];
  for (const line of body.split("\n").filter(Boolean)) {
    const [name, ...rest] = line.split(" ");
    try { out.push(`${name}: ${await commands[name](...(name === "ev" ? [rest.join(" ")] : rest))}`); }
    catch (e) { out.push(`${name}: ERRO ${e.message}`); }
  }
  res.end(out.join("\n") + "\n");
}).listen(+(args.port ?? 8177), "127.0.0.1", () => console.log("pronto"));
