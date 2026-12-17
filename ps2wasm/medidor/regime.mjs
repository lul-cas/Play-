import fs from "node:fs";
import path from "node:path";
import crypto from "node:crypto";
import { openPlay, root, sleep } from "./chrome.mjs";
import { wave } from "./som.mjs";

const args = Object.fromEntries(process.argv.slice(2).filter((a) => a.startsWith("--")).map((a) => a.slice(2).split("=")));
const build = process.argv.slice(2).find((a) => !a.startsWith("--"));
const secs = +(args.secs ?? 90), warm = +(args.aquecer ?? 45);
const wasm = fs.readFileSync(path.join(root, "builds", build.replace(/-nomes$/, ""), "Play.wasm"));
const store = path.join(root, "jogo", `blocos-${crypto.createHash("sha256").update(wasm).digest("hex").slice(0, 16)}.bin`);
const p = await openPlay({ build, disc: "nfsmw.iso", unlimited: args.livre ?? "0", vu1: args.vu1 ?? "1", blocos: args.blocos && fs.existsSync(store) ? path.basename(store) : "" }, { flags: args.js ? [`--js-flags=${args.js.replaceAll("+", " ").replaceAll(":", "=")}`] : [] });
const profile = async (name, ms) => {
  const targets = [{ s: p.sessionId }, ...p.threads.filter((t) => t.type === "worker")];
  for (const t of targets) { await p.send("Profiler.enable", {}, t.s); await p.send("Profiler.start", {}, t.s); }
  await sleep(ms);
  const out = [];
  for (const t of targets) out.push((await p.send("Profiler.stop", {}, t.s)).profile);
  fs.writeFileSync(path.join(root, "out", `${name}.json`), JSON.stringify(out));
};
await sleep(args.estado === "nenhum" ? 1000 : +(args.espera ?? 4000));
await p.ev(`(() => {
  window.arrivals = [];
  window.shown = [];
  window.grid = [];
  const present = M.presentFrame;
  M.presentFrame = (bitmap, time) => { window.arrivals.push(performance.now()); window.grid.push(time); present(bitmap, time); };
  const show = ImageBitmapRenderingContext.prototype.transferFromImageBitmap;
  ImageBitmapRenderingContext.prototype.transferFromImageBitmap = function (bitmap) { window.shown.push([document.timeline.currentTime, performance.now()]); return show.call(this, bitmap); };
})()`);
if (args.estado !== "nenhum") await p.ev(`window.loadState("${args.estado ?? "corrida.zip"}")`);
if (args.atraso) await p.ev("M.setEeSlowdownWhenLate(true)");
if (args.intervalo) await p.ev(`M.setMinDrawInterval(${args.intervalo})`);
if (args.escala) await p.ev(`M.setEeFrequencyScale(${args.escala.replace("/", ",")})`);
if (args.piloto !== "0") await p.ev(fs.readFileSync(path.join(root, "medidor", "piloto.js"), "utf8"));
await p.ev(`window.motion = []; setInterval(() => window.motion.push([performance.now(), window.piloto?.change ?? 0]), 1000);`);
await p.ev(`window.speeds = []; (() => { let at = performance.now(), frames = M.getFrames(); setInterval(() => { const now = performance.now(), f = M.getFrames(); speeds.push(Math.round((f - frames) / (now - at) / 0.0006)); at = now; frames = f; }, 1000); })()`);
const from = await p.ev("window.logs.length");
if (args.som) await p.ev(fs.readFileSync(path.join(root, "medidor", "gravar-som.js"), "utf8"));
const start = await p.ev("performance.now()");
const firstFrame = await p.ev("M.getFrames()");
if (args["perfil-inicio"]) await profile(args["perfil-inicio"], warm * 1000);
else await sleep(warm * 1000);
if (args.foto) fs.writeFileSync(path.join(root, "out", `${args.foto}.jpg`), Buffer.from((await p.send("Page.captureScreenshot", { format: "jpeg", quality: 85 }, p.sessionId)).data, "base64"));
const mark = await p.ev("[performance.now(), M.getFrames()]");
await sleep((secs - warm) * 1000);
const end = await p.ev("[performance.now(), M.getFrames()]");
if (args.perfil) await profile(args.perfil, 8000);
if (args.blocos) {
  console.log("blocos novos:", await p.ev(`window.saveBlocks("blocos-novos.bin")`), "bytes");
  const fresh = path.join(root, "jogo", "blocos-novos.bin");
  fs.appendFileSync(store, fs.readFileSync(fresh));
  fs.rmSync(fresh);
}
if (args.som) {
  const { rate, total } = await p.ev("window.soundInfo()");
  const parts = [];
  for (let at = 0; at < total; at += 440960) parts.push(Buffer.from(await p.ev(`window.soundPart(${at}, 440960)`), "base64"));
  fs.writeFileSync(path.join(root, "out", `${args.som}.wav`), wave(Buffer.concat(parts), rate));
  console.log("som:", JSON.stringify(await p.ev("M.getAudioStats ? M.getAudioStats() : null")), "por segundo [menor reserva em ms, interrupcoes]:", await p.ev("JSON.stringify(window.soundLevels)"));
}
const arrivals = JSON.parse(await p.ev("JSON.stringify(window.arrivals)"));
const report = (label, a, b, fa, fb) => {
  const v = arrivals.filter((t) => t >= a && t < b);
  const gaps = v.slice(1).map((t, i) => t - v[i]).sort((x, y) => x - y);
  const q = (f) => gaps[Math.floor(f * (gaps.length - 1))]?.toFixed(0);
  console.log(`${label}: ${((fb - fa) * 1000 / (b - a) / 0.6).toFixed(0)}% da velocidade, ${(v.length * 1000 / (b - a)).toFixed(1)} quadros/s, intervalo mediano ${q(0.5)} ms, p90 ${q(0.9)}, p99 ${q(0.99)}, maior ${q(1)} ms, acima de 60 ms: ${gaps.filter((g) => g > 60).length}`);
};
console.log("velocidade por segundo:", await p.ev("speeds.join(' ')"));
report(`${build} comeco (0 a ${warm} s)`, start, mark[0], firstFrame, mark[1]);
const motion = JSON.parse(await p.ev("JSON.stringify(window.motion)"));
const perSecond = motion.slice(1).map(([at, change], i) => [change, arrivals.filter((t) => t >= motion[i][0] && t < at).length * 1000 / (at - motion[i][0])]);
console.log("mudanca do mapa/quadros, por segundo:", perSecond.map(([c, f]) => `${c}/${f.toFixed(0)}`).join(" "));
for (const [label, test] of [["andando", (c) => c >= 60], ["parado", (c) => c < 60]]) {
  const v = perSecond.slice(3).filter(([c]) => test(c)).map(([, f]) => f).sort((a, b) => a - b);
  if (v.length) console.log(`${label}: ${v.length} s, quadros por segundo media ${(v.reduce((a, b) => a + b) / v.length).toFixed(1)}, pior ${v[0].toFixed(0)}, p10 ${v[Math.floor(v.length / 10)].toFixed(0)}`);
}
const spread = (v, label) => {
  const count = {};
  v.slice(1).forEach((t, i) => { const k = Math.min(9, Math.round((t - v[i]) / (1000 / 60))); count[k] = (count[k] ?? 0) + 1; });
  const total = v.length - 1;
  console.log(`   ${label}: ${Object.entries(count).map(([k, n]) => `${k}:${(100 * n / total).toFixed(1)}%`).join(" ")}`);
};
const cadence = (a, b) => {
  const { shown, grid } = cadenceData;
  const inside = arrivals.map((t, i) => [t, grid[i]]).filter(([t]) => t >= a && t < b);
  if (inside[0]?.[1]) spread(inside.map(([, g]) => g), "vblanks entre quadros do jogo");
  const visible = shown.filter(([, t]) => t >= a && t < b).map(([t]) => t);
  console.log(`   chegaram ${inside.length}, primeiro e ultimo mostrados: ${(visible[0] - a).toFixed(0)} ms, ${(visible.at(-1) - b).toFixed(0)} ms`);
  const gaps = visible.slice(1).map((t, i) => t - visible[i]).sort((x, y) => x - y);
  const q = (f) => gaps[Math.floor(f * (gaps.length - 1))]?.toFixed(1);
  console.log(`   mostrados na tela: ${visible.length}, intervalo p1 ${q(0.01)} ms, p10 ${q(0.1)}, mediano ${q(0.5)}, p90 ${q(0.9)}, p99 ${q(0.99)}, maior ${q(1)}`);
};
const cadenceData = JSON.parse(await p.ev("JSON.stringify({ shown: window.shown, grid: window.grid })"));
report(`${build} regime (${warm} a ${secs} s)`, mark[0], end[0], mark[1], end[1]);
cadence(mark[0], end[0]);
if (args.tr) console.log(await p.ev(`window.logs.filter((l) => String(l).startsWith("TR")).slice(-${args.tr}).join("\\n")`));
if (args.diag) (await p.ev(`window.logs.slice(${from}).filter((l) => String(l).startsWith("DIAG")).join("\\n")`)).split("\n").forEach((l) => console.log(l));
await p.close();
