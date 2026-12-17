import fs from "node:fs";
import path from "node:path";
import crypto from "node:crypto";
import { spawnSync } from "node:child_process";
import { root } from "./chrome.mjs";
const [build, base, tracks, ...extra] = process.argv.slice(2);
const wasm = fs.readFileSync(path.join(root, "builds", build.replace(/-nomes$/, ""), "Play.wasm"));
const store = path.join(root, "jogo", `blocos-${crypto.createHash("sha256").update(wasm).digest("hex").slice(0, 16)}.bin`);
for (const track of tracks.split(",")) {
  fs.copyFileSync(base, store);
  for (const round of ["nova", "repetida"]) {
    const name = `${track}-${round}`;
    const { stdout, stderr } = spawnSync(process.execPath, [path.join(import.meta.dirname, "regime.mjs"), build, `--estado=${track}.zip`, "--escala=1/1", "--intervalo=2", "--atraso=1", "--blocos=1", "--secs=46", "--aquecer=45", `--som=${name}`, ...extra.map((e) => e.replaceAll("%", name))], { encoding: "utf8" });
    const pick = (re) => stdout.match(re)?.[0] ?? "";
    console.log(`== ${track} ${round}: ${pick(/blocos novos: \d+/)}\n   ${pick(/comeco.*/)}\n   ${pick(/mudanca.*/).slice(0, 330)}\n   ${pick(/andando.*/)}`);
    if (!stdout.includes("comeco")) console.log(stderr.slice(0, 600));
    console.log("   " + spawnSync(process.execPath, [path.join(import.meta.dirname, "ouvir.mjs"), name], { encoding: "utf8" }).stdout.trim().slice(0, 80));
  }
}
