# B2: teste diferencial, nativa contra wasm

## Resultado
| Critério | Meta | Obtido |
|---|---|---|
| Blocos aleatórios de EE sem diferença não explicada | 10 mil | **10 mil, zero diferença** com valores finitos [medido] |
| Blocos aleatórios de VU sem diferença não explicada | 10 mil | **10 mil, zero diferença** com valores finitos [medido] |

Fase aprovada. Com NaN e infinito na entrada sobram 12 diferenças de EE e 81 de VU em 10 mil, todas com causa identificada (ver "O que ainda difere").

O teste achou **sete erros que já existiam no Play! original**. Cinco afetavam o navegador, e todos foram corrigidos.

## Como funciona
A ferramenta `tools/BlockTrace` grava, para cada bloco executado, o hash de todo o estado do processador antes e depois. O mesmo programa roda na build nativa (x86-64) e na wasm (Node), e os dois rastros são comparados registro a registro. Também gera blocos aleatórios a partir de uma semente. O gancho só é compilado com `BUILD_BLOCK_TRACE`.

A build nativa roda em dois modos: `ps2`, o padrão do Play! (trunca e zera denormais), e `wasm`, que usa o arredondamento do WebAssembly. A comparação usa o modo `wasm`, porque assim toda diferença é erro de código.

## Erros encontrados e corrigidos
| Erro | Afetava | Efeito |
|---|---|---|
| Valor de retorno não usado ficava na pilha do wasm | navegador | módulo inválido: o bloco não compila e a emulação para. Basta um `LWL` cujo resultado é sobrescrito em seguida |
| `TLBWI`, `TLBR`, exceções de TLB e `TEQ` chamavam funções não registradas | navegador | queda da emulação. Derrubou 33 dos 55 programas do `ps2autotests`, em geral ao encerrar |
| O salto para fora do bloco (`JumpTo`) voltava e seguia executando | navegador | depois de uma exceção de TLB, a instrução que falhou ainda era executada |
| Conversão de ponto flutuante para inteiro e `CLIP` com os maiores valores do PS2 | navegador e nativa | no PS2 não existe NaN. `7FFFFFFF` é um número grande e deve saturar. O wasm devolvia 0 |
| Conversão para inteiro com estouro positivo | nativa x86 | devolvia `80000000` em vez de `7FFFFFFF` |
| Instruções SSE do grupo `66 0F` com constante | nativa x86 sem AVX | endereço inválido. Nenhum código anterior usava essa forma |
| Soma precisa (`FpAddTruncate`) não registrada | navegador | queda nos blocos em que o `GameConfig.xml` pede essa soma em `ADD.S` e `SUB.S` [código; não reproduzido] |

Os valores certos vêm do `ps2autotests`, um conjunto público de testes homebrew (licença ISC) com resultados gravados em um PS2 real. [fonte: github.com/unknownbrackets/ps2autotests] Para `FTOI` da VU não há gravação de hardware; usei o mesmo comportamento da FPU do EE. [inferência]

## Testes
| Teste | Resultado |
|---|---|
| Nativa contra nativa, `bench.elf`, 3 milhões de blocos | iguais: a execução é determinística [medido] |
| Nativa contra wasm, `bench.elf`, 20 milhões de blocos (antes das correções de conversão) | zero diferença [medido] |
| Nativa contra wasm, `bench`, `cube`, `vu1`, 3 milhões cada, build final | zero diferença [medido] |
| 55 programas do `ps2autotests`, 22,8 milhões de blocos | 54 sem diferença. No outro, só o sinal do zero em `MAX.S` e `MIN.S` [medido] |
| Suíte do CodeGen: Node, x86-64 com AVX e com SSE | passou |
| `EeTest` (novos: `FloatToInt`, `Tlb`) e `VuTest` (novo: `LargeValues`), nas duas builds | passaram |
| Os testes novos falham sem a correção? | sim, conferido para cada um |
| Blocos aleatórios com o código final da B3: 100 mil de VU (sementes 7 e 11) e 50 mil de EE (semente 7) | VU: zero diferença. EE: uma, no `MIN.S` entre `+0` e `-0`, já explicada abaixo [medido] |
| Capturas em quadros fixos, `b1` contra `b2` | 14 de 14 idênticas |

**O teste diferencial acusa erro de verdade?** Sim, mas só com os blocos aleatórios. Plantei um erro no backend wasm (`DSRA` sem estender o sinal). Os blocos aleatórios acusaram 476 de 10 mil. O `bench.elf` não acusou nada em 3 milhões de blocos, porque não usa essa instrução com valor negativo. [medido] Por isso as próximas fases precisam dos dois.

## Antes e depois
7 rodadas alternadas, limitador desligado, nas condições da B1. Mediana (mínimo a máximo). [medido]

| Figuras | `b1` | `b2` | Diferença |
|---|---|---|---|
| 1 | 708,5 (594,2 a 714,1) | 706,9 (669,5 a 723,2) | −0,2% |
| 100 | 71,2 (69,2 a 73,2) | 71,7 (69,6 a 73,0) | +0,7% |
| 200 | 48,3 (47,0 a 48,7) | 47,8 (44,2 a 48,3) | −1,0% |
| 300 | 34,4 (34,1 a 35,0) | 34,3 (31,9 a 34,5) | −0,4% |

## O que ainda difere
| Diferença | Quem está certo | Decisão |
|---|---|---|
| NaN com NaN: cada processador escolhe um dos dois operandos | ninguém: no PS2 seriam números comuns | manter. Corrigir exige limitar os operandos em toda conta da VU |
| `MAX.S` e `MIN.S` com `+0` e `-0` | o wasm, conforme o hardware | erro só da nativa; não corrigido |
| Arredondamento: o wasm arredonda ao mais próximo, o PS2 trunca | a nativa | limite do WebAssembly, ver abaixo |

### Quanto custa o arredondamento
- O `bench.elf` diverge do modo padrão da nativa a partir do bloco 56.986. Daí em diante a diferença se acumula. [medido]
- Nos blocos aleatórios com valores comuns, 37% dos de EE e 89% dos de VU terminam com algum bit diferente. [medido]
- Contra o hardware, porém, o wasm erra quase o mesmo que a nativa: 1.585 linhas contra 1.554 no `ps2autotests`. [medido]
- Jogos que dependem do último bit podem falhar só no navegador. O `TriAceTest` é esse caso: reproduz uma conta de jogos da Tri-Ace e falha em wasm mesmo com a soma precisa ligada. Está pulado no Emscripten. Nenhum jogo foi testado.

## Riscos e pendências
- **`teapot.elf` trava igual na build nativa.** O EE fica em `001012B8` esperando o bit `FINISH` do GS. Não vem do wasm nem do JIT. A causa não foi investigada.
- **Código automodificável** não é detectado no navegador nesta fase. Resolvido na B3.
- **O encadeamento de blocos fica fora deste teste.** O gancho de rastreio desliga a ligação entre blocos, nas duas builds. [código, `BasicBlock.cpp:427`]
- **PsfPlayer** compila, mas não foi executado.
- A build nativa usa um projeto CMake próprio (`nativo/`), só com o núcleo e os testes. O do Play! puxa o renderizador Direct3D 9, que exige o SDK do Vulkan.

## Rascunho de PR (CodeGen)
**WASM: Fix unused call results, external jumps and unknown functions**

- When the optimizer removed the statement that reads a call's return value, the value stayed on the stack and the module failed to validate. The value is now dropped.
- An external jump was emitted as a plain call, so the block kept running after it. It now returns.
- Calling a function that was never registered read its index from address 0 and trapped at run time. Compiling the block now throws.

**x86: Saturate float to integer conversions**

CVTTPS2DQ returns 0x80000000 on positive overflow. The AArch64 and WebAssembly backends return 0x7FFFFFFF, and so does the PS2. This also fixes literal operands in SSE instructions of the 66 0F group, which were never patched.

## Rascunho de PR (Play!)
**Handle largest PS2 values in conversions and CLIP**

The PS2 has no NaN or infinity, but the host treats those bit patterns as such. CVT.W.S, TRUNC.W.S, FTOI and CLIP now clamp their operands first. Expected values come from the hardware results in ps2autotests.

**ui_js: Register TLB and trap handlers**

TLBWI, TLBR, TLB exceptions and traps called functions that were never registered. In the browser build, 33 of the 55 ps2autotests programs crashed, usually on exit. All of them now run to the end.

**Add BlockTrace tool**

BlockTrace records a hash of the CPU state before and after each block, so that two builds can be compared block by block. It traces an ELF file or random EE and VU blocks made from a seed.
