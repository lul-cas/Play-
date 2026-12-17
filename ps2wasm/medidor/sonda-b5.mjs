import { openPlay, sleep } from "./chrome.mjs";
const [build, elf, secs] = process.argv.slice(2);
const p = await openPlay(elf.endsWith(".iso") ? { build, disc: elf, unlimited: "0" } : { build, elf, unlimited: "1" });
await sleep((secs ?? 10) * 1000);
console.log("estado", await p.ev("window.state"), "quadros", await p.ev("M.getFrames()"), "threads", p.threads.length);
console.log((await p.ev("window.logs.slice(-30).join('\\n')")));
const targets = p.threads.filter((t) => t.type === "worker");
for (const t of targets) { await p.send("Profiler.enable", {}, t.s); await p.send("Profiler.start", {}, t.s); }
await sleep(1000);
for (const t of targets) {
  const { profile } = await p.send("Profiler.stop", {}, t.s);
  const cost = new Map();
  const byId = new Map(profile.nodes.map((n) => [n.id, n]));
  profile.samples.forEach((id, i) => { const n = byId.get(id).callFrame.functionName; cost.set(n, (cost.get(n) ?? 0) + profile.timeDeltas[i]); });
  console.log("--", [...cost].sort((a, b) => b[1] - a[1]).slice(0, 5).map(([n, v]) => `${n}:${(v / 1000).toFixed(0)}ms`).join(" "));
}
await p.close();
