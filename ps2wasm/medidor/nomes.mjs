import fs from "node:fs";
const b = fs.readFileSync(process.argv[2]);
let at = 8;
const leb = () => { let r = 0, s = 0, x; do { x = b[at++]; r |= (x & 127) << s; s += 7; } while (x & 128); return r >>> 0; };
const names = new Map();
while (at < b.length) {
  const id = b[at++], size = leb(), end = at + size;
  if (id === 0) {
    const n = leb(), name = b.toString("utf8", at, at + n);
    at += n;
    if (name === "name") while (at < end) {
      const sub = b[at++], subEnd = leb() + at;
      if (sub === 1) for (let c = leb(); c > 0; c--) { const i = leb(), l = leb(); names.set(i, b.toString("utf8", at, at + l)); at += l; }
      at = subEnd;
    }
  }
  at = end;
}
for (const i of process.argv.slice(3)) console.log(i, names.get(+i));
