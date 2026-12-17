const uleb = (v) => { const o = []; do { let b = v & 127; v >>>= 7; if (v) b |= 128; o.push(b); } while (v); return o; };
const sleb = (v) => { const o = []; for (;;) { const b = v & 127; v >>= 7; if ((v === 0 && !(b & 64)) || (v === -1 && b & 64)) { o.push(b); return o; } o.push(b | 128); } };
const str = (s) => [s.length, ...Buffer.from(s)];
const sec = (id, body) => [id, ...uleb(body.length), ...body];
const vec = (items) => [...uleb(items.length), ...items.flat()];
const header = [0, 0x61, 0x73, 0x6d, 1, 0, 0, 0];
const type = sec(1, vec([[0x60, 1, 0x7f, 0]]));
const imports = sec(2, vec([[...str("env"), ...str("memory"), 2, 3, 1, ...uleb(1024)], [...str("env"), ...str("t"), 1, 0x70, 0, 1]]));
const load = (o) => [0x20, 0, 0x28, 2, ...uleb(o)];
const body = (seed, ops, tail) => {
  const c = [];
  for (let i = 0; i < ops; i++) c.push(0x20, 0, ...load(((seed + i * 7) % 32) * 16), ...load(((seed + i * 5) % 32) * 16), 0x6a, 0x36, 2, ...uleb(((seed + i * 3) % 32) * 16));
  c.push(0x20, 0, ...load(1024), 0x41, 1, 0x6b, 0x36, 2, ...uleb(1024));
  c.push(...load(1024), 0x45, 0x04, 0x40, 0x0f, 0x0b);
  c.push(0x20, 0, ...tail, 0x0b);
  const f = [0, ...c];
  return [...uleb(f.length), ...f];
};
const memory = new WebAssembly.Memory({ initial: 16, maximum: 1024, shared: true });
const words = new Int32Array(memory.buffer);
const run = (count, ops, mode) => {
  const order = Array.from({ length: count }, (_, i) => i);
  let s = 12345;
  for (let i = count - 1; i > 0; i--) { s = (s * 1103515245 + 12345) & 0x7fffffff; const j = s % (i + 1); [order[i], order[j]] = [order[j], order[i]]; }
  const next = new Array(count);
  order.forEach((o, i) => (next[o] = order[(i + 1) % count]));
  const t = new WebAssembly.Table({ initial: count, element: "anyfunc" });
  const viaTable = (i) => [0x41, ...sleb(next[i]), 0x13, 0, 0];
  const env = { env: { memory, t } };
  if (mode === "modulos") {
    for (let i = 0; i < count; i++) {
      const bytes = [...header, ...type, ...imports, ...sec(3, vec([[0]])), ...sec(7, vec([[...str("f"), 0, 0]])), ...sec(10, vec([body(i, ops, viaTable(i))]))];
      t.set(i, new WebAssembly.Instance(new WebAssembly.Module(new Uint8Array(bytes)), env).exports.f);
    }
  } else {
    const all = Array.from({ length: count }, (_, i) => i);
    const tail = mode === "direto" ? (i) => [0x12, ...uleb(next[i])] : viaTable;
    const bytes = [header, type, imports, sec(3, vec(all.map(() => [0]))), sec(7, vec(all.map((i) => [...str("f" + i), 0, ...uleb(i)]))), sec(10, vec(all.map((i) => body(i, ops, tail(i)))))].flat();
    const e = new WebAssembly.Instance(new WebAssembly.Module(new Uint8Array(bytes)), env).exports;
    all.forEach((i) => t.set(i, e["f" + i]));
  }
  const hops = 20e6;
  let best = Infinity;
  for (let r = 0; r < 6; r++) {
    words[256] = hops;
    const a = performance.now();
    t.get(0)(0);
    best = Math.min(best, (performance.now() - a) * 1e6 / hops);
  }
  return best;
};
for (const count of [100, 1000, 4000]) for (const ops of [5]) console.log(`${count} blocos, ${ops} operacoes:`, ["modulos", "tabela", "direto"].map((m) => `${m} ${run(count, ops, m).toFixed(1)} ns`).join("  "));
