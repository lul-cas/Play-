# B4: plano (blocos que não se perdem)

A B4 original (módulos com vários blocos e encadeamento) entrou no MVP. O que sobrou, medido no NFS Most Wanted, foi outra coisa: o custo de **compilar** os blocos na hora em que aparecem. Esta parte trata disso.

## Parte 1: parar de jogar blocos fora (feita, branch `wasm-b4`)

O jogo escreve dados em páginas de 4 KB que também têm código. Cada escrita derrubava todos os blocos da página, que eram compilados de novo logo depois. A correção só derruba blocos quando a escrita atinge palavras que fazem parte de algum bloco.

Risco registrado: o hash da página é tirado quando ela é protegida pela primeira vez. Uma DMA que restaure exatamente esse conteúdo depois de uma mudança feita pela CPU pode passar despercebida.

## Parte 2: guardar os blocos prontos entre sessões (branch `wasm-cache`)

**Problema [medido]:** nos primeiros 45 s de uma cena em 1/3, o jogo roda a 66% da velocidade, com paradas de até 0,8 s. Em regime roda a 100%.

**Abordagem:**
- O código gerado não contém endereços do heap [código]: só desvios relativos ao contexto, constantes e índices de funções do `Play.wasm`. Logo, ele vale para qualquer sessão com o mesmo `Play.wasm`.
- `CBlockCache` guarda, por domínio (EE, VU0, VU1), uma sequência de registros `{domínio, hash do conteúdo, tamanho, posições das ligações, módulo}`, na ordem em que os blocos apareceram.
- Ao faltar um bloco, se ele está guardado, o grupo inteiro de 64 registros vizinhos vira um módulo só. Os vizinhos costumam ser usados em seguida, então a próxima falta já encontra a função pronta.
- Um mesmo conteúdo usado em vários endereços gera um registro curto por cópia, para que todas as cópias venham prontas no grupo.
- Blocos com exceções da configuração do jogo (arredondamento, laço ocioso, sem limite de valores) ficam de fora.
- A página recolhe os registros novos de tempos em tempos e os guarda no IndexedDB, num banco por jogo e por `Play.wasm`. Nada sai do computador.

**Arquivos:** `Source/BlockCache.{h,cpp}` (novos), `BasicBlock`, `EeExecutor`, `VuExecutor`, `VuBasicBlock`, `ui_js/Main.cpp`, `deps/CodeGen/MemoryFunction`.

**Riscos:**
- registros de outra compilação do `Play.wasm`: o nome do banco leva o SHA-256 do arquivo;
- a função só existe na tabela da thread que a criou: cada domínio é usado por uma thread só, e a reserva de funções prontas é por thread;
- crescimento sem fim: um registro só entra quando a sessão precisou de mais cópias do que as guardadas.

**Medição:** `regime.mjs` com e sem o cache, na mesma cena; mesmas capturas; comparação dos módulos gerados em duas sessões diferentes, para confirmar que o mesmo conteúdo gera os mesmos bytes.
