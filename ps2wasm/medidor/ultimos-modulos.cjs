const fs = require("node:fs");
const Original = WebAssembly.Module;
let count = 0;
WebAssembly.Module = new Proxy(Original, { construct(t, args) { fs.writeFileSync(`${process.env.MODULOS}-${count++ % 4}.wasm`, new Uint8Array(args[0])); fs.writeFileSync(`${process.env.MODULOS}-ultimo`, String((count - 1) % 4)); return new t(...args); } });
