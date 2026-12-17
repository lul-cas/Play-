import fs from "node:fs";
const top = +(process.argv[3] ?? 25);
JSON.parse(fs.readFileSync(process.argv[2], "utf8")).forEach((p, index) => {
  const self = new Map();
  const byId = new Map(p.nodes.map((n) => [n.id, n]));
  let total = 0;
  p.samples.forEach((id, i) => {
    const dt = p.timeDeltas[i];
    const f = byId.get(id).callFrame;
    const file = f.url.split("/").pop().slice(0, 24);
    const name = /^wasm-function\[\d+\]$/.test(f.functionName) && !file.startsWith("Play") ? "JIT" : `${f.functionName || "(anon)"} ${file}`;
    self.set(name, (self.get(name) ?? 0) + dt);
    total += dt;
  });
  const idle = [...self].filter(([n]) => n.startsWith("(idle)")).reduce((a, [, v]) => a + v, 0);
  if (total === 0 || idle / total > 0.98) return;
  console.log(`== alvo ${index}: ${(total / 1e6).toFixed(1)} s, ocioso ${(100 * idle / total).toFixed(1)}%`);
  [...self].sort((a, b) => b[1] - a[1]).slice(0, top).forEach(([n, v]) => console.log(`${(100 * v / total).toFixed(1).padStart(5)}% ${n.slice(0, 130)}`));
});
