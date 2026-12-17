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
  await setFile("#estadoTeste", "menu.zip");
  await p.ev(`(async () => {
    const dir = await navigator.storage.getDirectory();
    const w = await (await dir.getFileHandle("nfsmw.iso.estado.zip", { create: true })).createWritable();
    await w.write(document.getElementById("estadoTeste").files[0]);
    await w.close();
  })()`);
  await setFile("#arquivo", "nfsmw.iso");
  await sleep(6000);
  for (let i = 0; i < +(args.vezes ?? 8); i++) {
    const n = String(i).padStart(2, "0");
    await p.ev(`document.getElementById("carregar").click()`);
    await sleep(6000 + i * 370);
    await tap("KeyZ");
    await sleep(5000);
    await tap("KeyZ");
    await sleep(6000);
    await shot(`${n}-a-brief`);
    if (args.piloto) {
      await p.ev(fs.readFileSync(path.join(root, "medidor", "piloto.js"), "utf8"));
      const keys = [];
      for (let k = 0; k < 30; k++) { await sleep(1000); keys.push(await p.ev("window.piloto.keys()")); }
      console.log(keys.join(" | "));
      await shot(`${n}-a2-com-piloto`);
      await p.ev("window.piloto.stop()");
      await sleep(1500);
    }
    await tap("KeyZ");
    await sleep(9000);
    await shot(`${n}-b-depois`);
    console.log(n, await p.ev(`document.getElementById("medida").textContent`));
  }
} finally {
  await p.close();
  server.kill();
}
