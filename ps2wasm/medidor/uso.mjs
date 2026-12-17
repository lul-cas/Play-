import fs from "node:fs";
const all = JSON.parse(fs.readFileSync(process.argv[2], "utf8")).filter((p) => p.nodes.some((n) => /CPS2VM|ExecuteMicroProgram|CSubSystem|CGSH_OpenGL/.test(n.callFrame.functionName)));
for (const [i, p] of all.entries()) {
  const wait = new Set(p.nodes.filter((n) => /futex_wait|cond_timedwait|\(idle\)/.test(n.callFrame.functionName)).map((n) => n.id));
  const busy = [], total = []; let t = 0;
  p.samples.forEach((id, k) => { t += p.timeDeltas[k]; const s = Math.floor(t / 1e6); total[s] = (total[s] ?? 0) + p.timeDeltas[k]; if (!wait.has(id)) busy[s] = (busy[s] ?? 0) + p.timeDeltas[k]; });
  console.log(`thread ${i} ocupada %:`, total.map((x, s) => Math.round(100 * (busy[s] ?? 0) / x)).join(" "));
}
