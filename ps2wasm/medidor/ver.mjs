import { openPlay, sleep } from "./chrome.mjs";
const args = Object.fromEntries(process.argv.slice(2).map((a) => a.replace(/^--/, "").split("=")));
const p = await Promise.race([openPlay({ build: args.build, elf: args.elf ?? "cube", unlimited: 1, capture: args.capture ?? "" }), sleep(45000)]);
if (!p) { console.log("openPlay nao voltou"); process.exit(1); }
await sleep(+(args.ms ?? 6000));
const read = (e) => Promise.race([p.ev(e), sleep(5000).then(() => "SEM RESPOSTA")]);
console.log("estado:", await read("window.state"));
console.log("fps:", await read("JSON.stringify(window.samples.map(s=>Math.round(s.fps)))"));
console.log(await read("window.logs.join('\\n').slice(0,3000)"));
process.exit(0);
