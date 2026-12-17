import fs from "node:fs";
const read = (f) => fs.readFileSync(f, "utf8").trim().split("\n").filter(Boolean).map((l) => JSON.parse(l));
const [a, b] = process.argv.slice(2);
const A = read(a), B = read(b);
const nan = (h) => (parseInt(h, 16) & 0x7fffffff) > 0x7f800000;
const special = (h) => (parseInt(h, 16) & 0x7f800000) === 0x7f800000;
const rows = {};
A.forEach((x, n) => {
  if (x.code.some((c) => /FTOI|CVT\.W|TRUNC\.W/.test(c))) return;
  const y = B[n], diffs = [];
  for (const k of Object.keys(x.after)) x.after[k].forEach((v, j) => { if (v !== y.after[k][j]) diffs.push([k, v, y.after[k][j]]); });
  const fields = [...new Set(diffs.map((d) => d[0]))].sort().join("+") || "memoria";
  const values = diffs.filter((d) => /nCOP1|nCOP2/.test(d[0]));
  const allNaN = values.every((d) => nan(d[1]) && nan(d[2]));
  const input = Object.entries(x.before ?? {}).some(([k, v]) => /nCOP1|nCOP2/.test(k) && v.some(special));
  const key = `${fields} | valores ${values.length === 0 ? "iguais" : allNaN ? "NaN/NaN" : "OUTROS"} | entrada especial: ${x.before ? input : "?"}`;
  (rows[key] ??= []).push(x.index);
});
for (const [k, v] of Object.entries(rows).sort((p, q) => q[1].length - p[1].length)) console.log(`${String(v.length).padStart(3)}  ${k}  ex.: ${v.slice(0, 5).join(" ")}`);
