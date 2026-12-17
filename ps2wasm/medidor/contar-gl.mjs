import fs from "node:fs";
import path from "node:path";
import { openPlay, root, sleep } from "./chrome.mjs";
const [build, estado] = process.argv.slice(2);
const hook = `(() => {
  if (typeof WebGL2RenderingContext === "undefined" || typeof document !== "undefined") return;
  const channel = new BroadcastChannel("contagem");
  const P = WebGL2RenderingContext.prototype;
  let C = {}, S = {}, frames = 0;
  for (const k of Object.getOwnPropertyNames(P)) {
    const d = Object.getOwnPropertyDescriptor(P, k);
    if (typeof d.value !== "function") continue;
    const f = d.value;
    P[k] = function (...a) {
      C[k] = (C[k] ?? 0) + 1;
      if (k === "bufferData") { const t = k + (a[0] === 0x8A11 ? " uniforme" : " vertices"); C[t] = (C[t] ?? 0) + 1; S[t] = (S[t] ?? 0) + (a[4] ?? a[1].length ?? 0); }
      if (k === "drawArrays") S[k] = (S[k] ?? 0) + a[2];
      if (k === "texSubImage2D") S[k] = (S[k] ?? 0) + a[4] * a[5];
      return f.apply(this, a);
    };
  }
  const t = OffscreenCanvas.prototype.transferToImageBitmap;
  OffscreenCanvas.prototype.transferToImageBitmap = function () {
    if (++frames === 100) { channel.postMessage({ C, S }); C = {}; S = {}; frames = 0; }
    return t.call(this);
  };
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
if (estado === "corrida.zip") await p.ev(fs.readFileSync(path.join(root, "medidor", "piloto.js"), "utf8"));
await sleep(35000);
const { C, S } = JSON.parse(await p.ev("JSON.stringify(window.counts.at(-1))"));
console.log(`${estado}, por quadro:`);
for (const [k, n] of Object.entries(C).sort((a, b) => b[1] - a[1])) console.log(`${(n / 100).toFixed(1).padStart(8)} ${k}${S[k] ? ` (total ${(S[k] / 100).toFixed(0)})` : ""}`);
await p.close();
