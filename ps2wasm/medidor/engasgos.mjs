import fs from "node:fs";
import path from "node:path";
import crypto from "node:crypto";
import { openPlay, root, sleep } from "./chrome.mjs";
const [build, state, secs = 35, cache] = process.argv.slice(2);
const sha = crypto.createHash("sha256").update(fs.readFileSync(path.join(root, "builds", build.replace(/-nomes$/, ""), "Play.wasm"))).digest("hex").slice(0, 16);
const p = await openPlay({ build, disc: "nfsmw.iso", unlimited: "0", vu1: "1", blocos: cache ?? `blocos-${sha}.bin` });
await sleep(+(process.env.ESPERA ?? 9000));
await p.ev(`window.arr = []; (() => { const f = M.presentFrame; M.presentFrame = (b, t) => { arr.push([performance.now(), performance.timeOrigin + performance.now()]); f(b, t); }; })(); window.loadState("${state}.zip")`);
await p.ev("M.setEeSlowdownWhenLate(true); M.setMinDrawInterval(2)");
await p.ev(fs.readFileSync(path.join(root, "medidor", "piloto.js"), "utf8"));
await p.send("Profiler.enable", {}, p.sessionId);
const before = await p.ev("performance.now()");
await p.send("Profiler.start", {}, p.sessionId);
const after = await p.ev("performance.now()");
const threads = p.threads.filter((t) => t.type === "worker");
for (const t of threads) { await p.send("Profiler.enable", {}, t.s); await p.send("Profiler.setSamplingInterval", { interval: 1000 }, t.s); await p.send("Profiler.start", {}, t.s); }
await sleep(secs * 1000);
const profiles = [];
for (const t of threads) { profiles.push((await p.send("Profiler.stop", {}, t.s)).profile); }
const offset = (await p.send("Profiler.stop", {}, p.sessionId)).profile.startTime / 1000 - (before + after) / 2;
const arr = JSON.parse(await p.ev("JSON.stringify(arr)"));
const main = profiles.filter((x) => x.nodes.some((n) => /CPS2VM|ExecuteMicroProgram|CSubSystem|CGSH_OpenGL/.test(n.callFrame.functionName)));
const start = arr[0][1];
const label = (x) => x.nodes.some((n) => /CGSH_OpenGL/.test(n.callFrame.functionName)) ? "GS" : x.nodes.some((n) => /ExecuteMicroProgram|CVif1/.test(n.callFrame.functionName)) && !x.nodes.some((n) => /CSpuBase/.test(n.callFrame.functionName)) ? "VU1" : "EE";
const index = main.map((x) => { const by = new Map(x.nodes.map((n) => [n.id, n])), parent = new Map(); for (const n of x.nodes) for (const c of n.children ?? []) parent.set(c, n.id); return { x, by, parent, name: label(x) }; });
let shown = 0;
for (let i = 1; i < arr.length; i++) {
  const gap = arr[i][0] - arr[i - 1][0];
  if (gap < 60) continue;
  console.log(`\naos ${((arr[i - 1][1] - start) / 1000).toFixed(1)} s: ${gap.toFixed(0)} ms sem quadro`);
  if (++shown > +(process.env.DETALHES ?? 14)) continue;
  for (const { x, by, name } of index) {
    const a = (arr[i - 1][0] + offset - 30) * 1000, b = (arr[i][0] + offset) * 1000;
    let t = x.startTime; const sum = new Map(); let all = 0;
    x.samples.forEach((id, k) => { t += x.timeDeltas[k]; if (t < a || t > b) return; const f = by.get(id).callFrame; const n = /wasm-function|^$/.test(f.functionName) || f.url.includes("wasm/") && !/[a-z]{4}/i.test(f.functionName) ? "codigo gerado" : f.functionName.slice(0, 48); sum.set(n, (sum.get(n) ?? 0) + x.timeDeltas[k]); all += x.timeDeltas[k]; });
    console.log(`   ${name}: ${[...sum].sort((p, q) => q[1] - p[1]).slice(0, 5).map(([n, v]) => `${n} ${(v / 1000).toFixed(0)}ms`).join(", ")}`);
  }
}
await p.close();
