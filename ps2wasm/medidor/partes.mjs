import fs from "node:fs";
const rules = [
  [/WasmCreateFunction|WasmDeleteFunction|CompileBlock|CMipsJitter|Jitter::|CWasmModule|CMemoryFunction/, "compilacao"],
  [/ExecuteMicroProgram|CVpu::Execute|VuExecutor|BlockLookupOneWay, 8u/, "VU"],
  [/CGSHandler|CGSH_OpenGL|GSH_/, "GS"],
  [/CGIF::/, "GIF"],
  [/CVif|Vif1|Vif0/, "VIF"],
  [/CSpuBase|UpdateSpu|CSH_OpenAL|CSoundHandler/, "SPU e som"],
  [/CIopBios|Iop::CSubSystem|CPS2VM::UpdateIop/, "IOP"],
  [/CIPU|IPU_/, "IPU"],
  [/CFrameLimiter|EndFrame/, "espera do limitador"],
  [/cond_timedwait|futex_wait|SendCall|WaitForSingle/, "espera de outra thread"],
  [/CPS2OS|syscall/i, "BIOS do EE"],
  [/Dmac|CDMAC/, "DMAC"],
  [/BlockLookupTwoWay, 4u|CEeExecutor|Ee::CSubSystem::ExecuteCpu|CPS2VM::UpdateEe/, "EE"],
];
for (const file of process.argv.slice(2)) {
  const profiles = JSON.parse(fs.readFileSync(file, "utf8"));
  for (const p of profiles) {
    const byId = new Map(p.nodes.map((n) => [n.id, n]));
    const parent = new Map();
    for (const n of p.nodes) for (const c of n.children ?? []) parent.set(c, n.id);
    if (!p.nodes.some((n) => /CPS2VM|ExecuteMicroProgram|CSubSystem|CGSH_OpenGL/.test(n.callFrame.functionName))) continue;
    const cost = new Map();
    const part = new Map();
    const classify = (id) => {
      if (part.has(id)) return part.get(id);
      let label = "outros";
      for (let at = id; at !== undefined; at = parent.get(at)) {
        const name = byId.get(at).callFrame.functionName;
        const rule = rules.find(([r]) => r.test(name));
        if (rule) { label = rule[1]; break; }
      }
      const f = byId.get(id).callFrame;
      const jit = /^wasm-function\[\d+\]$/.test(f.functionName) && !f.url.includes("Play");
      if (label === "EE" || label === "VU" || label === "IOP") label += jit ? " (codigo gerado)" : " (despacho e apoio)";
      part.set(id, label);
      return label;
    };
    let total = 0;
    p.samples.forEach((id, i) => { const l = classify(id); cost.set(l, (cost.get(l) ?? 0) + p.timeDeltas[i]); total += p.timeDeltas[i]; });
    console.log(`== ${file.split(/[\\/]/).pop()}: ${(total / 1e6).toFixed(1)} s`);
    for (const [l, v] of [...cost].sort((a, b) => b[1] - a[1])) console.log(`${(100 * v / total).toFixed(1).padStart(5)}% ${l}`);
  }
}
