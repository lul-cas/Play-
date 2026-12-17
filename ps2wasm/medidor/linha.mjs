import fs from "node:fs";
const profiles = JSON.parse(fs.readFileSync(process.argv[2]));
const step = +(process.argv[3] ?? 5) * 1e6;
const p = profiles.map((q) => ({ q, n: q.nodes.filter((n) => /CGenericMipsExecutor.*Execute/.test(n.callFrame.functionName)).length })).sort((a, b) => b.n - a.n)[0].q;
const parent = new Map();
const byId = new Map(p.nodes.map((n) => [n.id, n]));
for (const n of p.nodes) for (const c of n.children ?? []) parent.set(c, n.id);
const under = (id, re) => { for (let i = id; i; i = parent.get(i)) if (re.test(byId.get(i).callFrame.functionName)) return true; return false; };
const kinds = new Map();
for (const n of p.nodes) {
  const name = n.callFrame.functionName;
  kinds.set(n.id, under(n.id, /WasmCreateFunction/) ? "criar" : under(n.id, /WasmReplaceFunctions/) ? "fundir" : under(n.id, /CBasicBlock::Compile|CJitter::End|CompileBlock/) ? "compilar" : /futex_wait|timedwait/.test(name) ? "espera" : "resto");
}
const rows = [];
let t = 0;
p.samples.forEach((s, i) => {
  t += p.timeDeltas[i];
  const row = (rows[Math.floor(t / step)] ??= {});
  const k = kinds.get(s);
  row[k] = (row[k] ?? 0) + p.timeDeltas[i];
});
for (const [i, r] of rows.entries()) if (r) console.log(String(i * step / 1e6).padStart(4), ["criar", "fundir", "compilar", "espera"].map((k) => `${k} ${((r[k] ?? 0) * 100 / step).toFixed(1).padStart(5)}%`).join("  "));
