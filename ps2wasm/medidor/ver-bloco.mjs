import fs from "node:fs";
const read = (f) => new Map(fs.readFileSync(f, "utf8").trim().split("\n").filter(Boolean).map((l) => { const d = JSON.parse(l); return [d.index, d]; }));
const [a, b] = process.argv.slice(2);
const A = read(a), B = b ? read(b) : null;
const fp = (h) => { const d = new DataView(new ArrayBuffer(4)); d.setUint32(0, parseInt(h, 16)); return d.getFloat32(0); };
for (const [i, x] of A) {
  console.log(`#${i} ${x.cpu} ${x.address}`);
  for (const c of x.code) console.log("   " + c);
  const y = B?.get(i);
  if (!y) continue;
  for (const k of Object.keys(x.after)) x.after[k].forEach((v, j) => { if (v !== y.after[k][j]) console.log(`   ${k}[${j}]: ${v} (${fp(v)}) / ${y.after[k][j]} (${fp(y.after[k][j])})  antes ${x.before[k][j]}`); });
}
