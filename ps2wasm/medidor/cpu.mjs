import { openPlay, sleep } from "./chrome.mjs";
const [build, blocos, secs = 120, state = ""] = process.argv.slice(2);
const p = await openPlay({ build, disc: "nfsmw.iso", unlimited: "0", vu1: "1", blocos });
const read = async () => (await p.send("SystemInfo.getProcessInfo", {})).processInfo.filter((x) => x.type === "renderer").reduce((s, x) => s + x.cpuTime, 0);
let last = await read(), at = Date.now(); const start = at, rows = [];
if (state) { await sleep(6000); await p.ev(`window.loadState("${state}.zip")`); }
while (Date.now() - start < secs * 1000) {
  await sleep(4000);
  const now = await read(), t = Date.now();
  rows.push(`${((t - start) / 1000).toFixed(0)}s:${((now - last) * 1000 / (t - at)).toFixed(1)}`);
  last = now; at = t;
}
console.log(build, blocos, "nucleos ocupados:", rows.join(" "));
console.log("memoria wasm MB", await p.ev("M.HEAPU8.length >> 20"), "js MB", await p.ev("performance.memory.usedJSHeapSize >> 20"));
await p.close();
