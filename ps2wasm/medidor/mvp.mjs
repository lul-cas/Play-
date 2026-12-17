import fs from "node:fs";
import path from "node:path";
import { spawn } from "node:child_process";
import { openPlay, root, sleep } from "./chrome.mjs";
import { wave } from "./som.mjs";

const dir = path.join(root, "capturas", "jogo", process.argv[2] ?? "mvp");
fs.mkdirSync(dir, { recursive: true });
const server = spawn(process.execPath, [path.join(root, process.argv[3] ?? "mvp-teste", "servidor.mjs"), "8123"], { stdio: "ignore" });
await sleep(1000);
const script = `{
  window.erros = [];
  window.M = {};
  window.medidas = [];
  setInterval(() => { const m = document.getElementById("medida")?.textContent.match(/\\d+/g); if (m) window.medidas.push(m.map(Number)); }, 1000);
  addEventListener("error", (e) => erros.push(e.message));
  addEventListener("unhandledrejection", (e) => erros.push(String(e.reason)));
  const connect = AudioNode.prototype.connect;
  AudioNode.prototype.connect = function (target, ...rest) {
    if (target instanceof AudioDestinationNode) { window.soundOutput = this; window.analyser = this.context.createAnalyser(); connect.call(this, window.analyser); }
    return connect.call(this, target, ...rest);
  };
  window.volume = () => {
    if (!window.analyser) return "sem audio";
    const v = new Float32Array(analyser.fftSize);
    analyser.getFloatTimeDomainData(v);
    return analyser.context.state + " " + Math.sqrt(v.reduce((a, b) => a + b * b, 0) / v.length).toFixed(4);
  };
}`;
const p = await openPlay({}, { url: "http://localhost:8123/", script });
const shot = async (name) => {
  const { data } = await p.send("Page.captureScreenshot", { format: "jpeg", quality: 85 }, p.sessionId);
  fs.writeFileSync(path.join(dir, `${name}.jpg`), Buffer.from(data, "base64"));
};
const codes = { Enter: 13, KeyZ: 90, ArrowUp: 38, ArrowDown: 40, ArrowLeft: 37, ArrowRight: 39, KeyS: 83, KeyX: 88, KeyA: 65, Digit1: 49, Digit2: 50, Digit8: 56, Digit9: 57 };
const key = (type, code) => p.send("Input.dispatchKeyEvent", { type, code, key: code, windowsVirtualKeyCode: codes[code] }, p.sessionId);
const press = async (code, hold = 300) => { await key("rawKeyDown", code); await sleep(hold); await key("keyUp", code); };
const click = async (id) => {
  const [x, y] = JSON.parse(await p.ev(`(() => { const r = document.getElementById("${id}").getBoundingClientRect(); return JSON.stringify([r.x + r.width / 2, r.y + r.height / 2]); })()`));
  for (const type of ["mousePressed", "mouseReleased"]) await p.send("Input.dispatchMouseEvent", { type, x, y, button: "left", clickCount: 1 }, p.sessionId);
};
const status = async (label) => console.log(label.padEnd(22), await p.ev(`[document.getElementById("medida").textContent, window.volume?.(), document.getElementById("aviso").textContent, "foco:" + document.activeElement.id, window.erros.join("; ")].join(" | ")`));
try {
  await sleep(3000);
  await status("pagina aberta");
  await shot("00-inicio");
  await click("aviso");
  await p.send("DOM.enable", {}, p.sessionId);
  const { root: doc } = await p.send("DOM.getDocument", {}, p.sessionId);
  const { nodeId } = await p.send("DOM.querySelector", { nodeId: doc.nodeId, selector: "#arquivo" }, p.sessionId);
  await p.send("DOM.setFileInputFiles", { files: [path.join(root, "jogo", "nfsmw.iso")], nodeId }, p.sessionId);
  for (let i = 1; i <= 6; i++) { await sleep(10000); await status(`${i * 10} s`); await shot(`0${i}-carga`); }
  for (let i = 0; i < 9; i++) { await press(i === 8 ? "KeyZ" : "Enter"); await sleep(4000); }
  await status("menu");
  await shot("10-menu");
  await click("salvar");
  await sleep(5000);
  await status("salvo");
  for (let i = 0; i < 2; i++) { await press("ArrowRight", 100); await sleep(2500); }
  await shot("11-depois-da-seta");
  await click("carregar");
  await sleep(5000);
  await status("carregado");
  await shot("12-carregado");
  await p.send("Page.reload", {}, p.sessionId);
  await sleep(4000);
  const { root: again } = await p.send("DOM.getDocument", {}, p.sessionId);
  const input = await p.send("DOM.querySelector", { nodeId: again.nodeId, selector: "#arquivo" }, p.sessionId);
  await p.send("DOM.setFileInputFiles", { files: [path.join(root, "jogo", "nfsmw.iso")], nodeId: input.nodeId }, p.sessionId);
  await sleep(6000);
  await click("carregar");
  await sleep(6000);
  await status("apos recarregar");
  await shot("13-apos-recarregar");
  for (let i = 0; i < 2; i++) { await press("ArrowRight", 100); await sleep(2500); }
  await shot("14-quick-race");
  for (let i = 0; i < 3; i++) { await press("KeyZ", 100); await sleep(6000); }
  await shot("15-entrando");
  await p.ev(fs.readFileSync(path.join(root, "medidor", "gravar-som.js"), "utf8"));
  await p.ev("window.medidas = []");
  await p.ev(fs.readFileSync(path.join(root, "medidor", "piloto.js"), "utf8"));
  for (let i = 0; i < 24; i++) {
    await sleep(9000);
    await status(`corrida ${(i + 1) * 9} s`);
    await shot(`${16 + i}-corrida`);
  }
  console.log("por segundo [quadros, velocidade]:", await p.ev("window.medidas.map((m) => m.join('/')).join(' ')"));
  const { rate, total } = await p.ev("window.soundInfo()");
  const sound = [];
  for (let at = 0; at < total; at += 440960) sound.push(Buffer.from(await p.ev(`window.soundPart(${at}, 440960)`), "base64"));
  fs.writeFileSync(path.join(root, "out", "som-pagina.wav"), wave(Buffer.concat(sound), rate));
  await press("Enter");
  await sleep(3000);
  await shot("40-pausa");
  const size = await p.ev(`(async () => {
    const { name } = (await indexedDB.databases()).find((d) => d.name.startsWith("blocos-"));
    const finish = (request) => new Promise((resolve) => (request.onsuccess = () => resolve(request.result)));
    const parts = await finish((await finish(indexedDB.open(name))).transaction("partes").objectStore("partes").getAll());
    window.allBlocks = new Uint8Array(await new Blob(parts).arrayBuffer());
    return allBlocks.length;
  })()`);
  const out = [];
  for (let at = 0; at < size; at += 3000000) {
    out.push(Buffer.from(await p.ev(`(() => { const v = allBlocks.subarray(${at}, ${at + 3000000}); let s = ""; for (let i = 0; i < v.length; i += 32768) s += String.fromCharCode(...v.subarray(i, i + 32768)); return btoa(s); })()`), "base64"));
  }
  fs.writeFileSync(path.join(root, "out", "blocos-pagina.bin"), Buffer.concat(out));
  console.log("blocos no navegador:", size, "bytes");
} finally {
  await p.close();
  server.kill();
}
