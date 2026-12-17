import { openPlay, sleep } from "./chrome.mjs";
const [build, elf, from, to, wait] = process.argv.slice(2);
const list = []; for (let i = +from; i <= +to; i++) list.push(i);
const play = await openPlay({ build, elf, unlimited: 1, capture: list.join(",") });
await sleep(+wait * 1000);
const r = [];
for (const n of list) { const d = await play.ev(`(()=>{const p=M.getCapture(${n}); if(!p) return null; const s=new Set(); for(let i=0;i<p.length;i+=64) s.add(p[i]*65536+p[i+1]*256+p[i+2]); return s.size})()`); r.push(`${n}:${d}`); }
console.log(elf, r.join(" "), "frames", await play.ev("window.samples.map(s=>Math.round(s.fps)).join(',')"));
await play.close(); process.exit(0);
