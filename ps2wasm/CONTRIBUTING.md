# Contributing

Issues and pull requests are welcome in English or Portuguese.

## Where to send changes

| Change | Repository | Branch |
|---|---|---|
| Emulator, page, tools, docs | [Play-](https://github.com/lul-cas/Play-) | `ps2wasm` |
| Code generator | [Play--CodeGen](https://github.com/lul-cas/Play--CodeGen) | `ps2wasm` |
| Build options of the bundled libraries | [Play-Dependencies](https://github.com/lul-cas/Play-Dependencies) | `ps2wasm` |

`master` mirrors the original project. A change in CodeGen or Dependencies only reaches the build after the submodule pointer in this repository is updated.

Bugs that also happen in the original Play! are better reported [there](https://github.com/jpd002/Play-).

## Tests

Follow the steps under Building in the [README](README.md#building) first, including `compilar-web.sh`.

```
bash testar.sh so-web
bash testar.sh
```

The first command builds and runs the WebAssembly suites. The second also runs the native suites, and needs Visual Studio with the C++ workload.

The tools in `medidor/` open Chrome from its default Windows path. Set `NAVEGADOR` to the path of another Chromium browser to use that one.

In a bug report, include the browser and its version, the GPU, the game's serial number and the messages in the browser console.

## What can't be accepted

- Games, BIOS files, or anything derived from them: saved states, block caches, memory dumps, screenshots, download links.
- Code copied from GPL projects such as PCSX2, TabStationToo or flycast-wasm. This project is BSD, and that code can't be relicensed.

By contributing, you agree to license your work under the [BSD 2-Clause License](LICENSE).
