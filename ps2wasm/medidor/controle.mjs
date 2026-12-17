import fs from "node:fs";
import path from "node:path";
import { spawn } from "node:child_process";
import { openPlay, root, sleep } from "./chrome.mjs";
const dir = path.join(root, "capturas", "jogo", "controle");
fs.mkdirSync(dir, { recursive: true });
const server = spawn(process.execPath, [path.join(root, process.argv[2] ?? "mvp-teste", "servidor.mjs"), "8123"], { stdio: "ignore" });
await sleep(1000);
const script = `{
  window.erros = [];
  addEventListener("error", (e) => erros.push(e.message));
  addEventListener("unhandledrejection", (e) => erros.push(String(e.reason)));
  window.original = [String(navigator.getGamepads), Array.isArray(navigator.getGamepads()), navigator.getGamepads().length].join(" ");
  window.pad = { id: "Simulado", mapping: "standard", axes: [0, 0, 0, 0], buttons: Array.from({ length: 17 }, () => ({ pressed: false })) };
  window.ligado = false;
  navigator.getGamepads = () => [null, ligado ? pad : null, null, null];
  window.ligar = (sim, mapping = "standard") => { ligado = sim; pad.mapping = mapping; dispatchEvent(Object.assign(new Event(sim ? "gamepadconnected" : "gamepaddisconnected"), { gamepad: pad })); };
}`;
const p = await openPlay({}, { url: "http://localhost:8123/", script });
const shot = async (name) => {
  const { data } = await p.send("Page.captureScreenshot", { format: "jpeg", quality: 85 }, p.sessionId);
  fs.writeFileSync(path.join(dir, `${name}.jpg`), Buffer.from(data, "base64"));
};
const A = 0, X = 2, Start = 9, right = 15;
const hold = (i, on) => p.ev(`pad.buttons[${i}].pressed = ${on}`);
const press = async (i, ms = 150) => { await hold(i, true); await sleep(ms); await hold(i, false); };
const stick = (i, v) => p.ev(`pad.axes[${i}] = ${v}`);
const status = async (label) => console.log(label.padEnd(24), await p.ev(`[document.getElementById("medida").textContent, document.getElementById("aviso").textContent, erros.join(";")].join(" | ")`));
try {
  console.log("API do navegador:", await p.ev("original"));
  await p.ev(`ligar(true, "")`);
  await status("controle fora do padrao");
  await p.ev("ligar(true)");
  await status("controle ligado");
  await shot("00-inicio");
  await p.send("DOM.enable", {}, p.sessionId);
  const { root: doc } = await p.send("DOM.getDocument", {}, p.sessionId);
  const { nodeId } = await p.send("DOM.querySelector", { nodeId: doc.nodeId, selector: "#arquivo" }, p.sessionId);
  await p.send("DOM.setFileInputFiles", { files: [path.join(root, "jogo", "nfsmw.iso")], nodeId }, p.sessionId);
  await sleep(60000);
  for (let i = 0; i < 9; i++) { await press(i === 8 ? A : Start); await sleep(4000); }
  await shot("01-menu");
  for (let i = 0; i < 2; i++) { await press(right); await sleep(2500); }
  await shot("02-quick-race");
  for (let i = 0; i < 3; i++) { await press(A); await sleep(6000); }
  await shot("03-entrando");
  await sleep(+(process.env.ESPERA ?? 25000));
  await status("antes da corrida");
  await shot("04-largada");
  await hold(A, true);
  for (let i = 0; i < 4; i++) { await sleep(2500); await shot(`05-acelerando-${i}`); }
  await stick(0, -1);
  await sleep(1200);
  await shot("06-esquerda");
  await stick(0, 1);
  await sleep(1200);
  await shot("07-direita");
  await stick(0, 0);
  await hold(A, false);
  await hold(X, true);
  await sleep(6000);
  await shot("08-freio-e-re");
  await hold(X, false);
  await hold(A, true);
  await sleep(4000);
  await p.ev("ligar(false)");
  await status("desligado acelerando");
  await sleep(6000);
  await shot("09-desligado");
  await hold(A, false);
  await p.ev("ligar(true)");
  await press(Start);
  await sleep(2500);
  await shot("10-pausa");
  await status("fim");
} finally {
  await p.close();
  server.kill();
}
