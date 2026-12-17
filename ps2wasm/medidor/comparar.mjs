import fs from "node:fs";
import path from "node:path";
import { root } from "./chrome.mjs";

const [a, b] = process.argv.slice(2).map((t) => path.join(root, "capturas", t));
let different = 0, total = 0;
for (const f of fs.readdirSync(a).filter((x) => x.endsWith(".rgba")).sort()) {
  total++;
  if (!fs.existsSync(path.join(b, f))) { console.log(`${f}: falta em ${b}`); different++; continue; }
  const x = fs.readFileSync(path.join(a, f)), y = fs.readFileSync(path.join(b, f));
  let pixels = 0, max = 0;
  for (let i = 0; i < x.length; i += 4) {
    const d = Math.max(Math.abs(x[i] - y[i]), Math.abs(x[i + 1] - y[i + 1]), Math.abs(x[i + 2] - y[i + 2]));
    if (d) { pixels++; max = Math.max(max, d); }
  }
  if (pixels) { different++; console.log(`${f}: ${pixels} pixels diferentes, diferenca maxima ${max}`); }
}
console.log(`${total - different} de ${total} capturas identicas`);
process.exit(different ? 1 : 0);
