import fs from "node:fs";

const split = (file) => {
  const out = [];
  let current = null;
  for (const line of fs.readFileSync(file, "latin1").split("\n")) {
    if (line.startsWith(" (func ")) {
      current = { name: line.trim().split(" ")[1].slice(1), lines: [] };
      out.push(current);
    }
    if (current) current.lines.push(line.trim());
    if (line.trimEnd() === " )") current = null;
  }
  return out;
};
const normal = (f) => f.lines.join(" ").replace(/\$[^\s()]+/g, "L").replace(/i32\.const -?\d+/g, "K").replace(/offset=\d+/g, "O");
const [plain, named, ...wanted] = process.argv.slice(2);
const index = new Map();
for (const f of split(named)) {
  const key = normal(f);
  index.set(key, [...(index.get(key) ?? []), f.name]);
}
const functions = new Map(split(plain).map((f) => [f.name, f]));
for (const name of wanted) {
  const f = functions.get(name);
  const found = f && index.get(normal(f));
  console.log(name, found ? `${found.length}: ${found.slice(0, 5).map((n) => n.slice(0, 150)).join(" | ")}` : "sem par");
}
