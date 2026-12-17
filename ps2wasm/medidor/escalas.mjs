import { execFileSync } from "node:child_process";
const [build, states, scales, rounds = 1, ...extra] = process.argv.slice(2);
for (let r = 0; r < rounds; r++) for (const state of states.split(",")) for (const scale of r % 2 ? scales.split(",").reverse() : scales.split(",")) {
  const out = execFileSync("node", ["regime.mjs", build, `--estado=${state}.zip`, `--escala=${scale}`, "--intervalo=2", "--atraso=1", "--blocos=1", "--secs=36", "--aquecer=35", ...extra], { encoding: "utf8", maxBuffer: 1e8 });
  const a = out.match(/comeco.*/)[0], per = out.match(/por segundo: (.*)/g).find((l) => l.includes("/")).replace("por segundo: ", "").split(" ").map((x) => +x.split("/")[1]).slice(3);
  const sorted = [...per].sort((x, y) => x - y);
  console.log(`${state} EE ${scale}: ${a.replace(/comeco \(.*?\): /, "").replace(" da velocidade", "").replace("intervalo mediano", "med").slice(0, 110)} | por segundo: pior ${sorted[0]}, p10 ${sorted[Math.floor(sorted.length / 10)]}, abaixo de 27: ${per.filter((x) => x < 27).length} de ${per.length}`);
}
