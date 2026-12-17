import fs from "node:fs";
import path from "node:path";
import crypto from "node:crypto";
import { openPlay, root, sleep } from "./chrome.mjs";
const [build, states, scale = "1/1"] = process.argv.slice(2);
const sha = crypto.createHash("sha256").update(fs.readFileSync(path.join(root, "builds", build, "Play.wasm"))).digest("hex").slice(0, 16);
for (const state of states.split(",")) {
  const p = await openPlay({ build, disc: "nfsmw.iso", unlimited: "1", vu1: "1", blocos: `blocos-${sha}.bin` });
  await sleep(6000);
  await p.ev(`window.flips = 0; (() => { const f = M.presentFrame; M.presentFrame = (b, t) => { window.flips++; f(b, t); }; })(); window.loadState("${state}.zip")`);
  await p.ev(`M.setEeSlowdownWhenLate(false); M.setMinDrawInterval(0); M.setEeFrequencyScale(${scale.replace("/", ",")})`);
  await p.ev(fs.readFileSync(path.join(root, "medidor", "piloto.js"), "utf8"));
  await p.ev(`window.rows = []; window.startFrame = M.getFrames(); (() => { let f0 = M.getFrames(), n0 = window.flips, t0 = performance.now(); const tick = () => { const f = M.getFrames(); if (f - f0 >= 60) { const t = performance.now(); rows.push([((window.flips - n0) * 60 / (f - f0)).toFixed(0), ((f - f0) * 1000 / (t - t0)).toFixed(0)]); f0 = f; n0 = window.flips; t0 = t; } }; setInterval(tick, 10); })()`);
  while (await p.ev("rows.length") < 24) await sleep(500);
  const rows = JSON.parse(await p.ev("JSON.stringify(rows)"));
  console.log(`${state} EE ${scale}: quadros do jogo por segundo emulado: ${rows.map((r) => r[0]).join(" ")}`);
  console.log(`   vblanks por segundo real:          ${rows.map((r) => r[1]).join(" ")}`);
  await p.close();
}
