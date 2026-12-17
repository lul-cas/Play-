import fs from "node:fs";
import path from "node:path";
import { openPlay, root, sleep } from "./chrome.mjs";
const [build, estado, piloto] = process.argv.slice(2);
const hook = `(() => {
  if (typeof WebGL2RenderingContext === "undefined" || typeof document !== "undefined") return;
  const channel = new BroadcastChannel("contagem"), P = WebGL2RenderingContext.prototype;
  let C = {}, frames = 0, bound = null, seen = new Map(), n = 0;
  const add = (k, px) => { const c = (C[k] ??= [0, 0]); c[0]++; c[1] += px; };
  const bind = P.bindTexture; P.bindTexture = function (t, x) { bound = x; return bind.call(this, t, x); };
  const hash = (v) => { let h = 2166136261; const s = Math.max(1, v.length >> 9); for (let i = 0; i < v.length; i += s) h = Math.imul(h ^ v[i], 16777619); return h >>> 0; };
  for (const k of ["texSubImage2D", "texStorage2D", "texImage2D"]) { const f = P[k]; P[k] = function (...a) {
    if (k === "texSubImage2D") {
      const data = a[8], off = a[9] ?? 0, size = a[4] * a[5] * (a[7] === 5121 ? (a[6] === 6408 ? 4 : 1) : 2);
      let again = "";
      if (data && data.BYTES_PER_ELEMENT) { const b = data.subarray(off, off + size / data.BYTES_PER_ELEMENT); const key = a[4] + "x" + a[5] + ":" + hash(b); again = seen.has(key) ? " REPETIDA" : " inedita"; seen.set(key, frames); }
      add(k + " " + a[4] + "x" + a[5] + " fmt " + a[6].toString(16) + "/" + a[7].toString(16) + (a[1] ? " mip" : "") + (a[2] || a[3] ? " parcial" : "") + again, a[4] * a[5]);
    } else add(k + " " + (k === "texStorage2D" ? a[3] + "x" + a[4] + " fmt " + a[2].toString(16) + " niveis " + a[1] : a[3] + "x" + a[4]), 0);
    return f.apply(this, a); }; }
  const t = OffscreenCanvas.prototype.transferToImageBitmap;
  OffscreenCanvas.prototype.transferToImageBitmap = function () { if (++frames % 50 === 0) { channel.postMessage({ C, S: {} }); C = {}; } return t.call(this); };
})();
`;
const copy = path.join(root, "builds", "contar-gl");
fs.mkdirSync(copy, { recursive: true });
fs.copyFileSync(path.join(root, "builds", build, "Play.wasm"), path.join(copy, "Play.wasm"));
fs.writeFileSync(path.join(copy, "Play.js"), hook + fs.readFileSync(path.join(root, "builds", build, "Play.js"), "utf8"));
const p = await openPlay({ build: "contar-gl", disc: "nfsmw.iso", unlimited: "0", vu1: "1", blocos: "" });
await sleep(4000);
await p.ev(`window.loadState("${estado}")`);
await p.ev("M.setEeSlowdownWhenLate(true); M.setMinDrawInterval(2);");
if (piloto) await p.ev(fs.readFileSync(path.join(root, "medidor", "piloto.js"), "utf8"));
await sleep(30000);
const { C } = JSON.parse(await p.ev("JSON.stringify(window.counts.at(-1))"));
const rows = Object.entries(C).map(([k, [n, px]]) => [k, n / 50, px / 50]);
const sum = (re) => rows.filter(([k]) => re.test(k)).reduce((s, [, n, px]) => [s[0] + n, s[1] + px], [0, 0]).map((x) => Math.round(x));
console.log(`${estado} por quadro: envios ${sum(/^texSub/)}, repetidos ${sum(/REPETIDA/)}, ineditos ${sum(/inedita/)}, texStorage ${sum(/^texStorage/)[0]}`);
for (const [k, n, px] of rows.sort((a, b) => b[2] - a[2]).slice(0, 26)) console.log(n.toFixed(1).padStart(6), Math.round(px).toString().padStart(9), k);
await p.close();
