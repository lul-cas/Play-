# B2: teste diferencial, nativo contra wasm

## Objetivo
10 mil blocos de EE e 10 mil de VU sem diferença não explicada entre a build nativa (x86-64) e a build wasm.

## O que já se sabe
- A emulação de EE, VU0, VU1 e IOP roda numa thread só e avança por ciclos contados, não por relógio. [código, `PS2VM.cpp`, `EmuThread`, `UpdateEe`, `UpdateIop`] A sequência de blocos deve ser a mesma nas duas builds. A confirmar com duas execuções da mesma build.
- A build nativa trunca os resultados de ponto flutuante e zera denormais (`PS2VM.cpp:900-901`). O wasm só arredonda ao mais próximo e mantém denormais. [código, `Jitter_CodeGen_Wasm_Fpu.cpp:234`: "Not supported"] Comparar direto acusaria diferença em quase toda conta de ponto flutuante.

## Abordagem

### 1. Rastro em passo travado
Depois de cada bloco, gravar `{processador, endereço, hash do estado}`. O estado é a estrutura `MIPSSTATE` inteira, que não tem ponteiros e por isso tem o mesmo formato em 32 e 64 bits. Dois rastros iguais provam que cada bloco produziu os mesmos registradores. No primeiro registro diferente, uma segunda execução grava o estado completo antes e depois do bloco.

O gancho fica em `CBasicBlock::Execute`, atrás de uma opção de compilação desligada por padrão. Na build nativa, a opção também desliga a ligação direta entre blocos, que pularia o gancho.

### 2. Dois modos na build nativa
| Modo | Arredondamento | Denormais | Para quê |
|---|---|---|---|
| `wasm` | ao mais próximo | mantidos | mesmo ambiente do wasm: qualquer diferença é erro de código gerado, ou regra de NaN a explicar |
| `ps2` | truncado | zerados | o padrão do Play! nativo: mede quanto o wasm se afasta dele |

### 3. Blocos aleatórios
Os programas de teste usam poucas instruções diferentes. Um gerador com semente fixa monta blocos de EE (inteiros, MMI, FPU) e de VU (pares de instruções), com registradores aleatórios que incluem valores especiais de ponto flutuante. As duas builds geram os mesmos blocos e gravam o hash de cada um. É isso que cobre 10 mil blocos **distintos**; os programas cobrem blocos **executados**.

### 4. Onde a build wasm roda
Em Node, com o GS nulo, a partir do mesmo código-fonte e com o mesmo motor V8 do Chrome. Evita depender do navegador para gravar arquivos grandes.

## Arquivos
- `Source/BasicBlock.cpp`: gancho e desligamento da ligação entre blocos, sob `BLOCK_TRACE`.
- `Source/BlockTrace.{h,cpp}`: gravação dos registros.
- `tools/BlockTrace/`: programa de linha de comando (`elf` e `aleatorio`), nativo e Node.
- `medidor/comparar-rastros.mjs`: compara dois rastros e mostra a primeira diferença, com os campos do estado.

## Riscos
- **Ordem entre threads:** a thread do GS pode influenciar o que o EE lê. Checagem: duas execuções nativas têm de dar o mesmo rastro.
- **Código automodificável:** a nativa detecta por proteção de página e a web não. Só deve aparecer na B3.
- **NaN:** x86 e wasm escolhem bits diferentes para NaN. Se aparecer, registrar como explicado só depois de ver o caso.

## Como medir
1. Nativa contra nativa: mesmo rastro.
2. Nativa modo `wasm` contra wasm: `bench.elf`, `cube`, `vu1`, `teapot`.
3. Blocos aleatórios: 10 mil de EE e 10 mil de VU.
4. Plantar um erro no backend wasm e ver o teste acusar.
5. Teapot: usar o rastro para achar por que trava.

## Portão depois da B2
Divergências que já existirem na build original são registradas, e as que forem bugs são corrigidas antes da B3.
