import fs from "node:fs";
import path from "node:path";
import { spawn } from "node:child_process";
import { openPlay, root, sleep } from "./chrome.mjs";

const args = Object.fromEntries(process.argv.slice(2).map((a) => a.replace(/^--/, "").split("=")));
const dir = path.join(root, "capturas", "jogo", args.tag ?? "brief");
fs.rmSync(dir, { recursive: true, force: true });
fs.mkdirSync(dir, { recursive: true });
const server = spawn(process.execPath, [path.join(root, "mvp", "servidor.mjs"), "8124"], { stdio: "ignore" });
await sleep(1000);
const p = await openPlay({}, { url: "http://localhost:8124/" });
const setFile = async (selector, file) => {
  const { root: doc } = await p.send("DOM.getDocument", {}, p.sessionId);
  const { nodeId } = await p.send("DOM.querySelector", { nodeId: doc.nodeId, selector }, p.sessionId);
  await p.send("DOM.setFileInputFiles", { files: [path.join(root, "jogo", file)], nodeId }, p.sessionId);
};
const key = (type, code) => p.ev(`document.getElementById("outputCanvas").dispatchEvent(new KeyboardEvent("${type}",{code:"${code}",key:"${code}",bubbles:true}))`);
const tap = async (code, ms = 250) => { await key("keydown", code); await sleep(ms); await key("keyup", code); };
const shot = async (name) => {
  const { data } = await p.send("Page.captureScreenshot", { format: "jpeg", quality: 80 }, p.sessionId);
  fs.writeFileSync(path.join(dir, `${name}.jpg`), Buffer.from(data, "base64"));
};
try {
  await sleep(3000);
  await p.send("DOM.enable", {}, p.sessionId);
  await p.ev(`document.body.insertAdjacentHTML("beforeend", '<input type="file" id="estadoTeste">')`);
  await setFile("#estadoTeste", args.estado ?? "corrida.zip");
  await p.ev(`(async () => {
    const dir = await navigator.storage.getDirectory();
    const w = await (await dir.getFileHandle("nfsmw.iso.estado.zip", { create: true })).createWritable();
    await w.write(document.getElementById("estadoTeste").files[0]);
    await w.close();
  })()`);
  await setFile("#arquivo", "nfsmw.iso");
  await sleep(6000);
  await p.ev(`document.getElementById("carregar").click()`);
  await sleep(2000);
  await p.ev(fs.readFileSync(path.join(root, "medidor", "piloto.js"), "utf8"));
  const start = Date.now();
  let raced = 0, away = 0, races = 0;
  while ((Date.now() - start) / 1000 < +(args.secs ?? 480)) {
    await sleep(1000);
    const [racing, keys] = JSON.parse(await p.ev("JSON.stringify([window.piloto.racing, window.piloto.keys()])"));
    if (racing) { if (away > 5) races++; away = 0; raced++; } else away++;
    if (!racing) process.stdout.write(`${keys || "-"} `);
    if (away === 70) break;
  }
  console.log(`\n${raced} s na pista, ${races} provas novas, ${away} s fora da pista`);
  await shot("0-fim-do-piloto");
  if (away >= 70) {
    await p.ev("window.piloto.stop()");
    await sleep(2000);
    await p.ev(`document.getElementById("salvar").click()`);
    await sleep(5000);
    const size = await p.ev(`(async () => {
      const file = await (await (await navigator.storage.getDirectory()).getFileHandle("nfsmw.iso.estado.zip")).getFile();
      window.saved = new Uint8Array(await file.arrayBuffer());
      return window.saved.length;
    })()`);
    const parts = [];
    for (let at = 0; at < size; at += 3 << 20) parts.push(Buffer.from(await p.ev(`(() => { let s = ""; const v = window.saved.subarray(${at}, ${at + (3 << 20)}); for (let i = 0; i < v.length; i += 32768) s += String.fromCharCode(...v.subarray(i, i + 32768)); return btoa(s); })()`), "base64"));
    fs.writeFileSync(path.join(root, "jogo", "brief-preso.zip"), Buffer.concat(parts));
    console.log("estado guardado:", size);
    for (const code of ["KeyZ", "KeyZ", "KeyS", "KeyX", "KeyZ"]) { await tap(code); await sleep(5000); await shot(`${Date.now()}-${code}`); }
  }
} finally {
  await p.close();
  server.kill();
}
