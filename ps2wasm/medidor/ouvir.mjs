import fs from "node:fs";
import path from "node:path";
for (const name of process.argv.slice(2)) {
  const b = fs.readFileSync(path.join(import.meta.dirname, "..", "out", `${name}.wav`));
  const rate = b.readUInt32LE(24);
  const s = new Int16Array(b.buffer, b.byteOffset + 44, (b.length - 44) >> 1);
  const frames = s.length >> 1;
  const at = (i) => (s[2 * i] + s[2 * i + 1]) / 2;
  const loud = (from, to) => { let e = 0; for (let i = Math.max(0, from); i < Math.min(frames, to); i++) e += at(i) ** 2; return Math.sqrt(e / Math.max(1, to - from)); };
  const window = Math.round(rate * 0.02), minimum = Math.round(rate * 0.002);
  const perSecond = new Array(Math.ceil(frames / rate)).fill(0);
  let gaps = 0, silence = 0;
  for (let i = 0; i < frames;) {
    if (Math.abs(s[2 * i]) > 1 || Math.abs(s[2 * i + 1]) > 1) { i++; continue; }
    let j = i;
    while (j < frames && Math.abs(s[2 * j]) <= 1 && Math.abs(s[2 * j + 1]) <= 1) j++;
    if (j - i >= minimum && loud(i - window, i) > 100 && loud(j, j + window) > 100) { gaps++; silence += j - i; perSecond[Math.floor(i / rate)]++; }
    i = j;
  }
  console.log(`${name}: ${(frames / rate).toFixed(1)} s, nivel ${loud(0, frames).toFixed(0)}, falhas ${gaps}, silencio somado ${(1000 * silence / rate).toFixed(0)} ms, por segundo ${perSecond.join(" ")}`);
}
