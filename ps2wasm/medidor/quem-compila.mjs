import fs from "node:fs";
const profiles = JSON.parse(fs.readFileSync(process.argv[2], "utf8"));
for (const p of profiles) {
  const byId = new Map(p.nodes.map((n) => [n.id, n]));
  const parent = new Map();
  for (const n of p.nodes) for (const c of n.children ?? []) parent.set(c, n.id);
  if (!p.nodes.some((n) => /CPS2VM|ExecuteMicroProgram/.test(n.callFrame.functionName))) continue;
  const self = new Map(), chains = new Map();
  let total = 0;
  p.samples.forEach((id, i) => {
    const dt = p.timeDeltas[i];
    total += dt;
    const stack = [];
    for (let at = id; at !== undefined; at = parent.get(at)) stack.push(byId.get(at).callFrame.functionName || "(anon)");
    if (!stack.some((n) => /WasmCreateFunction|WasmDeleteFunction|CompileBlock|CompileRange|CMipsJitter|Jitter::|CWasmModule|CMemoryFunction/.test(n))) return;
    self.set(stack[0], (self.get(stack[0]) ?? 0) + dt);
    const chain = stack.filter((n) => !/^wasm-function/.test(n)).slice(0, 12).reverse().map((n) => n.replace(/\(.*$/, "").slice(-60)).join(" > ");
    chains.set(chain, (chains.get(chain) ?? 0) + dt);
  });
  const show = (m, n) => [...m].sort((a, b) => b[1] - a[1]).slice(0, n).forEach(([k, v]) => console.log(`${(100 * v / total).toFixed(1).padStart(5)}% ${k}`));
  show(self, 14);
  console.log("--");
  show(chains, 10);
}
