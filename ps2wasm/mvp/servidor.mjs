import http from "node:http";
import fs from "node:fs";
import path from "node:path";

const port = +(process.argv[2] ?? 8080);
const types = { ".html": "text/html; charset=utf-8", ".js": "text/javascript", ".wasm": "application/wasm", ".bin": "application/octet-stream" };
const files = { "/": "index.html", "/Play.js": "Play.js", "/Play.wasm": "Play.wasm", "/blocos.bin": "blocos.bin" };

http.createServer((req, res) => {
  const name = files[new URL(req.url, "http://x").pathname];
  const file = name && path.join(import.meta.dirname, name);
  if (!file || !fs.existsSync(file)) {
    res.statusCode = 404;
    return res.end();
  }
  res.setHeader("Cross-Origin-Opener-Policy", "same-origin");
  res.setHeader("Cross-Origin-Embedder-Policy", "require-corp");
  res.setHeader("Cache-Control", "no-cache");
  res.setHeader("Content-Type", types[path.extname(name)]);
  fs.createReadStream(file).pipe(res);
}).listen(port, "127.0.0.1", () => console.log(`http://localhost:${port}`));
