import fs from "node:fs";
const [file, from = "0"] = process.argv.slice(2);
const b = fs.readFileSync(file), n = b.length / 24, c = new Map(), last = new Map();
for (let i = +from; i < n; i++) { const k = b.toString("latin1", i * 24, i * 24 + 4).replace(/\0/g, "") + " " + b.readUInt32LE(i * 24 + 4).toString(16); c.set(k, (c.get(k) ?? 0) + 1); last.set(k, i); }
for (const [k, v] of [...c].sort((x, y) => y[1] - x[1]).slice(0, 12)) console.log(k, v, "ultimo indice", last.get(k));
