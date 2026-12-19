import fs from "node:fs";
import path from "node:path";
import { openPlay, root, sleep } from "./chrome.mjs";

const args = Object.fromEntries(process.argv.slice(2).filter((a) => a.startsWith("--")).map((a) => a.slice(2).split("=")));
const build = process.argv.slice(2).find((a) => !a.startsWith("--"));
const secs = +(args.secs ?? 100);
const dir = path.join(root, "capturas", "jogo", `dirigir-${args.tag ?? build}`);
fs.mkdirSync(dir, { recursive: true });
const p = await openPlay({ build, disc: "nfsmw.iso", unlimited: "0" });
await sleep(4000);
await p.ev(`window.loadState("${args.estado ?? "corrida.zip"}")`);
if (args.escala) await p.ev(`M.setEeFrequencyScale(${args.escala.replace("/", ",")})`);
const key = (type, code) => p.ev(`document.getElementById("outputCanvas").dispatchEvent(new KeyboardEvent("${type}",{code:"${code}",key:"${code}",bubbles:true}))`);
await key("keydown", "KeyZ");
let seed = 7;
const random = () => (seed = (seed * 48271) % 2147483647) / 2147483647;
const start = Date.now();
const from = await p.ev("window.samples.length");
const rows = [];
let shot = 0, presented = await p.ev("window.presented"), at = Date.now();
const targets = [{ s: p.sessionId }, ...p.threads.filter((t) => t.type === "worker")];
if (args.perfil) for (const t of targets) { await p.send("Profiler.enable", {}, t.s); await p.send("Profiler.setSamplingInterval", { interval: 1000 }, t.s); await p.send("Profiler.start", {}, t.s); }
while (Date.now() - start < secs * 1000) {
  if (random() < 0.12) { await key("keyup", "KeyZ"); await key("keydown", "KeyA"); await sleep(1500); await key("keydown", "ArrowLeft"); await sleep(700); await key("keyup", "ArrowLeft"); await key("keyup", "KeyA"); await key("keydown", "KeyZ"); }
  const side = random() < 0.5 ? "ArrowLeft" : "ArrowRight";
  await key("keydown", side);
  await sleep(150 + random() * 350);
  await key("keyup", side);
  await sleep(700);
  if ((Date.now() - start) / 1000 >= shot * secs / 12) {
    const { data } = await p.send("Page.captureScreenshot", { format: "jpeg", quality: 80, clip: { x: 0, y: 0, width: 854, height: 480, scale: 1 } }, p.sessionId);
    fs.writeFileSync(path.join(dir, `${String(shot++).padStart(2, "0")}.jpg`), Buffer.from(data, "base64"));
  }
  const n = await p.ev("window.presented");
  rows.push((n - presented) * 1000 / (Date.now() - at));
  presented = n;
  at = Date.now();
}
if (args.perfil) {
  const profiles = [];
  for (const t of targets) profiles.push((await p.send("Profiler.stop", {}, t.s)).profile);
  fs.writeFileSync(path.join(dir, "perfil.json"), JSON.stringify(profiles));
}
const fps = JSON.parse(await p.ev(`JSON.stringify(window.samples.slice(${from}).map((s) => s.fps))`));
console.log(fps.map((f) => Math.round(f)).join(" "));
const sorted = (v) => [...v].sort((a, b) => a - b);
const pct = (v, q) => sorted(v)[Math.floor(q * (v.length - 1))].toFixed(0);
const half = fps.slice(fps.length >> 1);
console.log(`tudo: mediana ${pct(fps, 0.5)} fps, p10 ${pct(fps, 0.1)}; segunda metade: mediana ${pct(half, 0.5)}, p10 ${pct(half, 0.1)}; quadros enviados/s mediana ${pct(rows, 0.5)}`);
console.log("erros:", await p.ev(`window.logs.filter((l) => String(l).startsWith("ERR")).slice(0, 5).join("\\n")`));
await p.close();
