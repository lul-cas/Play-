import fs from "node:fs";
import { openPlay, root, sleep } from "./chrome.mjs";

const build = process.argv[2];
const names = [...fs.readFileSync(`${root}/../Source/ui_js/WasmFunctions.cpp`, "utf8").matchAll(/uintptr_t>\(&(\w+)\)/g)].map((m) => m[1]);
const { ev, close } = await openPlay({ build, elf: "bench", unlimited: "1" });
let phases;
do { await sleep(500); phases = await ev("window.phases"); } while (!phases.some((p) => p.line.startsWith("BENCH load N=300")));
for (let i = 0; i + 1 < phases.length; i++) {
  const start = phases[i].line.match(/phase N=(\d+)/), end = phases[i + 1].line.match(/load N=\d+ frames=(\d+)/);
  if (!start || !end) continue;
  const perFrame = phases[i + 1].calls.map((c, k) => [names[k], ((c - phases[i].calls[k]) >>> 0) / +end[1]]).filter(([, c]) => c > 0);
  console.log(`N=${start[1]}: ${perFrame.reduce((s, [, c]) => s + c, 0).toFixed(0)} por quadro; ${perFrame.sort((x, y) => y[1] - x[1]).slice(0, 6).map(([k, c]) => `${k} ${c.toFixed(0)}`).join(", ")}`);
}
await close();
process.exit(0);
