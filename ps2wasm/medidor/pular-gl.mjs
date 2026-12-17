import fs from "node:fs";
import path from "node:path";
import { createHash } from "node:crypto";
import { openPlay, root, sleep } from "./chrome.mjs";
const [build, estado, ...listas] = process.argv.slice(2);
const wasm = path.join(root, "builds", build, "Play.wasm");
const blocos = `blocos-${createHash("sha256").update(fs.readFileSync(wasm)).digest("hex").slice(0, 16)}.bin`;
const copy = path.join(root, "builds", "pular-gl");
fs.mkdirSync(copy, { recursive: true });
fs.copyFileSync(wasm, path.join(copy, "Play.wasm"));
for (const lista of ["", ...listas]) {
  const hook = `if (typeof WebGL2RenderingContext !== "undefined" && typeof document === "undefined") { let frames = 0; const t = OffscreenCanvas.prototype.transferToImageBitmap; OffscreenCanvas.prototype.transferToImageBitmap = function () { frames++; return t.call(this); }; for (const k of ${JSON.stringify(lista.split(",").filter(Boolean))}) { const f = WebGL2RenderingContext.prototype[k]; WebGL2RenderingContext.prototype[k] = function (...a) { if (frames < 300) return f.apply(this, a); }; } }\n`;
  fs.writeFileSync(path.join(copy, "Play.js"), hook + fs.readFileSync(path.join(root, "builds", build, "Play.js"), "utf8"));
  const p = await openPlay({ build: "pular-gl", disc: "nfsmw.iso", unlimited: "0", vu1: "1", blocos });
  await sleep(4000);
  await p.ev(`window.loadState("${estado}")`);
  await p.ev("M.setEeSlowdownWhenLate(true); M.setMinDrawInterval(2);");
  await sleep(22000);
  const gpu = async () => (await p.send("SystemInfo.getProcessInfo")).processInfo.find((x) => x.type === "GPU").cpuTime;
  const a = await gpu(), f = await p.ev("window.presented"), t = Date.now();
  await sleep(6000);
  const n = await p.ev("window.presented") - f, s = (Date.now() - t) / 1000;
  console.log(`sem [${lista}]`.padEnd(50), `${(n / s).toFixed(1)} quadros/s, GPU ${((await gpu() - a) * 1000 / n).toFixed(1)} ms de CPU por quadro, ${((await gpu() - a) / s * 100).toFixed(0)}%`);
  await p.close();
}
