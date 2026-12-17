import fs from "node:fs";
import path from "node:path";
import { root } from "./chrome.mjs";

const [dir, pageCode = "window.state", workerCode = "self.name"] = process.argv.slice(2);
const [port, wsPath] = fs.readFileSync(path.join(root, dir, "DevToolsActivePort"), "utf8").trim().split("\n");
const ws = new WebSocket(`ws://127.0.0.1:${port}${wsPath}`);
await new Promise((r) => (ws.onopen = r));
let id = 0;
const pending = new Map(), threads = [], paused = new Map(), notes = [];
ws.onmessage = (e) => {
  const m = JSON.parse(e.data);
  if (m.id) return pending.get(m.id)(m.error ?? m.result);
  if (m.method === "Target.attachedToTarget") threads.push({ s: m.params.sessionId, type: m.params.targetInfo.type });
  if (m.method === "Debugger.paused") paused.set(m.sessionId, m.params.callFrames);
  if (m.method === "Runtime.exceptionThrown") notes.push([m.sessionId, "excecao", m.params.exceptionDetails.exception?.description ?? m.params.exceptionDetails.text]);
  if (m.method === "Runtime.consoleAPICalled") notes.push([m.sessionId, m.params.type, m.params.args.map((a) => a.value ?? a.description).join(" ")]);
};
const pause = (ms) => new Promise((r) => setTimeout(r, ms));
const send = (method, params = {}, sessionId) => Promise.race([
  new Promise((r) => { pending.set(++id, r); ws.send(JSON.stringify({ id, method, params, sessionId })); }),
  pause(4000).then(() => "sem resposta"),
]);
const { targetInfos } = await send("Target.getTargets");
const page = targetInfos.find((t) => t.type === "page" && t.url !== "about:blank");
const { sessionId } = await send("Target.attachToTarget", { targetId: page.targetId, flatten: true });
await send("Target.setAutoAttach", { autoAttach: true, waitForDebuggerOnStart: false, flatten: true }, sessionId);
for (const t of [{ s: sessionId, type: "pagina" }, ...threads.filter((t) => t.s !== sessionId)]) {
  await send("Runtime.enable", {}, t.s);
  await pause(300);
  const r = await send("Runtime.evaluate", { expression: t.type === "pagina" ? pageCode : workerCode, returnByValue: true }, t.s);
  await send("Debugger.enable", {}, t.s);
  await send("Debugger.pause", {}, t.s);
  await pause(1000);
  const stack = (paused.get(t.s) ?? []).slice(0, 10).map((f) => f.functionName || "?").join(" < ") || "ociosa";
  await send("Debugger.resume", {}, t.s);
  console.log(`== ${t.type}: ${JSON.stringify(r?.result?.value ?? r)}`);
  console.log(`   pilha: ${stack}`);
  for (const [s, kind, text] of notes) if (s === t.s) console.log(`   ${kind}: ${String(text).slice(0, 1200)}`);
}
ws.close();
process.exit(0);
