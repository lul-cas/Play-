# PS2WASM

[Português](README.pt-BR.md)

A PlayStation 2 emulator that runs in the browser. It is a fork of [Play!](https://github.com/jpd002/Play-) with a reworked WebAssembly code generator. Development has targeted one game, Need for Speed: Most Wanted. Other commercial games are untested.

On a Ryzen 5 5600 with an RTX 3060, four saved races ran at 29.0 to 29.8 fps with the 30 fps lock on. Those runs used a prebuilt block cache, which this fork can't include (see [Block cache](#block-cache)).

## Run

You need Node.js 20.11 or newer and a desktop Chromium browser. Chrome and Brave on Windows are the only ones tested. Run the commands on this page from the `ps2wasm/` folder.

```
node mvp/servidor.mjs
```

Open http://localhost:8080 and choose your disc image (ISO, CSO, CHD or ISZ). The file is read from your disk and never leaves your computer. The page is in Portuguese and lists the keyboard and gamepad controls.

The picture is 16:9. Most Wanted starts with its own widescreen mode turned on. Games without such a mode show a stretched 4:3 picture.

There are no games, no BIOS and no files derived from them here. You don't need a BIOS, because Play! emulates it. Use a disc image of a game you own.

## Known limits

- Without the block cache, the game stutters in new areas while code is being generated.
- The memory card is lost when the page reloads. Saved states are kept.
- Firefox, Safari and phones are untested.

## Layout

| Where | What |
|---|---|
| `mvp/` | page, server and the published build |
| `medidor/` | measuring, testing and screenshot tools |
| `nativo/` | CMake project for the native build used in tests |
| `fases/`, `PROGRESSO.md`, `relatorio_ps2_wasm.md` | plans, results and project status, in Portuguese |
| `../Source/`, `../tools/` | the emulator, with the changes of this fork |
| `../deps/CodeGen`, `../deps/Dependencies` | submodules that point to the `codegen` and `dependencies` branches of this repository |

## Building

The scripts run on Windows with Git Bash. Clone the fork with its submodules:

```
git -c core.longpaths=true clone --recurse-submodules -b ps2wasm https://github.com/lul-cas/Play-.git
cd Play-/ps2wasm
```

Install Emscripten 4.0.1, CMake and Ninja inside the folder. Git ignores both directories:

```
git clone https://github.com/emscripten-core/emsdk.git
./emsdk/emsdk install 4.0.1
./emsdk/emsdk activate 4.0.1
python -m venv tools/venv
tools/venv/Scripts/pip install cmake ninja
```

Build:

```
bash compilar-web.sh my-build
```

The result goes to `builds/my-build`. To use it, copy `Play.js` and `Play.wasm` to `mvp/`.

[CONTRIBUTING.md](CONTRIBUTING.md) explains how to run the tests.

## Block cache

`mvp/blocos.bin` holds code generated ahead of time for one game. It is derived from the game, so it isn't distributed. It only works with the exact `Play.wasm` that produced it.

`medidor/vazao.mjs` and `medidor/varrer-codigo.mjs` generate it for Most Wanted. They need your disc image at `jogo/nfsmw.iso` and your own saved states in the same folder: `pista-a.zip`, `pista-c.zip`, `pista-d.zip`, `corrida.zip` and `menu.zip`.

## License

[BSD 2-Clause](LICENSE), the same license as Play!. The published build includes other components, listed with their licenses in [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt).

Play! was created by Jean-Philip Desjardins and its contributors. This project is not affiliated with Play!, Sony or Electronic Arts. PlayStation and Need for Speed are trademarks of their owners.
