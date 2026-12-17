import fs from "node:fs";
const [file, index = "0"] = process.argv.slice(2);
const p = JSON.parse(fs.readFileSync(file, "utf8")).filter((p) => p.nodes.some((n) => /CPS2VM|ExecuteMicroProgram|CSubSystem|CGSH_OpenGL/.test(n.callFrame.functionName)))[+index];
const byId = new Map(p.nodes.map((n) => [n.id, n]));
const parent = new Map();
for (const n of p.nodes) for (const c of n.children ?? []) parent.set(c, n.id);
const paths = new Map();
let total = 0;
p.samples.forEach((id, i) => {
  total += p.timeDeltas[i];
  if (!/timedwait|futex_wait/.test(byId.get(id).callFrame.functionName)) return;
  const names = [];
  for (let n = parent.get(id); n && names.length < 4; n = parent.get(n)) {
    const name = byId.get(n).callFrame.functionName;
    if (/::/.test(name) && !/^(void |bool |unsigned |std::)/.test(name)) names.push(name.replace(/\(.*/, ""));
  }
  const key = names.join(" < ");
  paths.set(key, (paths.get(key) ?? 0) + p.timeDeltas[i]);
});
for (const [k, v] of [...paths].sort((a, b) => b[1] - a[1]).slice(0, 8)) console.log(`${(100 * v / total).toFixed(1).padStart(5)}% ${k}`);
