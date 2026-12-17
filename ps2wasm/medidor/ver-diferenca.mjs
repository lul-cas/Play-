import fs from "node:fs";
const [a, b] = process.argv.slice(2).map((f) => fs.readFileSync(f, "utf8").trim().split("\n").map((l) => JSON.parse(l)));
const walk = (x, y, path) => {
  if (x && typeof x === "object") { for (const k of Object.keys(x)) walk(x[k], y?.[k], `${path}.${k}`); return; }
  if (x !== y) console.log(path, x, y);
};
a.forEach((x, i) => walk(x, b[i], `#${i}`));
console.log(Object.keys(a[0]).join(" "), JSON.stringify(a[0].code ?? a[0].instructions ?? a[0].disasm ?? "").slice(0, 3000));
