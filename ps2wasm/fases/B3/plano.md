# B3: código automodificável no EE, no navegador

## Objetivo
Um ELF que reescreve o próprio código roda certo na web, com perda menor que 3% em cada fase do `bench.elf`.

## Situação atual
- **Nativa:** o executor do EE protege contra escrita as páginas com código compilado. Uma escrita gera uma falha de acesso, que apaga os blocos da página e libera a escrita. [código, `EeExecutor.cpp`, `BlockFactory` e `HandleAccessFault`] Páginas abaixo de `0x100000` (núcleo) ficam de fora de propósito.
- **Web:** `SetMemoryProtected` não faz nada no Emscripten. Um bloco compilado vale para sempre, mesmo que a memória mude. [código]
- **`FlushCache`:** a chamada de sistema existe e não faz nada. A instrução `CACHE` também não. [código, `PS2OS.cpp:2887`, `MA_MIPSIV.cpp:706`]
- **Quem escreve na RAM do EE:**
  1. código gerado, direto pela tabela de páginas (`m_pageLookup`);
  2. funções C++ chamadas pelo código gerado (`MemoryUtils_Set*`, `S*L`, `S*R`);
  3. C++ por fora do EE: DMA do scratchpad, SIF, leitura de disco, `fileio`, carga de ELF, IPU. São pelo menos 10 pontos em 8 arquivos.

## Abordagens, na ordem em que vou testar

### A. Contador de gerações por página (a pedida)
Cada escrita do código gerado soma 1 no contador da página. O bloco guarda o valor visto ao compilar, e o despacho compara antes de executar.
- A favor: simples e sem caso especial.
- Contra: custo em toda escrita e em todo despacho. Na B4, cada salto entre blocos encadeados também teria de conferir o contador.

### B. Tabela de páginas separada para escrita
Uma segunda tabela, só para escritas, em que as páginas com código ficam vazias. A escrita cai então no caminho que já existe para página não mapeada, que chama o C++. Ele grava, apaga os blocos da página e devolve a página à tabela. É a proteção de página da nativa, feita em software.
- A favor: custo zero na escrita comum e no despacho, e não atrapalha o encadeamento da B4.
- Contra: página que mistura código e dados alterna entre protegida e liberada, como já acontece na nativa.

Implemento A, meço, implemento B, meço, e fico com a melhor. Se a diferença entre elas ficar dentro do ruído, fico com a A, que foi a pedida, a menos que ela atrapalhe a B4.

### Escritas do C++ (tipo 3), nas duas
No PS2 real, um programa que grava código precisa chamar `FlushCache` para invalidar o cache de instruções antes de executar. [inferência, pelo funcionamento do cache; a confirmar na documentação do ps2sdk] Então, nessa chamada, comparo as páginas que têm código com o conteúdo visto ao compilar e apago as que mudaram. É um ponto só, em vez de 10.

## ELF de teste
Em `tools/EeTest` ou como amostra ps2sdk, com resultado impresso e comparado:
1. função reescrita por `SW`, com `FlushCache`;
2. o mesmo, sem `FlushCache`;
3. reescrita pelo espelho sem cache (`0x20000000`);
4. reescrita por `SQ`, `SDL`/`SDR` e `SB`;
5. reescrita por DMA do scratchpad, com `FlushCache`;
6. mil reescritas seguidas da mesma função, somando os resultados;
7. função que altera outra na mesma página enquanto executa.

Referência: o mesmo ELF na build nativa.

## Arquivos
`Source/MIPS.{h,cpp}`, `Source/MIPSInstructionFactory.*`, `Source/MA_MIPSIV*`, `Source/COP_FPU.cpp`, `Source/ee/MA_EE.cpp`, `Source/ee/COP_VU.cpp` (escritas), `Source/MemoryUtils.cpp`, `Source/GenericMipsExecutor.h`, `Source/ee/EeExecutor.*`, `Source/ee/PS2OS.cpp`.

## Riscos
- **Esquecer uma instrução de escrita.** Checagem: buscar todos os usos da tabela de páginas e cobrir cada tipo no ELF.
- **Apagar o bloco que está em execução.** A nativa já trata isso (`executing = true`); usar o mesmo caminho.
- **Mudar a build nativa sem querer.** O mecanismo novo só vale onde não há proteção de página.

## Como medir
7 rodadas alternadas `b2` / `b3`, capturas, `EeTest`, rastros da B2 sem diferença nova, e o ELF de teste nas duas builds.
