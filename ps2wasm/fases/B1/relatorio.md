# B1: chamadas diretas ao C++ e acessos desalinhados embutidos

## Resultado
| Critério | Meta | Obtido |
|---|---|---|
| 300 figuras | 28 fps ou mais | **29,0 fps** (27,9 a 34,5) [medido] |
| Saídas por quadro, 300 figuras | menos de 10 mil | **9.647** (antes 85.750) [medido] |

Fase aprovada, com margem pequena nos dois critérios.

## O que mudou
- **CodeGen, `e9f8e4a`:** os módulos gerados importam a tabela wasm principal e usam o ponteiro da função como índice do `call_indirect`. Saíram a busca por nome, o invólucro JavaScript e a lista de exports de cada programa. [código]
- **Play!, `3f79bb4b`:** o registro das funções guarda só ponteiro e assinatura, e foi para `Source/ui_js/WasmFunctions.cpp`, para os testes usarem o mesmo.
- **Play!, `fb34fc90`:** `LDL`, `LDR`, `SDL` e `SDR` usam a tabela de páginas dentro do código gerado, como `LD` e `SD`. Página não mapeada continua chamando a função C++. Vale também para as builds nativas.
- **Play!, `13f66dcd`:** `VuTest` roda em wasm. Antes, uma falha gravava no endereço 0, que no wasm é memória válida, então nada era acusado.
- **CodeGen, `6da13bc`:** o backend x86-64 passou a aceitar deslocamentos de 64 bits sobre valores temporários, ver "Erro encontrado depois".

Nenhum código foi copiado de outro projeto. A ideia de usar a tabela principal está no próprio TODO do Play! (`Jitter_CodeGen_Wasm.cpp:189` da versão original).

## Antes e depois
7 rodadas alternadas, limitador desligado, Chrome 159 sem janela, Ryzen 5 5600, RTX 3060. Mediana (mínimo a máximo). [medido]

| Figuras | `b0` | `b1` | Ganho |
|---|---|---|---|
| 1 | 688,6 (680,8 a 708,7) | 695,7 (675,5 a 713,1) | +1,0% |
| 100 | 58,3 (57,1 a 67,4) | 64,5 (58,8 a 73,2) | +10,8% |
| 200 | 34,5 (33,1 a 43,2) | 37,0 (35,9 a 48,4) | +7,4% |
| 300 | 26,5 (25,8 a 31,7) | 29,0 (27,9 a 34,5) | +9,2% |

**A linha de 1 figura vem de outra medição.** Nas 7 rodadas ela apareceu com queda de 10,8%. A fase dura cerca de 450 ms e o medidor lia a saída a cada 50 ms, então só conseguia ver 667 ou 750 fps. Passei a leitura para 4 ms e repeti essa fase com 15 pares.

**A máquina teve dois ritmos durante as 7 rodadas.** Parte das execuções saiu cerca de 20% mais rápida nas duas builds. [medido] A causa não foi verificada. Por isso conferi também o ganho par a par em 300 figuras: mediana de 9,1%, com 6 dos 7 pares entre 5,1% e 12,6%. O outro par deu 26% porque juntou uma execução de cada ritmo. Só no ritmo lento, a `b1` fica entre 27,9 e 29,0 fps.

### Saídas do código gerado por quadro [medido]
| Figuras | Total | Principais |
|---|---|---|
| 1 | 78 | `SetWord` 41, `GetWord` 32 |
| 100 | 3.246 | `SetWord` 1.625, `GetWord` 1.616 |
| 200 | 6.446 | `SetWord` 3.225, `GetWord` 3.216 |
| 300 | 9.647 | `SetWord` 4.825, `GetWord` 4.817 |

As que restam são acessos de 32 bits que não passam pela tabela de páginas. Pela quantidade, parecem ser registradores de hardware. [inferência]

## Testes
| Teste | Resultado |
|---|---|
| Suíte do CodeGen no Node | passou; `MdCallTest` e `ExternJumpTest` pulados, sem suporte no backend wasm, como antes |
| `EeTest`, novo: 4 instruções, 8 alinhamentos, 5 deslocamentos, página mapeada e não mapeada, destino comum, igual à base e `$0` | passou no Node |
| `EeTest` na build nativa (MSVC, x86-64) | passou, depois da correção abaixo |
| O `EeTest` acusa erro? | sim, nos 3 erros plantados |
| Capturas em quadros fixos, `b0` contra `b1` | 14 de 14 idênticas |
| `VuTest` no Node | para no `TriAceTest`, ver abaixo |

## Erro encontrado depois
**A versão original desta fase quebrava a build nativa x86-64.** O código novo de `LDL`, `LDR`, `SDL` e `SDR` encadeia deslocamentos de 64 bits, e o backend x86-64 só aceitava deslocamento de uma posição do contexto para outra. Os demais backends aceitavam. O erro só apareceu ao compilar o Play! nativo, na B2.

Corrigido no CodeGen, com um caso novo no `Shift64Test`, e incorporado ao branch `wasm-b1`. A correção não toca no código do backend wasm, então as medições e capturas desta página continuam valendo. [código]

## Riscos e pendências
- **`VuTest`, `TriAceTest`:** falha em wasm. O Play! já desliga a soma precisa no Emscripten (`VUShared.cpp`, commit `e0bfe022`, de 2021). Não vem desta fase. Tratado na B2. Ele é o último da lista, e os 20 anteriores passam.
- **PsfPlayer:** compila, mas não foi executado. Não verificado.
- **Assinatura errada agora é erro fatal:** o `call_indirect` confere o tipo da função. Nada apareceu na suíte, no bench nem nas amostras.

## Rascunho de PR (CodeGen)
**WASM: Call external functions through the main table**

Generated modules used a separate function table filled with JavaScript wrappers, so each call from generated code to C++ went through JavaScript.

In Emscripten, the value of a function pointer is its index in the main table. This change imports that table in generated modules and uses the pointer as the `call_indirect` index. It removes the lookup by name, the wrappers and the need to list every function in `EXPORTED_FUNCTIONS`.

`CWasmFunctionRegistry::RegisterFunction` no longer takes a function name, so callers need a small update.

Tested with CodeGenTestSuite on Node.

**x86-64: Allow 64-bit shifts on temporaries**

The x86-64 backend only matched 64-bit shifts between two context variables. Chaining two shifts creates a temporary, and code generation failed. All other backends accept this. Shift64Test now covers it.

## Rascunho de PR (Play!)
**Inline LDL, LDR, SDL and SDR on mapped pages**

These instructions always called a C++ helper. They now use the page lookup table, like LD and SD, and only call the helper for unmapped pages.

The new EeTest tool checks the four instructions on every alignment against a byte by byte model, on mapped and unmapped pages.

In a homebrew benchmark that draws 300 skinned figures in the browser, together with the CodeGen change, calls from generated code to C++ drop from 85,750 to 9,647 per frame, and the frame rate goes from 26.5 to 29.0 fps (median of 7 alternating runs).
