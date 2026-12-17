import fs from "node:fs";
import path from "node:path";
import crypto from "node:crypto";
import { openPlay, root, sleep } from "./chrome.mjs";
const args = Object.fromEntries(process.argv.slice(2).filter((a) => a.startsWith("--")).map((a) => a.slice(2).split("=")));
const builds = process.argv.slice(2).filter((a) => !a.startsWith("--"));
const states = (args.estados ?? "pista-c,pista-d,corrida,menu").split(",");
const rounds = +(args.rodadas ?? 3), count = +(args.quadros ?? 900);
const results = new Map();
for (let round = 0; round < rounds; round++) for (const build of round % 2 ? [...builds].reverse() : builds) {
  const wasm = fs.readFileSync(path.join(root, "builds", build, "Play.wasm"));
  const store = path.join(root, "jogo", `blocos-${crypto.createHash("sha256").update(wasm).digest("hex").slice(0, 16)}.bin`);
  const p = await openPlay({ build, disc: "nfsmw.iso", unlimited: "1", vu1: "1", blocos: fs.existsSync(store) ? path.basename(store) : "" });
  await sleep(round || args.aquecer !== "1" ? 12000 : 4000);
  for (const state of states) {
    const run = async () => { await p.ev(`window.loadState("${state}.zip")`); return p.ev(`window.timeFrames(30, ${count})`); };
    await run();
    const speed = await run();
    const key = `${state} ${build}`;
    results.set(key, [...(results.get(key) ?? []), speed]);
  }
  const fresh = await p.ev(`window.saveBlocks("novos-${build}.bin")`);
  const file = path.join(root, "jogo", `novos-${build}.bin`);
  fs.appendFileSync(store, fs.readFileSync(file)); fs.rmSync(file);
  console.log(`rodada ${round + 1} ${build}: blocos novos ${fresh}; ${states.map((s) => `${s} ${results.get(`${s} ${build}`).at(-1).toFixed(1)}`).join(", ")}`);
  await p.close();
}
const median = (v) => [...v].sort((a, b) => a - b)[v.length >> 1];
console.log("mediana de vblanks por segundo");
for (const state of states) {
  const base = median(results.get(`${state} ${builds[0]}`));
  console.log(state.padEnd(10), builds.map((b) => { const m = median(results.get(`${state} ${b}`)); return `${b} ${m.toFixed(1)} (${(100 * (m / base - 1)).toFixed(1)}%)`; }).join("   "));
}
