import { spawnSync } from "node:child_process";
import fs from "node:fs";

const [a, b, n = "7", secs = "31"] = process.argv.slice(2);
const runs = { [a]: {}, [b]: {} };
for (let i = 1; i <= +n; i++) for (const build of i % 2 ? [a, b] : [b, a]) {
  const tag = `r-${a}-${b}-${build}-${i}`;
  spawnSync(process.execPath, ["medir.mjs", `--build=${build}`, "--elf=bench", "--warm=0", `--secs=${secs}`, `--tag=${tag}`], { stdio: "ignore" });
  const { phases } = JSON.parse(fs.readFileSync(`../resultados/${tag}.json`));
  const seen = new Set();
  phases.forEach((p, k) => {
    const s = p.line.match(/phase N=(\d+)/), e = phases[k + 1]?.line.match(/load N=\d+ frames=(\d+)/);
    if (!s || !e || seen.has(s[1])) return;
    seen.add(s[1]);
    (runs[build][s[1]] ??= []).push(1000 * e[1] / (phases[k + 1].t - p.t));
  });
}
const med = (v) => { const s = [...v].sort((x, y) => x - y); const m = s.length >> 1; return s.length % 2 ? s[m] : (s[m - 1] + s[m]) / 2; };
const f = (v) => `${med(v).toFixed(1)} (${Math.min(...v).toFixed(1)} a ${Math.max(...v).toFixed(1)}, n=${v.length})`;
console.log(`| Figuras | ${a} | ${b} | Ganho |\n|---|---|---|---|`);
for (const k of Object.keys(runs[a])) console.log(`| ${k} | ${f(runs[a][k])} | ${runs[b][k] ? f(runs[b][k]) : "sem dado"} | ${runs[b][k] ? (100 * (med(runs[b][k]) / med(runs[a][k]) - 1)).toFixed(1) : "?"}% |`);
