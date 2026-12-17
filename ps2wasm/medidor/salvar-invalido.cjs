const fs = require("node:fs");
const Original = WebAssembly.Module;
WebAssembly.Module = new Proxy(Original, { construct(t, args) { try { return new t(...args); } catch (e) { fs.writeFileSync(process.env.INVALIDO ?? "invalido.wasm", new Uint8Array(args[0])); throw e; } } });
