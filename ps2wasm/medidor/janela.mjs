import fs from "node:fs";
const [file, index, from, to, count = 30] = process.argv.slice(2);
const p = JSON.parse(fs.readFileSync(file, "utf8")).filter((p) => p.nodes.some((n) => /CPS2VM|ExecuteMicroProgram|CSubSystem|CGSH_OpenGL/.test(n.callFrame.functionName)))[+index];
const byId = new Map(p.nodes.map((n) => [n.id, n])), parent = new Map();
for (const n of p.nodes) for (const c of n.children ?? []) parent.set(c, n.id);
const own = new Map(), all = new Map(); let t = 0, total = 0;
p.samples.forEach((id, k) => {
  t += p.timeDeltas[k]; if (t < from * 1e6 || t >= to * 1e6) return; total += p.timeDeltas[k];
  const name = (i) => byId.get(i).callFrame.functionName;
  own.set(name(id), (own.get(name(id)) ?? 0) + p.timeDeltas[k]);
  const seen = new Set(); for (let q = id; q; q = parent.get(q)) seen.add(name(q));
  for (const n of seen) all.set(n, (all.get(n) ?? 0) + p.timeDeltas[k]);
});
const show = (m, l) => { console.log(l); for (const [k, v] of [...m].sort((a, b) => b[1] - a[1]).slice(0, +count)) console.log(`${(100 * v / total).toFixed(1).padStart(6)}% ${k.slice(0, 150)}`); };
show(own, "-- proprio"); show(all, "-- com filhos");
