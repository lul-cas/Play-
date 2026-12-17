import fs from "node:fs";
const [src, dst, ...ids] = process.argv.slice(2);
const s = new Set(ids.map(Number));
fs.writeFileSync(dst, fs.readFileSync(src, "utf8").trim().split("\n").filter((l) => s.has(+l.match(/"index":(\d+)/)[1])).join("\n") + "\n");
