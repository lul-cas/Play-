import fs from "node:fs";
import path from "node:path";
import { openPlay, root, sleep } from "./chrome.mjs";

const args = Object.fromEntries(process.argv.slice(2).filter((a) => a.startsWith("--")).map((a) => a.slice(2).split("=")));
const builds = process.argv.slice(2).filter((a) => !a.startsWith("--"));
const rounds = +(args.rodadas ?? 1), skip = +(args.pular ?? 120), count = +(args.quadros ?? 300);
const results = Object.fromEntries(builds.map((b) => [b, []]));
const dir = path.join(root, "capturas", "jogo", "corrida");
fs.mkdirSync(dir, { recursive: true });
for (let r = 0; r < rounds; r++) for (const build of r % 2 ? [...builds].reverse() : builds) {
  const p = await openPlay({ build, disc: "nfsmw.iso", unlimited: "1" }, { flags: args.js ? [`--js-flags=${args.js.replaceAll(":", "=").replaceAll(",", " ")}`] : [] });
  await sleep(4000);
  if (!await p.ev(`window.loadState("${args.estado ?? "corrida.zip"}")`)) { console.log(build, "nao carregou"); process.exit(1); }
  if (args.escala) await p.ev(`M.setEeFrequencyScale(${args.escala.replace("/", ",")})`);
  await p.ev(`document.getElementById("outputCanvas").dispatchEvent(new KeyboardEvent("keydown",{code:"KeyZ",key:"z",bubbles:true}))`);
  for (let i = 0; i < +(args.aquecer ?? 0); i++) {
    await p.ev(`window.timeFrames(${skip}, ${count})`);
    await p.ev(`window.loadState("${args.estado ?? "corrida.zip"}")`);
  }
  await p.ev(`window.timeFrames(${skip}, 1)`);
  const before = await p.ev("[window.presented, performance.now()]");
  const fps = await p.ev(`window.timeFrames(0, ${count})`);
  const after = await p.ev("[window.presented, performance.now()]");
  console.log(`   ${build}: ${fps.toFixed(1)} fps, ${((after[0] - before[0]) * 1000 / (after[1] - before[1])).toFixed(1)} quadros enviados por segundo`);
  const { data } = await p.send("Page.captureScreenshot", { format: "jpeg", quality: 85, clip: { x: 0, y: 0, width: 640, height: 480, scale: 1 } }, p.sessionId);
  fs.writeFileSync(path.join(dir, `${build}.jpg`), Buffer.from(data, "base64"));
  results[build].push(fps);
  if (args.perfil) {
    const targets = [{ s: p.sessionId }, ...p.threads.filter((t) => t.type === "worker")];
    for (const t of targets) { await p.send("Profiler.enable", {}, t.s); await p.send("Profiler.start", {}, t.s); }
    await sleep(6000);
    const out = [];
    for (const t of targets) out.push((await p.send("Profiler.stop", {}, t.s)).profile);
    fs.writeFileSync(path.join(dir, `${build}.json`), JSON.stringify(out));
  }
  await p.close();
}
const median = (v) => [...v].sort((a, b) => a - b)[v.length >> 1];
for (const b of builds) console.log(`${b}: ${median(results[b]).toFixed(1)} (${Math.min(...results[b]).toFixed(1)} a ${Math.max(...results[b]).toFixed(1)}, n=${results[b].length}) ${(median(results[b]) / 0.6).toFixed(0)}% da velocidade`);
