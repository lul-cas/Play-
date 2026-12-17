import fs from "node:fs";
for (const tag of process.argv.slice(2)) {
  const files = fs.readdirSync("../resultados").filter((f) => f.startsWith(`${tag}-thread`));
  for (const f of files) {
    const p = JSON.parse(fs.readFileSync(`../resultados/${f}`));
    if (!p.nodes.some((n) => n.callFrame.functionName.startsWith("CGenericMipsExecutor"))) continue;
    const by = new Map(p.nodes.map((n) => [n.id, n]));
    for (const n of p.nodes) for (const c of n.children ?? []) by.get(c).parent = n;
    const isJit = (n) => /^wasm-function\[/.test(n.callFrame.functionName) && !n.callFrame.url.includes("Play.wasm");
    const chain = (n) => { const r = []; for (let k = n; k; k = k.parent) r.push(k); return r; };
    const cpuOf = (c) => {
      for (const k of c) {
        const m = k.callFrame.functionName.match(/^CGenericMipsExecutor<(\w+), (\d+)u>/);
        if (m) return m[1] === "BlockLookupTwoWay" ? "EE" : m[2] === "8" ? "VU" : "IOP";
      }
      return null;
    };
    const cat = new Map();
    const mods = new Map();
    const add = (m, k, v) => m.set(k, (m.get(k) ?? 0) + v);
    let total = 0;
    p.samples.forEach((s, i) => {
      const n = by.get(s);
      const dt = p.timeDeltas[i];
      total += dt;
      const c = chain(n);
      const name = n.callFrame.functionName;
      const cpu = cpuOf(c);
      const below = c.findIndex((k) => isJit(k));
      const near = below < 0 ? c : c.slice(0, below);
      const inVif = near.some((k) => /CVif1?::|CDMAC::|Dmac::/.test(k.callFrame.functionName));
      const inGif = c.some((k) => /^CGIF::/.test(k.callFrame.functionName));
      let key;
      if (isJit(n)) { key = `${cpu} codigo gerado`; add(mods, `${cpu} ${n.callFrame.url.split("/").pop()}`, dt); }
      else if (/^\(idle\)|futex_wait|timedwait/.test(name)) key = "espera";
      else if (/^CGenericMipsExecutor/.test(name)) key = `${cpu} despacho (Execute)`;
      else if (inGif) key = "GIF/pacotes GS";
      else if (inVif) key = "DMA e VIF (unpack/comandos)";
      else if (below > 0 && c.slice(0, below).some((k) => /Proxy|MemoryUtils/.test(k.callFrame.functionName))) key = `${cpu} saida para C++ (proxies)`;
      else if (below > 0 && /wasm-to-js|js-to-wasm/.test(name)) key = `${cpu} saida para C++ (proxies)`;
      else if (/garbage/.test(name)) key = "GC";
      else key = cpu ? `${cpu} outros` : "outros";
      add(cat, key, dt);
    });
    console.log(`== ${f} total ${(total / 1e6).toFixed(1)} s`);
    for (const [k, v] of [...cat].sort((a, b) => b[1] - a[1])) console.log(`${(100 * v / total).toFixed(1).padStart(6)} %  ${k}`);
    const px = new Map();
    p.samples.forEach((s2, i) => { const c = chain(by.get(s2)); const b = c.findIndex(isJit); const q = c.slice(0, Math.max(b, 0)).map((k) => k.callFrame.functionName).filter((x) => /^(Module\.)?_?(MemoryUtils_|[LS][WD][LR]_|EmptyBlock)/.test(x)).pop(); const heavy = c.slice(0, Math.max(b, 0)).some((k) => /CVif|Dmac::|CDMAC|CGIF|CPS2OS/.test(k.callFrame.functionName)); if (q && !heavy) add(px, q.replace(/^Module\./, "").replace(/^_/, ""), p.timeDeltas[i]); });
    console.log("proxies: " + [...px].sort((a, b) => b[1] - a[1]).slice(0, 8).map(([k, v]) => `${k}=${(100 * v / total).toFixed(1)}%`).join(", "));
    const top = [...mods].sort((a, b) => b[1] - a[1]);
    console.log(`blocos amostrados: ${top.length}; maiores: ${top.slice(0, 6).map(([k, v]) => `${k}=${(100 * v / total).toFixed(1)}%`).join(", ")}`);
  }
}
