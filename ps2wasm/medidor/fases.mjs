import fs from "node:fs";
for (const f of process.argv.slice(2)) {
  const r = JSON.parse(fs.readFileSync(f));
  const out = [];
  for (let i = 0; i < r.phases.length; i++) {
    const a = r.phases[i].line.match(/phase N=(\d+)/);
    const b = r.phases[i + 1]?.line.match(/load N=(\d+) frames=(\d+)/);
    if (a && b) out.push(`N=${a[1]}:${(1000 * b[2] / (r.phases[i + 1].t - r.phases[i].t)).toFixed(1)}`);
  }
  console.log(r.tag, out.join(" "));
}
