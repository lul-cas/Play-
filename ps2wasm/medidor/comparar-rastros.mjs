import fs from "node:fs";

const SIZE = 24;
const [a, b, limit = "12"] = process.argv.slice(2);
const read = (f) => fs.readFileSync(f);
const A = read(a), B = read(b);
const at = (buf, i) => ({ cpu: buf.toString("latin1", i * SIZE, i * SIZE + 4).replace(/\0/g, ""), address: buf.readUInt32LE(i * SIZE + 4).toString(16), before: buf.readBigUInt64LE(i * SIZE + 8), after: buf.readBigUInt64LE(i * SIZE + 16) });
const n = Math.min(A.length, B.length) / SIZE;
const executed = {}, distinct = {}, differences = [];
for (let i = 0; i < n; i++) {
  const x = at(A, i);
  executed[x.cpu] = (executed[x.cpu] ?? 0) + 1;
  (distinct[x.cpu] ??= new Set()).add(x.address);
  if (A.compare(B, i * SIZE, (i + 1) * SIZE, i * SIZE, (i + 1) * SIZE) === 0) continue;
  const y = at(B, i);
  differences.push({ i, kind: x.cpu !== y.cpu || x.address !== y.address ? "sequencia" : x.before !== y.before ? "estado antes do bloco" : "resultado do bloco", x, y });
}
console.log(`registros: ${A.length / SIZE} e ${B.length / SIZE}; comparados: ${n}`);
for (const cpu of Object.keys(executed)) console.log(`${cpu}: ${executed[cpu]} blocos executados, ${distinct[cpu].size} enderecos distintos`);
console.log(`diferencas: ${differences.length}`);
for (const d of differences.slice(0, +limit)) console.log(`  #${d.i} ${d.kind}: ${d.x.cpu} ${d.x.address} / ${d.y.cpu} ${d.y.address}`);
if (process.env.INDICES) fs.writeFileSync(process.env.INDICES, differences.map((d) => d.i).join(" "));
process.exit(differences.length ? 1 : 0);
