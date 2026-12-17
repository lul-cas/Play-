import fs from "node:fs";
import path from "node:path";
import zlib from "node:zlib";
const [file, dir] = process.argv.slice(2);
const b = fs.readFileSync(file);
let end = b.length - 22;
while (b.readUInt32LE(end) !== 0x06054b50) end--;
let at = b.readUInt32LE(end + 16);
for (let i = 0; i < b.readUInt16LE(end + 10); i++) {
  const method = b.readUInt16LE(at + 10), size = b.readUInt32LE(at + 20), nameSize = b.readUInt16LE(at + 28);
  const name = b.toString("latin1", at + 46, at + 46 + nameSize), header = b.readUInt32LE(at + 42);
  const start = header + 30 + b.readUInt16LE(header + 26) + b.readUInt16LE(header + 28);
  const raw = b.subarray(start, start + size);
  const data = method === 0 ? raw : method === 93 ? zlib.zstdDecompressSync(raw) : zlib.inflateRawSync(raw);
  const out = path.join(dir, name);
  fs.mkdirSync(path.dirname(out), { recursive: true });
  fs.writeFileSync(out, data);
  at += 46 + nameSize + b.readUInt16LE(at + 30) + b.readUInt16LE(at + 32);
}
