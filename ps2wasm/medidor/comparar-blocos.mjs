import fs from "node:fs";
import path from "node:path";
const read = (name) => {
  const b = fs.readFileSync(path.join(import.meta.dirname, "..", "jogo", name));
  const out = new Map();
  const stats = { registros: 0, copias: 0, porDominio: {} };
  for (let at = 0; at < b.length;) {
    const key = b.toString("hex", at, at + 24), links = b.toString("hex", at + 24, at + 32), size = b.readUInt32LE(at + 32);
    const domain = b.readUInt32LE(at).toString(16);
    const d = (stats.porDominio[domain] ??= { blocos: 0, copias: 0, bytes: 0 });
    stats.registros++;
    at += 36;
    if (size) { out.set(key, links + b.toString("latin1", at, at + size)); d.blocos++; d.bytes += size; } else { stats.copias++; d.copias++; }
    at += size;
  }
  console.log(name, JSON.stringify(stats));
  return out;
};
const [a, b] = process.argv.slice(2).map(read);
if (b) {
  let common = 0, different = 0;
  for (const [k, v] of a) if (b.has(k)) { common++; if (b.get(k) !== v) different++; }
  console.log(`em comum: ${common}, com bytes diferentes: ${different}`);
}
