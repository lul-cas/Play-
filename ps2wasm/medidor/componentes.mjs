import fs from "node:fs";
const profiles = JSON.parse(fs.readFileSync(process.argv[2], "utf8"));
for (const p of profiles) {
  const by = new Map(p.nodes.map((n) => [n.id, n]));
  for (const n of p.nodes) for (const c of n.children ?? []) by.get(c).parent = n;
  if (!p.nodes.some((n) => /CGenericMipsExecutor/.test(n.callFrame.functionName))) continue;
  const total = p.timeDeltas.reduce((a, b) => a + b, 0);
  const groups = new Map();
  const jit = (f) => /^wasm-function\[\d+\]$/.test(f.functionName) && !f.url.includes("Play");
  const blocks = new Map();
  const owners = new Map();
  for (const n of p.nodes) if (jit(n.callFrame) && n.parent) {
    const name = n.parent.callFrame.functionName;
    const owner = /OneWay|ExecuteMicroProgram|CVpu/.test(name) ? "VU" : /TwoWay/.test(name) ? "EE/IOP" : null;
    if (owner) owners.set(n.callFrame.scriptId, owner);
  }
  p.samples.forEach((id, i) => {
    const n = by.get(id), f = n.callFrame, dt = p.timeDeltas[i];
    let unit = "outros";
    const chain = [];
    for (let a = n; a; a = a.parent) chain.push(a.callFrame.functionName);
    const top = chain.find((c) => /CGenericMipsExecutor|CVpu::ExecuteMicroProgram|CVif|CGIF|CGSHandler|CIopBios|CSpuBase|CSubSystem|CompileBlock|CBasicBlock::Compile|Jitter/.test(c)) ?? "";
    if (chain.some((c) => /Jitter|CBasicBlock|WasmCreate|WasmModuleBuilder/.test(c))) unit = "compilacao";
    else if (chain.some((c) => /CGenericMipsExecutor<BlockLookupOneWay/.test(c))) unit = "VU";
    else if (/CVif|CGIF|CGSHandler/.test(top)) unit = "VIF/GIF/GS";
    else if (/CSpuBase/.test(top)) unit = "SPU";
    else if (chain.some((c) => /Iop::CSubSystem|CIopBios/.test(c))) unit = "IOP";
    else if (/TwoWay/.test(top)) unit = "EE/IOP";
    if (jit(f) && owners.has(f.scriptId)) unit = owners.get(f.scriptId);
    const kind = jit(f) ? "JIT" : /CGenericMipsExecutor/.test(f.functionName) ? "despacho" : /js-to-wasm|wasm-to-js|invoke_|stackSave|getWasmTableEntry/.test(f.functionName) ? "ponte JS" : "C++";
    const key = `${unit.padEnd(11)} ${kind}`;
    groups.set(key, (groups.get(key) ?? 0) + dt);
    if (kind === "JIT") { const k = `${unit} ${f.url.split("/").pop().slice(-12)}:${f.functionName}:${f.scriptId}`; blocks.set(k, (blocks.get(k) ?? 0) + dt); }
  });
  [...groups].sort((a, b) => b[1] - a[1]).filter(([, v]) => v / total > 0.003).forEach(([k, v]) => console.log(`${(100 * v / total).toFixed(1).padStart(5)}% ${k}`));
  console.log("blocos mais quentes");
  [...blocks].sort((a, b) => b[1] - a[1]).slice(0, 14).forEach(([k, v]) => console.log(`${(100 * v / total).toFixed(2).padStart(6)}% ${k}`));
  console.log("blocos distintos amostrados", blocks.size);
}
