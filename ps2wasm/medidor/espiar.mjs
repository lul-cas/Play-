import fs from "node:fs";
import path from "node:path";
import { root } from "./chrome.mjs";
const [dir, ...cmds] = process.argv.slice(2);
const [port, wsPath] = fs.readFileSync(path.join(root, dir, "DevToolsActivePort"), "utf8").trim().split("\n");
const ws = new WebSocket(`ws://127.0.0.1:${port}${wsPath}`);
await new Promise((r) => (ws.onopen = r));
let id = 0;
const pend = new Map(), threads = [], paused = new Map();
ws.onmessage = (e) => {
  const m = JSON.parse(e.data);
  if (m.id) return pend.get(m.id)(m.error ?? m.result);
  if (m.method === "Target.attachedToTarget") threads.push({ s: m.params.sessionId, type: m.params.targetInfo.type });
  if (m.method === "Debugger.paused") paused.set(m.sessionId, m.params.callFrames);
};
const send = (method, params = {}, sessionId) => Promise.race([new Promise((r) => { pend.set(++id, r); ws.send(JSON.stringify({ id, method, params, sessionId })); }), new Promise((r) => setTimeout(() => r("sem resposta"), 4000))]);
const { targetInfos } = await send("Target.getTargets");
const page = targetInfos.find((t) => t.type === "page" && t.url !== "about:blank");
const { sessionId } = await send("Target.attachToTarget", { targetId: page.targetId, flatten: true });
await send("Target.setAutoAttach", { autoAttach: true, waitForDebuggerOnStart: false, flatten: true }, sessionId);
for (const c of cmds) console.log(c.slice(0, 60), "=>", JSON.stringify((await send("Runtime.evaluate", { expression: c, returnByValue: true }, sessionId))?.result?.value));
for (const t of [{ s: sessionId, type: "page" }, ...threads]) {
  await send("Debugger.enable", {}, t.s);
  await send("Debugger.pause", {}, t.s);
  await new Promise((r) => setTimeout(r, 1500));
  console.log("==", t.type, (paused.get(t.s) ?? []).slice(0, 14).map((f) => f.functionName || `?${f.url.split("/").pop()}:${f.location.lineNumber}:${f.location.columnNumber}`).join(" < ") || "nao parou");
  await send("Debugger.resume", {}, t.s);
}
ws.close();
process.exit(0);
