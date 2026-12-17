# B3: código que se reescreve, no EE, no navegador

## Resultado
| Critério | Resultado |
|---|---|
| O ELF de teste roda certo | **24 de 24** na web, contra 0 de 24 antes. A nativa já fazia 24 de 24 [medido] |
| Perda menor que 3% no `bench.elf` | a pior fase varia −0,4%, com 1 figura em −0,2% [medido] |

O defeito não era teórico: era ele que congelava o Need for Speed: Most Wanted.

## O congelamento do jogo
A imagem e o relógio da corrida paravam, com o emulador ainda a 60 fps. Salvei o estado da máquina parada e li a memória. [medido]

- A thread de som do jogo (id 8) estava com o contador de programa em `00004010`, dentro das tabelas do BIOS.
- Ela chegou lá chamando o endereço 0: em `00458F88` há um `jalr a1`, com `a1 = 0`, lido da posição 2 de uma tabela em que só a posição 0 está preenchida.
- Quem a chamou foi código que o próprio jogo gera na memória alta. O endereço de retorno na pilha era `01A5CB50`, mas nesse lugar a memória já guardava dados (`FFFFFFFF`), e não uma chamada.

Ou seja: o jogo apagou aquele código e gravou outra coisa, e o emulador continuou executando o bloco antigo. Na build nativa a proteção de página acusa a escrita. Na web ela não existe, e `SetMemoryProtected` não fazia nada. [código]

## O que mudou
**Tabela de páginas só para escrita** (abordagem B do plano).
- As escritas do código gerado usam uma segunda tabela, em que as páginas com código compilado ficam vazias.
- Página vazia cai no caminho lento que já existia. Ele apaga os blocos da página, devolve a página à tabela e grava.
- Os quatro espelhos da RAM (`00000000`, `20000000`, `30000000`, `80000000`) são protegidos juntos.
- Nas outras plataformas as duas tabelas são a mesma, e o código gerado não muda.

**`FlushCache` confere as páginas com código.** Escritas feitas pelo C++ (DMA, disco, SIF) não passam pela tabela. Quando o jogo invalida o cache de instruções (operações 2 e 3), o hash de cada página protegida é comparado com o de quando ela foi compilada. Nas operações 0 e 1, que são só do cache de dados, nada é feito.

**`LQC2` e `SQC2` no caminho lento.** Abortavam no wasm, que não passa 128 bits em chamadas. Agora acessam palavra por palavra, como `LQ` e `SQ` já faziam. As quatro passaram a ignorar os 4 bits baixos do endereço, como no caminho rápido.

### Por que não o contador de gerações previsto
O plano previa medir as duas abordagens. Implementei só a tabela de escrita, porque ela cumpriu o critério e o contador tem custo por construção: soma em toda escrita e comparação em todo salto entre blocos ligados, que hoje é uma instrução só. [inferência; o contador não foi medido]

A detecção é por página de 4 KB, como previsto, e é a mesma técnica da nativa, feita em software.

## Antes e depois
7 rodadas alternadas, limitador desligado. Na fase de 1 figura, que dura menos de meio segundo, as 7 rodadas deram −2,9% com as faixas sobrepostas, então a repeti com 15 pares. Mediana (mínimo a máximo). [medido]

| Figuras | `mvp10` | `b3b` | Diferença |
|---|---|---|---|
| 1 (15 pares) | 816,7 (805,8 a 845,7) | 814,8 (795,0 a 851,0) | −0,2% |
| 100 | 80,7 (78,5 a 82,0) | 81,1 (80,1 a 83,2) | +0,4% |
| 200 | 54,8 (52,6 a 55,8) | 56,1 (54,6 a 58,2) | +2,3% |
| 300 | 39,9 (38,5 a 41,1) | 39,7 (38,6 a 40,3) | −0,4% |

Na corrida do Most Wanted, com o EE a 1/4:

| Build | fps |
|---|---|
| `mvp10`, sem a correção | 52,0 (50,7 a 54,5, n=3) |
| primeira versão, com hash em todo `FlushCache` | 50,5 (49,0 a 50,5, n=3) |
| versão final | 50,6 (48,6 a 51,5, n=3) |

O perfil da primeira versão mostrou 2,2% do tempo no hash. O jogo chama `FlushCache(0)` antes de cada DMA. Com a conferência só nas operações 2 e 3, o hash sumiu do perfil. [medido]

## Testes
| Teste | Resultado |
|---|---|
| `smc.elf`: 10 tipos de escrita, com e sem `FlushCache`, DMA do scratchpad, mil reescritas, escrita na própria página, dado ao lado do código | 24 de 24 nas duas builds [medido] |
| O mesmo teste na build web anterior | 0 de 24: o teste acusa o defeito [medido] |
| Caça ao congelamento: 8 corridas de 150 s com direção simulada | nenhum congelamento. A `mvp10` congelou aos 98 s da primeira [medido] |
| Direção simulada por 15 minutos, passando do fim de uma corrida para a seguinte, onde o jogo também parava | sem congelar; mediana de 60 fps na segunda metade [medido] |
| Suíte do CodeGen, `EeTest` e `VuTest`, nativa e web | passaram |
| Teste diferencial, 3 milhões de registros em `bench`, `cube` e `vu1` | zero diferença [medido] |
| Teste diferencial em `smc.elf`, 356.642 registros | zero diferença [medido] |
| Capturas em quadros fixos | 14 de 14 idênticas às da B2 |

## Riscos
- **Escrita do C++ sem `FlushCache` depois.** Um jogo que carregue código do disco e o execute sem invalidar o cache seguiria com o bloco antigo. No console isso também é erro do jogo. [inferência]
- **Memória abaixo de `0x100000`** não é protegida, como na nativa.
- **O bloco em execução não é apagado** quando ele mesmo escreve na própria página, como na nativa. Se for reescrito sem que outro bloco da página seja compilado antes, a mudança passa despercebida. [código]
- **Página que mistura código e dado** alterna entre protegida e livre. O bloco volta do cache por conteúdo, sem recompilar o wasm. [código]

## Rascunho de PR (Play!)
**ee: Detect code changes on the web without page protection**

WebAssembly has no page protection, so writes to pages that hold compiled code went unnoticed and stale blocks kept running. Need for Speed: Most Wanted generates code for its sound engine at run time, and it froze after a few minutes.

- Stores now read their own page table. Pages that hold code have no entry there, so the store takes the existing slow path, which clears the blocks of the page before writing. On platforms with page protection both tables are the same one, and the generated code doesn't change.
- `FlushCache` compares the protected pages with the contents seen at compile time when the instruction cache is invalidated. This catches writes made by DMA and other C++ code.
- The slow path of `LQC2` and `SQC2` trapped on targets without 128-bit call operands. It now accesses the quadword one word at a time, like `LQ` and `SQ`.

Tested with a homebrew program that rewrites its own code with every store instruction, with and without `FlushCache`. The web build went from 0 to 24 passing checks, the same as the native build.
