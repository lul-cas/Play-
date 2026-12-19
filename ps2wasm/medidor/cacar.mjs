import fs from "node:fs";
import path from "node:path";
import { openPlay, root, sleep } from "./chrome.mjs";

const args = Object.fromEntries(process.argv.slice(2).filter((a) => a.startsWith("--")).map((a) => a.slice(2).split("=")));
const build = process.argv.slice(2).find((a) => !a.startsWith("--"));
const tag = args.tag ?? "trava";
const dir = path.join(root, "capturas", "jogo", "cacar");
fs.mkdirSync(dir, { recursive: true });
const p = await openPlay({ build, disc: "nfsmw.iso", unlimited: args.livre ?? "0" });
await sleep(4000);
const key = (type, code) => p.ev(`document.getElementById("outputCanvas").dispatchEvent(new KeyboardEvent("${type}",{code:"${code}",key:"${code}",bubbles:true}))`);
const press = async (code, hold = 300) => { await key("keydown", code); await sleep(hold); await key("keyup", code); };
const shot = async (name) => {
  const { data } = await p.send("Page.captureScreenshot", { format: "jpeg", quality: 80, clip: { x: 0, y: 0, width: 854, height: 480, scale: 1 } }, p.sessionId);
  fs.writeFileSync(path.join(dir, `${name}.jpg`), Buffer.from(data, "base64"));
};
const picture = () => p.ev(`(() => { const c = new OffscreenCanvas(64, 48), x = c.getContext("2d"); x.drawImage(document.getElementById("outputCanvas"), 0, 0, 64, 48); return Array.from(x.getImageData(0, 0, 64, 48).data.filter((_, i) => i % 4 !== 3)).join(); })()`);
await p.ev(`M.setEeFrequencyScale(${(args.escala ?? "1/4").replace("/", ",")})`);
let found = false;
for (let race = 1; race <= +(args.corridas ?? 4) && !found; race++) {
  await p.ev(`window.loadState("${args.estado ?? "menu.zip"}")`);
  await sleep(4000);
  if (!args.estado) for (let i = 0; i < 3; i++) { await press("KeyZ"); await sleep(6000); }
  const start = Date.now();
  let last = "", since = Date.now();
  await key("keydown", "KeyZ");
  while (Date.now() - start < +(args.secs ?? 150) * 1000) {
    if (Math.random() < 0.15) { await key("keyup", "KeyZ"); await press("KeyA", 1200); await key("keydown", "KeyZ"); }
    await press(Math.random() < 0.5 ? "ArrowLeft" : "ArrowRight", 150 + Math.random() * 350);
    await sleep(600);
    const now = await picture();
    if (now !== last) { last = now; since = Date.now(); }
    if (Date.now() - since > 12000) { found = true; break; }
  }
  await key("keyup", "KeyZ");
  const secs = ((found ? since : Date.now()) - start) / 1000;
  await shot(`${tag}-${race}`);
  console.log(`corrida ${race}: ${found ? "CONGELOU" : "ok"} aos ${secs.toFixed(0)} s`);
  if (found) console.log("estado:", await p.ev(`window.saveState("${tag}.zip")`));
}
await p.close();
