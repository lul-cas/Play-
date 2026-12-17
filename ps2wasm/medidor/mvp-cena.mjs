import fs from "node:fs";
import path from "node:path";
import { spawn } from "node:child_process";
import { openPlay, root, sleep } from "./chrome.mjs";

const args = Object.fromEntries(process.argv.slice(2).map((a) => a.replace(/^--/, "").split("=")));
const server = spawn(process.execPath, [path.join(root, "mvp", "servidor.mjs"), "8123"], { stdio: "ignore" });
await sleep(1000);
const p = await openPlay({}, { url: "http://localhost:8123/" });
const setFile = async (selector, file) => {
  const { root: doc } = await p.send("DOM.getDocument", {}, p.sessionId);
  const { nodeId } = await p.send("DOM.querySelector", { nodeId: doc.nodeId, selector }, p.sessionId);
  await p.send("DOM.setFileInputFiles", { files: [path.join(root, "jogo", file)], nodeId }, p.sessionId);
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
  await sleep(+(args.antes ?? 6) * 1000);
  await p.ev(`document.getElementById("carregar").click()`);
  const key = (type, code = "KeyZ") => p.ev(`document.getElementById("outputCanvas").dispatchEvent(new KeyboardEvent("${type}",{code:"${code}",key:"${code}",bubbles:true}))`);
  const tap = async (code, ms) => { await key("keydown", code); await sleep(ms); await key("keyup", code); };
  const dir = path.join(root, "capturas", "jogo", args.tag ?? "cena");
  fs.mkdirSync(dir, { recursive: true });
  await sleep(1500);
  if (args.piloto) await p.ev(fs.readFileSync(path.join(root, "medidor", "piloto.js"), "utf8"));
  else await key("keydown");
  const changes = [], racing = [];
  console.log("escala na tela:", await p.ev(`document.getElementById("escala").value`));
  if (args.reaplicar) await p.ev(`(() => { const e = document.getElementById("escala"); e.value = "${args.reaplicar}"; e.dispatchEvent(new Event("change")); })()`);
  const speeds = [];
  const until = Date.now() + +(args.secs ?? 60) * 1000;
  for (let i = 0; Date.now() < until; i++) {
    const next = Date.now() + 1000;
    if (args.reposicionar && i % +args.reposicionar === 0) await tap("Backspace", 200);
    if (args.reposicionar) await tap(i % 2 ? "ArrowLeft" : "ArrowRight", 120);
    speeds.push(parseInt(await p.ev(`document.getElementById("medida").textContent`)));
    if (args.piloto) { changes.push(await p.ev("window.piloto.change")); racing.push(await p.ev("window.piloto.racing")); }
    if ((args.reposicionar || args.piloto) && i % 5 === 4) {
      const { data } = await p.send("Page.captureScreenshot", { format: "jpeg", quality: 80 }, p.sessionId);
      fs.writeFileSync(path.join(dir, `${String(i + 1).padStart(3, "0")}.jpg`), Buffer.from(data, "base64"));
    }
    await sleep(Math.max(0, next - Date.now()));
  }
  console.log(speeds.join(" "));
  if (args.piloto) {
    const warm = +(args.aquecer ?? 40);
    const describe = (v) => { const o = [...v].sort((a, b) => a - b); const q = (f) => o[Math.floor(f * (o.length - 1))]; return o.length ? `${o.length} s, mediana ${q(0.5)}%, p10 ${q(0.1)}%, minimo ${o[0]}%` : "nenhuma amostra"; };
    console.log("mapa:", changes.join(" "));
    console.log("na pista, andando:", describe(speeds.filter((_, i) => i >= warm && racing[i] && changes[i] >= 40)));
    console.log("na pista, parado: ", describe(speeds.filter((_, i) => i >= warm && racing[i] && changes[i] < 40)));
    console.log("fora da pista:    ", describe(speeds.filter((_, i) => i >= warm && !racing[i])));
    console.log("na pista:", racing.map((r) => (r ? "1" : "0")).join(""));
    console.log("manobras de re:", await p.ev("window.piloto.recoveries"));
  }
  if (args.perfil) {
    const targets = [{ s: p.sessionId }, ...p.threads.filter((t) => t.type === "worker")];
    for (const t of targets) { await p.send("Profiler.enable", {}, t.s); await p.send("Profiler.start", {}, t.s); }
    await sleep(6000);
    const out = [];
    for (const t of targets) out.push((await p.send("Profiler.stop", {}, t.s)).profile);
    fs.writeFileSync(path.join(root, "out", `${args.perfil}.json`), JSON.stringify(out));
  }
} finally {
  await p.close();
  server.kill();
}
