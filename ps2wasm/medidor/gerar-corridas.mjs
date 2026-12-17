import fs from "node:fs";
import path from "node:path";
import { openPlay, root, sleep } from "./chrome.mjs";

const [build, cache, ...names] = process.argv.slice(2);
for (const [index, name] of names.entries()) {
  const p = await openPlay({ build, disc: "nfsmw.iso", unlimited: "0", vu1: "1", blocos: cache });
  await sleep(4000);
  await p.ev(`window.loadState("menu.zip")`);
  await p.ev("M.setEeSlowdownWhenLate(true); M.setMinDrawInterval(2)");
  await sleep(2000 + index * 1700);
  const press = async () => {
    for (const type of ["rawKeyDown", "keyUp"]) {
      await p.send("Input.dispatchKeyEvent", { type, code: "KeyZ", key: "KeyZ", windowsVirtualKeyCode: 90 }, p.sessionId);
      await sleep(100);
    }
  };
  await p.ev(`document.getElementById("outputCanvas").focus()`);
  for (let i = 0; i < 3; i++) { await press(); await sleep(6000); }
  await p.ev(fs.readFileSync(path.join(root, "medidor", "piloto.js"), "utf8"));
  let racing = false;
  for (let i = 0; i < 90 && !racing; i++) { await sleep(500); racing = await p.ev("window.piloto.racing"); }
  await p.ev("window.piloto.stop()");
  console.log(name, racing ? "na pista" : "sem mapa", await p.ev(`window.saveState("${name}.zip")`));
  fs.writeFileSync(path.join(root, "out", `${name}.jpg`), Buffer.from((await p.send("Page.captureScreenshot", { format: "jpeg", quality: 85 }, p.sessionId)).data, "base64"));
  await p.close();
}
