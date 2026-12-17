import fs from "node:fs";
import path from "node:path";
import { openPlay, root, sleep } from "./chrome.mjs";

const args = Object.fromEntries(process.argv.slice(2).map((a) => a.replace(/^--/, "").split("=")));
const build = args.build ?? "release";
const elf = args.elf ?? "cube";
const warm = Number(args.warm ?? 10);
const secs = Number(args.secs ?? 10);
const profile = args.profile === "1";
const unlimited = args.unlimited ?? "1";
const out = path.join(root, "resultados");
fs.mkdirSync(out, { recursive: true });
const tag = args.tag ?? `${build}-${elf}`;
const { send, ev, sessionId, threads, close } = await openPlay({ build, elf, unlimited }, { flags: args.flags ? args.flags.split(" ") : [] });

const result = { tag, build, elf, unlimited, state: await ev("window.state"), gpu: await ev(`(()=>{const g=document.createElement('canvas').getContext('webgl2');const e=g?.getExtension('WEBGL_debug_renderer_info');return g?g.getParameter(e?e.UNMASKED_RENDERER_WEBGL:g.RENDERER):'no webgl2'})()`), ua: await ev("navigator.userAgent"), coi: await ev("crossOriginIsolated") };
if (args.phase) { while (!(await ev("window.phases.map(p=>p.line).join('|')")).includes(`phase N=${args.phase} `)) await sleep(100); }
await sleep(warm * 1000);
const targets = [{ s: sessionId, type: "page", url: "main" }, ...threads.filter((t) => t.type === "worker")];
if (profile) for (const t of targets) { await send("Profiler.enable", {}, t.s); await send("Profiler.setSamplingInterval", { interval: 500 }, t.s); await send("Profiler.start", {}, t.s); }
const n0 = (await ev("window.samples.length")) ?? 0;
await sleep(secs * 1000);
if (profile) {
  result.threads = [];
  for (const [k, t] of targets.entries()) {
    const { profile: p } = await send("Profiler.stop", {}, t.s);
    const self = new Map();
    const byId = new Map(p.nodes.map((n) => [n.id, n]));
    for (let i = 0; i < p.samples.length; i++) {
      const c = byId.get(p.samples[i]).callFrame;
      const jit = c.url.startsWith("wasm://") && !c.url.includes("Play");
      const key = `${c.functionName || "(anon)"}|${c.url.split("/").slice(-2).join("/")}`;
      self.set(key, (self.get(key) ?? 0) + p.timeDeltas[i]);
    }
    const total = p.endTime - p.startTime;
    result.threads.push({ type: t.type, seconds: total / 1e6, self: [...self].sort((a, b) => b[1] - a[1]).map(([f, us]) => [f, +(100 * us / total).toFixed(2)]) });
    fs.writeFileSync(path.join(out, `${tag}-thread${k}.cpuprofile`), JSON.stringify(p));
  }
}
result.samples = (await ev("window.samples")).slice(n0);
result.allSamples = await ev("window.samples");
result.logs = await ev("window.logs");
result.counts = await ev("window.counts");
result.t0abs = await ev("performance.timeOrigin + window.t0");
result.phases = await ev("window.phases");
result.file = await ev("window.ps2stdout?.() ? 1 : 0");
result.stdout = await ev("window.ps2stdout?.()");
const shot = await send("Page.captureScreenshot", { format: "png" }, sessionId);
fs.writeFileSync(path.join(out, `${tag}.png`), Buffer.from(shot.data, "base64"));
fs.writeFileSync(path.join(out, `${tag}.json`), JSON.stringify(result, null, 1));
const f = result.samples.map((s) => s.fps).sort((a, b) => a - b);
console.log(`${tag}: state=${result.state.slice(0, 300)} fps median=${f[f.length >> 1]?.toFixed(1)} min=${f[0]?.toFixed(1)} max=${f.at(-1)?.toFixed(1)} n=${f.length} gpu=${result.gpu}`);
await close();
process.exit(0);
