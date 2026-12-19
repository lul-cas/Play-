# PS2WASM

[English](README.md)

Emulador de PlayStation 2 que roda no navegador. É um fork do [Play!](https://github.com/jpd002/Play-), com o gerador de código WebAssembly refeito. O desenvolvimento mirou um jogo só, o Need for Speed: Most Wanted. Outros jogos comerciais não foram testados.

Num Ryzen 5 5600 com RTX 3060, quatro corridas salvas rodaram entre 29,0 e 29,8 quadros por segundo, com a trava de 30 ligada. Essas medições usaram um cache de blocos já pronto, que este fork não pode incluir (veja [Cache de blocos](#cache-de-blocos)).

## Rodar

Precisa do Node.js 20.11 ou mais novo e de um navegador Chromium no computador. Só foi testado no Chrome e no Brave, no Windows. Rode os comandos desta página de dentro da pasta `ps2wasm/`.

```
node mvp/servidor.mjs
```

Abra http://localhost:8080 e escolha a imagem do seu jogo (ISO, CSO, CHD ou ISZ). O arquivo é lido do disco e não sai do computador. As teclas e os botões do controle estão na própria página.

A imagem sai em 16:9. No Most Wanted, o modo widescreen do próprio jogo já vem ligado. Em jogos sem esse modo, a imagem 4:3 aparece esticada.

Este repositório não tem jogos, BIOS nem arquivos derivados deles. A BIOS não é necessária, porque o Play! a emula. Use a imagem de um jogo que seja seu.

## Limites conhecidos

- Sem o cache de blocos, o jogo engasga em áreas novas enquanto o código é gerado.
- O cartão de memória se perde ao recarregar a página. Os estados salvos ficam.
- Firefox, Safari e celulares não foram testados.

## Organização

| Onde | O quê |
|---|---|
| `mvp/` | página, servidor e a build publicada |
| `medidor/` | medição, testes e captura de telas |
| `nativo/` | projeto CMake da build nativa usada nos testes |
| `fases/`, `PROGRESSO.md`, `relatorio_ps2_wasm.md` | planos, resultados e estado do projeto |
| `../Source/`, `../tools/` | o emulador, com as mudanças deste fork |
| `../deps/CodeGen`, `../deps/Dependencies` | submódulos que apontam para as branches `codegen` e `dependencies` deste repositório |

## Compilar

Os scripts rodam no Windows com Git Bash. Baixe o fork com os submódulos:

```
git -c core.longpaths=true clone --recurse-submodules -b ps2wasm https://github.com/lul-cas/Play-.git
cd Play-/ps2wasm
```

Instale o Emscripten 4.0.1, o CMake e o Ninja dentro da pasta. O Git ignora os dois diretórios:

```
git clone https://github.com/emscripten-core/emsdk.git
./emsdk/emsdk install 4.0.1
./emsdk/emsdk activate 4.0.1
python -m venv tools/venv
tools/venv/Scripts/pip install cmake ninja
```

Compile:

```
bash compilar-web.sh minha-build
```

O resultado fica em `builds/minha-build`. Para usar, copie `Play.js` e `Play.wasm` para `mvp/`.

O [CONTRIBUTING.md](CONTRIBUTING.md), em inglês, explica como rodar os testes.

## Cache de blocos

O `mvp/blocos.bin` guarda código gerado antes para um jogo. Ele deriva do jogo, por isso não é distribuído. Só funciona com o `Play.wasm` exato que o gerou.

Para o Most Wanted, ele é gerado por `medidor/vazao.mjs` e `medidor/varrer-codigo.mjs`, que precisam da imagem do seu jogo em `jogo/nfsmw.iso` e de estados salvos por você na mesma pasta: `pista-a.zip`, `pista-c.zip`, `pista-d.zip`, `corrida.zip` e `menu.zip`.

## Licença

[BSD de 2 cláusulas](LICENSE), a mesma do Play!. A build publicada inclui outros componentes, listados com as suas licenças em [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt).

O Play! foi criado por Jean-Philip Desjardins e seus colaboradores. Este projeto não tem ligação com o Play!, a Sony ou a Electronic Arts. PlayStation e Need for Speed são marcas dos seus donos.
