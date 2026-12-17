import fs from "node:fs";
import path from "node:path";
import { openPlay, root, sleep } from "./chrome.mjs";

const args = Object.fromEntries(process.argv.slice(2).map((a) => a.replace(/^--/, "").split("=")));
const secs = Number(args.secs ?? 60);
const every = Number(args.every ?? 10);
const tag = args.tag ?? args.build;
const keys = (args.keys ?? "").split(",").filter(Boolean).map((k) => { const [t, code, hold = "0.2"] = k.split(":"); return { t: +t, code, hold: +hold }; });
const dir = path.join(root, "capturas", "jogo", tag);
fs.rmSync(dir, { recursive: true, force: true });
fs.mkdirSync(dir, { recursive: true });
const { send, ev, sessionId, close } = await openPlay({ build: args.build, disc: args.disc ?? "nfsmw.iso", unlimited: args.unlimited ?? "0", log: args.log ?? "0" });
console.log("estado", (await ev("window.state")).slice(0, 400));
await ev(`document.getElementById("outputCanvas").focus()`);
const key = (type, code) => ev(`document.getElementById("outputCanvas").dispatchEvent(new KeyboardEvent("${type}",{code:"${code}",key:"${code}",bubbles:true}))`);
const start = Date.now();
const now = () => (Date.now() - start) / 1000;
let shot = every, seenLogs = 0;
while (now() < secs) {
  for (const k of keys) {
    if (!k.down && now() >= k.t) { k.down = true; await key("keydown", k.code); }
    if (k.down && !k.up && now() >= k.t + k.hold) { k.up = true; await key("keyup", k.code); }
  }
  if (now() >= shot) {
    const { data } = await send("Page.captureScreenshot", { format: "jpeg", quality: 80, clip: { x: 0, y: 0, width: 640, height: 480, scale: 1 } }, sessionId);
    fs.writeFileSync(path.join(dir, `${String(Math.round(shot)).padStart(4, "0")}.jpg`), Buffer.from(data, "base64"));
    const s = await ev(`JSON.stringify({fps: window.samples.slice(-${every}).map(x=>+x.fps.toFixed(1)), reads: window.discReads, bytes: window.discBytes})`);
    const logs = JSON.parse(await ev(`JSON.stringify(window.logs.slice(${seenLogs}).map(l=>String(l).slice(0,300)))`));
    seenLogs += logs.length;
    console.log(`${Math.round(shot)}s ${s}`);
    logs.slice(-12).forEach((l) => console.log("   ", l));
    shot += every;
  }
  await sleep(30);
}
fs.writeFileSync(path.join(dir, "saida.txt"), await ev("window.ps2stdout?.() ?? ''"));
await close();
