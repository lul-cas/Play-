import fs from "node:fs";
import path from "node:path";
import { root } from "./chrome.mjs";
const [port, wsPath] = fs.readFileSync(path.join(root, process.argv[2], "DevToolsActivePort"), "utf8").trim().split("\n");
const ws = new WebSocket(`ws://127.0.0.1:${port}${wsPath}`);
ws.onerror = () => { console.log("ja fechado"); process.exit(0); };
ws.onopen = () => ws.send(JSON.stringify({ id: 1, method: "Browser.close" }));
ws.onclose = () => { console.log("fechado"); process.exit(0); };
