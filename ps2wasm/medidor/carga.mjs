import { execFileSync, spawn } from "node:child_process";
const run = (f, a) => execFileSync(f, a, { encoding: "utf8" });
const others = () => Number(run("powershell", ["-NoProfile", "-Command", "(Get-Process cs2 -ErrorAction SilentlyContinue | Measure-Object CPU -Sum).Sum"]).trim().replace(",", ".") || 0);
const gpu = [];
const timer = setInterval(() => { try { gpu.push(Number(run("nvidia-smi", ["--query-gpu=utilization.gpu", "--format=csv,noheader,nounits"]))); } catch {} }, 4000);
const before = others(), start = Date.now();
const child = spawn(process.execPath, process.argv.slice(2), { stdio: "inherit" });
child.on("exit", () => {
  clearInterval(timer);
  console.log(`   carga: cs2 usou ${((others() - before) / (Date.now() - start) * 100000).toFixed(0)}% de um nucleo; placa de video em ${gpu.join(" ")}%`);
});
