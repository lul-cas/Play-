import fs from "node:fs";
const [file, index = "0", n = "25"] = process.argv.slice(2);
const p = JSON.parse(fs.readFileSync(file, "utf8")).filter((p) => p.nodes.some((n) => /CPS2VM|ExecuteMicroProgram|CSubSystem|CGSH_OpenGL/.test(n.callFrame.functionName)))[+index];
const byId = new Map(p.nodes.map((n) => [n.id, n]));
const self = new Map();
let total = 0;
p.samples.forEach((id, i) => {
  const f = byId.get(id).callFrame;
  const name = /^wasm-function\[\d+\]$/.test(f.functionName) && !f.url.includes("Play") ? "codigo gerado" : f.functionName || "(anonima)";
  self.set(name, (self.get(name) ?? 0) + p.timeDeltas[i]);
  total += p.timeDeltas[i];
});
for (const [k, v] of [...self].sort((a, b) => b[1] - a[1]).slice(0, +n)) console.log(`${(100 * v / total).toFixed(1).padStart(5)}% ${k.slice(0, 140)}`);
