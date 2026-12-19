import fs from "node:fs";
import path from "node:path";
import zlib from "node:zlib";
import crypto from "node:crypto";
import { openPlay, root, sleep } from "./chrome.mjs";

const args = Object.fromEntries(process.argv.slice(2).map((a) => a.replace(/^--/, "").split("=")));
const scenes = { bench: [60, 250, 450, 640, 760, 940, 1100, 1200], cube: [30, 120, 300], vu1: args.quadros ? args.quadros.split(",").map(Number) : [30, 120, 300] };
const W = 854, H = 480;

function png(px) {
  const raw = Buffer.alloc(H * (W * 3 + 1));
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) px.copy(raw, y * (W * 3 + 1) + 1 + x * 3, ((H - 1 - y) * W + x) * 4, ((H - 1 - y) * W + x) * 4 + 3);
  const chunk = (t, d) => {
    const b = Buffer.concat([Buffer.from(t), d]);
    const o = Buffer.alloc(b.length + 8);
    o.writeUInt32BE(d.length, 0);
    b.copy(o, 4);
    o.writeUInt32BE(zlib.crc32(b), b.length + 4);
    return o;
  };
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(W, 0);
  ihdr.writeUInt32BE(H, 4);
  ihdr.set([8, 2, 0, 0, 0], 8);
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", ihdr), chunk("IDAT", zlib.deflateSync(raw)), chunk("IEND", Buffer.alloc(0))]);
}

const dir = path.join(root, "capturas", args.tag ?? args.build);
if (!args.elf) fs.rmSync(dir, { recursive: true, force: true });
fs.mkdirSync(dir, { recursive: true });
const wanted = args.elf ? { [args.elf]: scenes[args.elf] } : scenes;
const store = (elf) => path.join(root, "jogo", `blocos-${args.build}-${elf}.bin`);
let failed = false;
for (const [elf, frames] of Object.entries(wanted)) {
  const play = await openPlay({ build: args.build, elf, unlimited: args.limite ? 0 : 1, capture: frames.join(","), vu1: args.vu1 ?? "1", blocos: args.blocos && fs.existsSync(store(elf)) ? path.basename(store(elf)) : "" });
  for (const n of frames) {
    let data = null;
    for (let i = 0; i < 900 && !data; i++) { data = await play.ev(`window.capture?.(${n}) ?? null`); if (!data) await sleep(100); }
    if (!data) { console.log(`${elf} ${n}: sem captura (${(await play.ev("window.state")).slice(0, 200)})`); failed = true; break; }
    const px = Buffer.from(data, "base64");
    const colors = new Set();
    for (let i = 0; i < px.length; i += 4) colors.add(px.readUInt32LE(i));
    fs.writeFileSync(path.join(dir, `${elf}-${n}.rgba`), px);
    fs.writeFileSync(path.join(dir, `${elf}-${n}.png`), png(px));
    console.log(`${elf} ${n}: ${crypto.createHash("sha256").update(px).digest("hex").slice(0, 16)} cores=${colors.size}`);
  }
  if (args.blocos && !fs.existsSync(store(elf))) console.log("blocos salvos:", await play.ev(`window.saveBlocks("${path.basename(store(elf))}")`));
  else if (args.blocos) console.log("blocos novos com cache:", await play.ev("M.takeNewBlocks().length"));
  await play.close();
}
process.exit(failed ? 1 : 0);
