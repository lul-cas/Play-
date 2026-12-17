import fs from "node:fs";
import path from "node:path";
import { openPlay, root, sleep } from "./chrome.mjs";
const [build, state, ...angles] = process.argv.slice(2);
const p = await openPlay({ build, disc: "nfsmw.iso", unlimited: "0", vu1: "1", blocos: process.env.BLOCOS });
const input = (i, v) => p.ev(`M.setGamepadInput(${i}, ${v})`);
await sleep(48000);
for (const angle of angles) {
  await input(0, 127);
  await input(13, 0);
  await p.ev(`window.loadState("${state}.zip")`);
  await sleep(1500);
  if (angle !== "solto") { await input(13, 1); await input(0, angle); }
  await sleep(2500);
  const { data } = await p.send("Page.captureScreenshot", { format: "jpeg", quality: 85 }, p.sessionId);
  fs.writeFileSync(path.join(root, "out", "tmp", `volante-${angle}.jpg`), Buffer.from(data, "base64"));
  console.log("volante", angle);
}
await p.close();
