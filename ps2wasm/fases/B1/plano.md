# B1: chamadas diretas ao C++ e acessos desalinhados embutidos

## Objetivo
300 figuras a 28 fps ou mais, com menos de 10 mil saídas do código gerado por quadro (base: 26,0 fps e 85.750 saídas).

## Abordagem

### 1. Chamadas sem JavaScript
Hoje `RegisterExternFunction` procura a função pelo nome em `Module`, que devolve um invólucro JavaScript, e o embrulha de novo com `convertJsFunctionToWasm`.

No Emscripten, o valor de um ponteiro de função é o índice dela na tabela wasm principal. [código] A mudança é importar `wasmTable` nos módulos gerados e usar o ponteiro como índice do `call_indirect`. Com isso somem a tabela paralela, a busca por nome e a lista de exports de cada programa. O registro passa a guardar só a assinatura.

Vantagem para as próximas fases: cada pthread tem a sua `wasmTable`, já com as funções C++ nos mesmos índices. Não é preciso registrar de novo em cada thread (B5), e um bloco pode chamar outro pela mesma tabela (B4).

### 2. `SDL`, `SDR`, `LDL`, `LDR` embutidos
Mesmo esquema de `LD` e `SD`: procurar a página em `m_pageLookup`; se existir, ler ou gravar a dupla palavra alinhada dentro do código gerado; senão, chamar o proxy atual.

A IR não tem OR de 64 bits. Como os bits combinados são disjuntos, `Add64` dá o mesmo resultado, sem operação nova nos cinco backends. As máscaras são calculadas com dois deslocamentos, para nunca deslocar 64 bits.

A mudança fica em `MA_MIPSIV.cpp`, então vale também para as builds nativas.

## Arquivos
- CodeGen: `src/Jitter_CodeGen_Wasm.cpp`, `include/Jitter_CodeGen_Wasm.h`, `src/MemoryFunction.cpp`, `src/WasmModuleBuilder.cpp` (limites da tabela importada), testes que registram funções.
- Play!: `Source/MA_MIPSIV.cpp`, `Source/ui_js/Ps2VmJs.cpp`, `Source/ui_js/CMakeLists.txt`, os equivalentes do PsfPlayer, e um teste novo em `tools/`.

## Riscos
- **Assinatura errada:** `call_indirect` passa a conferir o tipo real da função. Uma assinatura registrada errada, que o JavaScript tolerava, vira um trap. A suíte e o bench devem mostrar isso.
- **Deslocamento variável de 64 bits** no backend wasm pode não ter cobertura. O teste dos 8 alinhamentos cobre.
- **Ordem das gravações** em página não mapeada (registradores de hardware): mantém o proxy atual, sem mudança.

## Como medir
1. Suíte do CodeGen no Node.
2. Teste novo: 4 instruções × 8 alinhamentos × página mapeada e não mapeada, comparando com um modelo byte a byte escrito à parte.
3. Capturas em quadros fixos, `wasm-b0` contra `wasm-b1`, no `bench.elf` e nas amostras do ps2sdk. Antes, duas execuções da mesma build, para provar que a captura é determinística.
4. 7 rodadas alternadas `wasm-b0` / `wasm-b1`, limitador desligado.
5. Contagem de saídas por quadro.
