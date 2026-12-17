import fs from "node:fs";
const read = (f) => fs.readFileSync(f, "utf8").trim().split("\n").filter(Boolean).map((l) => JSON.parse(l));
const [a, b] = process.argv.slice(2);
const A = read(a), B = read(b);
const isNaNBits = (h) => (parseInt(h, 16) & 0x7fffffff) > 0x7f800000;
const groups = {};
const flag = /^pipe(Mac|Sticky|Clip)|COP2(MF|SF|CF)/;
A.forEach((x, n) => {
  const y = B[n], diffs = [];
  for (const k of Object.keys(x.after)) x.after[k].forEach((v, j) => { if (v !== y.after[k][j]) diffs.push([k, v, y.after[k][j]]); });
  const has = (re) => x.code.some((c) => re.test(c));
  const converts = has(/FTOI|CVT\.W|TRUNC\.W/);
  const isConversion = (d) => converts && d[1] === "80000000" && (d[2] === "7FFFFFFF" || d[2] === "00000000");
  const isNaN2 = (d) => isNaNBits(d[1]) && isNaNBits(d[2]);
  const isZeroSign = (d) => has(/(MAX|MIN)\.S/) && (parseInt(d[1], 16) & 0x7fffffff) === 0 && (parseInt(d[2], 16) & 0x7fffffff) === 0;
  const roots = new Set();
  for (const d of diffs) {
    if (isConversion(d)) roots.add("conversao");
    else if (isNaN2(d)) roots.add("NaN duplo");
    else if (isZeroSign(d)) roots.add("zero com sinal");
    else if (d[0] === "pipeClip" && has(/CLIP/)) roots.add("CLIP com NaN");
  }
  const rest = diffs.filter((d) => !isConversion(d) && !isNaN2(d) && !isZeroSign(d) && !flag.test(d[0]));
  const kind = (roots.size ? [...roots].sort().join(" + ") : "SEM CAUSA DIRETA") + (rest.length ? ", com efeito em outro registrador" : "");
  (groups[kind] ??= []).push(x.index);
});
for (const [k, v] of Object.entries(groups).sort((p, q) => q[1].length - p[1].length)) console.log(`${String(v.length).padStart(3)}  ${k}  ex.: ${v.slice(0, 6).join(" ")}`);
