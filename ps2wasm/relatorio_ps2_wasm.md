# Emulador de PS2 no navegador com JIT para WebAssembly: viabilidade

Data: 16/12/2026.

Cada afirmação traz a sua origem:

- **[medido]**: rodei nesta máquina.
- **[código]**: li no código, com arquivo e linha.
- **[fonte]**: dito por um projeto ou site, não reproduzido por mim.
- **[inferência]**: conclusão minha a partir dos itens acima.
- **não verificado**: não confirmei.

## 1. Resumo executivo

**É viável no PC. No celular, não há evidência de que funcione bem hoje.**

1. **A abordagem do flycast-wasm serve para o PS2, e já foi aplicada.** O TabStationToo é o PCSX2 compilado para wasm. Ele tem JITs próprios para EE, IOP, VU0 e VU1 e um renderizador WebGPU. [código]
2. **O Play! já tem JIT para wasm nos quatro processadores.** Não falta um backend. Faltam as otimizações que tornaram o flycast-wasm rápido. [código]
3. **O Play! web roda a cena pesada de referência a 26 fps, contra 60 do alvo (43%).** A cena leve passa de 600 fps. Testei em um Ryzen 5 5600 com RTX 3060. [medido]
4. **O gargalo é uma única thread**, que executa EE, VIF, VU1 e GIF em sequência. A thread do GS fica metade do tempo parada. [medido]
5. **Uma mudança de uma linha já rendeu 7,7%** nessa cena: tirar o salto por JavaScript nas chamadas do código gerado. [medido]

### Qual caminho seguir

| Caminho | A favor | Contra | Quando escolher |
|---|---|---|---|
| **PCSX2, a partir do TabStationToo** (recomendado) | JITs e WebGPU prontos; o projeto relata jogos comerciais em velocidade cheia ou quase [fonte] | Exige BIOS do próprio console; GPL-3.0; celular "not there yet" [fonte] | O objetivo é jogar vários jogos |
| **Play!** | BIOS emulada; licença BSD; compila e roda hoje [medido] | 43% na cena pesada; limitações de precisão (seção 2.5) | Não usar BIOS é requisito |
| **Recompilação estática (ps2-web-recomp)** | GS em compute shaders; sem BIOS; GT4 a 50 fps e God of War II a 60 fps em GPU integrada [fonte] | Uma compilação por jogo; o resultado deriva do jogo e não pode ser publicado | O objetivo são poucos jogos escolhidos |

Recomendo o TabStationToo porque ele já contém quase tudo o que eu proporia construir sobre o Play!. Na mesma cena de 300 figuras, ele relata 160% da velocidade no Chrome [fonte], e o Play! fez 43% [medido]. **As máquinas são diferentes** (a dele é, salvo indicação, um Apple M1 Max), então a comparação só indica a direção. A fase 0 do roteiro resolve isso medindo os dois no mesmo PC.

Não rodei o TabStationToo, porque ele precisa de BIOS e a regra era não baixar nenhuma.

## 2. Estado atual do Play! web

Versão analisada: `c15873b5` (04/12/2026), CodeGen `a5009f7d`.

### 2.1 O que é JIT e o que é interpretado

Não encontrei interpretador de CPU em `Source`.

| Processador | Execução | Onde |
|---|---|---|
| EE | JIT | `Source/ee/Ee_SubSystem.cpp:76` |
| VU0 | JIT | `Source/ee/Ee_SubSystem.cpp:114` |
| VU1 | JIT | `Source/ee/Ee_SubSystem.cpp:136` |
| IOP | JIT | `Source/iop/Iop_SubSystem.cpp:53` e `:407` |
| GS | WebGL2, em thread própria | `Source/ui_js/GSH_OpenGLJs.cpp`, `Source/gs/GSHandler.cpp:107` |
| BIOS e módulos do IOP | HLE em C++ | `Source/ee/PS2OS.cpp`, `Source/iop/IopBios.cpp` |

### 2.2 Backend wasm do CodeGen

- **Backends existentes:** AArch32, AArch64, x86-32, x86-64 e Wasm. O Emscripten escolhe o último em `Jitter_CodeGenFactory.cpp:82`. [código]
- **Histórico:** começou em 26/07/2021 (`0fef35e`); a última mudança é de 25/03/2026 (`294c416`). A versão web é de 14/02/2022 (`76eb3ac6`). [código]
- **Cobertura:** 130 das 135 operações da representação intermediária, pela minha contagem por busca de texto. Faltam `OP_CMPSELECT_P1/P2`, `OP_EXTERNJMP_DYN`, `OP_GOTO` e `OP_PARAM_RET`. O backend se declara sem saltos externos e sem CMPSELECT. [código]
- **Testes:** a suíte do CodeGen passou no Node. Dois testes são pulados por falta de suporte: `MdCallTest` e `ExternJumpTest`. [medido]

O backend é funcional, mas pouco otimizado:

| Ponto | Situação | Onde |
|---|---|---|
| Módulos | Um módulo wasm por bloco básico, compilado de forma síncrona | `deps/CodeGen/src/MemoryFunction.cpp:48-75` |
| Ligação entre blocos | Desligada no Emscripten; todo bloco volta ao laço em C++ | `Source/BasicBlock.cpp:300,318,401,420` |
| Registradores | Nenhum registrador do PS2 fica em variável local do wasm entre instruções; tudo passa pela memória | `GetAvailableRegisterCount()` retorna 0 em `Jitter_CodeGen_Wasm.cpp` |
| Chamadas ao C++ | Passam por JavaScript (wasm → JS → wasm); há um TODO sobre isso | `Jitter_CodeGen_Wasm.cpp:189`, confirmado no `Play.js` gerado |
| Acesso à memória do EE | Já embutido no código gerado, por tabela de páginas | `Source/MIPSInstructionFactory.cpp` |

### 2.3 Threads, memória e renderização

- **Threads:** uma thread executa EE, VU0, VU1 e IOP em sequência (`Source/PS2VM.cpp:716-735, 990-991`). O GS tem a sua. As chamadas OpenAL vão para a thread principal. [código]
- **SharedArrayBuffer:** é obrigatório, por causa de `-pthread`. Exige COOP e COEP, que o projeto só configura no servidor de desenvolvimento (`js/play_browser/config-overrides.js:13-14`). [código]
- **Memória:** cresce sob demanda (`-sALLOW_MEMORY_GROWTH`). O compilador avisa que isso, com pthreads, pode deixar lento o código fora do wasm. [medido]
- **Renderização:** WebGL2, sem WebGPU. Só usa framebuffer fetch se `GL_EXT_shader_framebuffer_fetch` existir (`GSH_OpenGL.cpp:319`). Dual-source blending fica desligado em GLES (`GSH_OpenGL.h:17-20`). [código]

### 2.4 Código automodificável

No desktop, o Play! detecta escrita em código por proteção de páginas. No navegador isso não existe:

- `CEeExecutor::SetMemoryProtected` não faz nada (`Source/ee/EeExecutor.cpp:260`).
- `sc_FlushCache` só lê o parâmetro (`Source/ee/PS2OS.cpp:2887`).
- Os blocos do EE são descartados quando um executável é carregado (`PS2OS.cpp:564`).

O README do projeto confirma a consequência: jogos que carregam módulos no EE "might not work properly". Micro memória das VUs (`Source/ee/Vpu.cpp:220,225`) e módulos do IOP (`Source/iop/IopBios.cpp:797`) são invalidados explicitamente.

### 2.5 Ponto flutuante

- A troca de modo de arredondamento é uma função vazia (`Jitter_CodeGen_Wasm_Fpu.cpp:234-236`). [código]
- Não há modo para zerar denormais no wasm (`Source/FpUtils.cpp:13`). [código]
- A versão precisa de `ADDi` está desligada no wasm (`Source/ee/VUShared.cpp:741`). [código]
- O README avisa que o arredondamento padrão "can cause issues in some games". [fonte]

### 2.6 Compilação

| Item | Resultado [medido] |
|---|---|
| Emscripten | 4.0.1 |
| CMake / gerador | 4.5.1 / MinGW Makefiles |
| Configuração | 1 min 39 s |
| Compilação (Play, PsfPlayer, testes) | 15 min 43 s, sem erros; 14 linhas com aviso no log |
| `Play.wasm` / `Play.js` | 2,2 MB / 207 KB, sem compressão |

Problemas no caminho, todos resolvidos dentro da pasta da pesquisa:

- CMake e Ninja não estavam instalados; foram para um ambiente Python local.
- O compilador de PS2 para Windows (ps2dev v2.0.0) não abre sozinho: faltam DLLs de 32 bits, que baixei do MSYS2.

### 2.7 Desempenho medido

**Método.** Chrome 159 sem janela, GPU real (RTX 3060 por ANGLE/D3D11), Ryzen 5 5600, limitador de quadros desligado. Não controlei outros programas abertos no PC. A cena de referência é o `bench.elf` do TabStationToo: um homebrew que anima 1, 100, 200 e 300 figuras, usando EE, VU0, VU1 e GS. Segundo os autores, um PS2 real desenha até a fase de 300 figuras em um quadro por vsync. Conferi as imagens por captura de tela.

| Fase | fps, mediana de 7 rodadas | Mínimo e máximo | Em relação a 60 |
|---|---|---|---|
| 1 figura | 668 | 601 a 751 | mais de 1000% |
| 100 figuras | 57,1 | 54,1 a 58,3 | 95% |
| 200 figuras | 33,2 | 32,6 a 33,7 | 55% |
| **300 figuras** | **26,0** | 24,6 a 26,5 | **43%** |

- Os valores são da primeira passagem por cada fase. Na segunda, a fase de 300 chegou a 26,3, 26,6 e 30,0 fps.
- O alvo é 60 porque, com o limitador ligado, o programa passa de 50 fps, o que exclui o modo PAL. [inferência]
- Amostras do ps2sdk, uma rodada cada: cubo 1.618 e VU1 477 quadros emulados por segundo. São leves demais para servir de referência.
- **Correção de 16/12/2026:** este relatório dizia "teapot 2.117 fps". A amostra teapot trava com a tela preta no Play! web, e o contador somava vsyncs sem desenho. O `bench.elf` não é afetado, porque informa ele mesmo um quadro desenhado por vsync.

**Onde vai o tempo da thread de emulação** (300 figuras, 3 perfis de 8 s):

| Parte | Parcela da thread |
|---|---|
| VU1, código gerado | 27 a 31% (um único bloco responde por 26 a 29%) |
| EE, código gerado | 17 a 22% |
| DMA e VIF, em C++ | 17 a 18% |
| GIF e pacotes do GS, em C++ | 11 a 12% |
| EE, laço de despacho entre blocos | 8 a 10% |
| EE, chamadas de memória que saem para o C++ | 6 a 7% |
| VU, chamadas que saem para o C++ | 2 a 3% |
| Espera | 0,1% |

As outras threads sobram: no primeiro perfil, a do GS esperou 51% do tempo e a principal ficou 79% ociosa.

**Contagens** (cópia instrumentada, uma rodada):

- 1.583 módulos wasm criados, com 701 bytes em média e 0,10 ms cada (164 ms no total). Compilar não é o gargalo nesta cena; jogos grandes não foram testados.
- 85.750 chamadas do código gerado para o C++ por quadro, com 300 figuras. Delas, 89% são `SDL` e `SDR`, gravações desalinhadas de 64 bits que podem ser embutidas no código gerado.

**Experimento: chamadas sem passar por JavaScript.** Alterei uma linha do `Play.js` para pôr a função wasm direto na tabela. Foram 4 pares de rodadas alternadas:

| Fase | Original | Sem JavaScript | Ganho |
|---|---|---|---|
| 200 figuras | 33,2 fps | 36,5 fps | +10% |
| 300 figuras | 25,9 fps | 27,8 fps | +7,7% |

Nessas duas fases, a pior rodada alterada superou a melhor original. Com 100 figuras as faixas se sobrepõem, então não conto ganho ali.

## 3. Técnicas do flycast-wasm aplicadas ao PS2

O write-up relata passar de cerca de 2 para 60 fps. [fonte] "TST" é o TabStationToo.

| Técnica do flycast-wasm | Aplicação no PS2 | Dificuldade |
|---|---|---|
| IR → wasm em tempo de execução (62 de 70 operações nativas) | Play!: pronto. TST: pronto, sem IR intermediária | Feita |
| Registradores inteiros em variáveis locais | EE: 32 registradores de 128 bits; o TST guarda só os 64 bits baixos. VU: 32 vetores `v128`, mais flags e pipelines. Play!: falta | Média no EE, alta na VU |
| Encadeamento de blocos | Play!: falta; o despacho custa 8 a 10% da thread. TST: chamada de cauda dentro do módulo e busca em wasm fora dele | Média |
| Acesso à memória sem sair do wasm (de 450-500 mil para 9 mil saídas por quadro) | Play!: feito para acessos alinhados; faltam `SDL/SDR/LDL/LDR` | Baixa |
| Evitar travessias wasm ↔ JS (30 a 40 ns cada) | Play!: uma linha, +7,7% na cena pesada [medido] | Baixa |
| Contador de gerações por página de 4 KB para código automodificável | Substitui a proteção de páginas que falta no navegador. TST: pronto (`pcsx2/wasm/CodeWrites.h`). Play!: falta, e afeta a compatibilidade | Média |
| Compilação assíncrona em lotes (1 ms → 20 µs por bloco) | Play!: pouco urgente (0,10 ms por módulo nesta cena). TST: thread de compilação e limite de 4 ms por vsync | Média |
| Regiões: vários blocos em uma função | Desligadas no flycast-wasm. O TST faz na VU1 e estima +25 a 35% no EE, sem ter construído | Alta |
| Cache de registradores de ponto flutuante | Não feito no flycast-wasm. Na VU1 é o centro do problema | Alta |
| Teste diferencial contra o interpretador (20.480 blocos, 0 diferenças) | O Play! não tem interpretador para comparar; daria para usar a build nativa. TST: fuzzing e execução em paralelo | Média, e vem antes de otimizar |
| Áudio em AudioWorklet com buffer circular | Vale igual. Play! usa OpenAL na thread principal | Baixa |

**Sem equivalente no Dreamcast:** rodar a VU1 em thread própria (MTVU), que é o maior ganho disponível no Play! (seção 6).

### O que aproveitar do ps2-web-recomp

- **GS em compute shaders**, com a VRAM inteira na GPU (`runtime/src/gs/gpu/gs.wgsl`, 1.150 linhas). Contorna as limitações de blending do WebGPU.
- **Programas da VU1 pré-compilados** para C++ com SIMD, com tradução para wasm em tempo de execução para o resto.
- **Código automodificável e código carregado do disco** são o limite da abordagem estática: cada jogo exige sua própria preparação.

## 4. Recompiladores do PCSX2 e custo de um backend wasm

Versão analisada: `6025d928` (15/12/2026).

- **Não dá para "adicionar um backend".** O recompilador emite x86 diretamente, sem IR portátil: 35.483 linhas em `pcsx2/x86` e 7.588 em `common/emitter`. É preciso reescrever. [código]
- **Nesta versão,** o PCSX2 oficial não tem recompilador ARM64 de EE, VU ou IOP. `pcsx2/arm64` tem 1.797 linhas, e `RecStubs.cpp` diz "recompiler state is stubbed in arm64!". Só o VIF tem dynarec. [código]

O TabStationToo mostra o tamanho real do trabalho [código]:

| Parte | Linhas |
|---|---|
| EE | 5.207 |
| VU1 (emissor, execução, análise) | 5.637 |
| Fuzzing da VU1 | 1.312 |
| IOP | 1.201 |
| VU0 | 535 |
| WebGPU, dois arquivos principais | 4.605 |
| Total de `pcsx2/wasm` e `Renderers/WebGPU` | 23.593 |

**Prazo, como referência.** O plano do projeto estimava, para um engenheiro, 6 a 9 meses no renderizador WebGPU e mais de 6 meses nos JITs. No histórico público, os arquivos dos JITs e do WebGPU aparecem em 19/10/2026 e quase todo o trabalho termina em 30/10, com cerca de 150 commits em coautoria com o Claude. Pode haver trabalho anterior não publicado, então não trate essas datas como duração total.

**Resultados que ele relata** [fonte]:

| Jogo | Antes | Depois |
|---|---|---|
| GTA San Andreas, a pé (Node, M1 Max) | 69% | 101,5% |
| Tekken Tag Tournament (Chrome, M1 Max) | cerca de 51% | cerca de 87% |
| Guitar Hero (Chrome) | 80 a 87% | quase sempre 100% |

Nesses jogos, o limite costuma ser o EE, não a VU1. A cena de referência pesa mais na VU1 do que muitos jogos.

## 5. GS em WebGPU

O GS do PS2 lê e escreve o mesmo framebuffer e tem fórmulas de blending que a GPU não faz em função fixa. O PCSX2 resolve com shaders que leem o destino (`GSDevice.h:1405-1433`; níveis de precisão em `Config.h:330`).

| Recurso | No PCSX2 | No WebGPU |
|---|---|---|
| Texture barrier | Vulkan, OpenGL, DX12, Metal | Não existe |
| Framebuffer fetch | Metal, OpenGL, Vulkan com acesso ordenado | Proposta aberta em 04/11/2026 (gpuweb #11089, PR #11090), ainda não aprovada |
| ROV / interlock | DX11, DX12, Vulkan, Metal | Não existe; a versão "coerente" da proposta dependeria disso em D3D |
| Dual-source blending | Usado em parte das fórmulas (17 de 81, pela contagem no TabStationToo) | Opcional: 99% no Windows, 70% no Android, 72% no macOS, 0,3% no iOS (web3dsurvey) |
| Cópia do destino | DX11, como alternativa | Funciona, mas encerra o render pass |
| Compute shader | Uso auxiliar | Disponível |

- **Cópias custam caro.** O TabStationToo contou cerca de 15.000 cópias e passes por segundo em cenas de Final Fantasy XII, e moveu os casos em que o pixel só lê a si mesmo para compute. [fonte]
- **No iPhone, o renderizador do TabStationToo não serve como está**, porque exige dual-source blending. [inferência]
- **Para um GS novo, eu começaria por compute**, como o ps2-web-recomp. O custo em GPU de celular é **não verificado**.

## 6. Riscos principais

1. **VU1.** Cada instrução tem duas metades, com latências, flags e acesso a registradores em tempos definidos. Um bloco dela sozinho consome mais de um quarto da thread. Mitigação: portar com teste diferencial desde o início.
2. **Ponto flutuante fora do IEEE.** O PS2 não tem infinito nem NaN e trunca resultados. O wasm sempre arredonda para o mais próximo e mantém denormais. Truncar por software custa caro; o usual é aceitar erros e corrigir por jogo.
3. **Sincronismo entre EE, VU1 e IOP.** Separar a VU1 em outra thread quebra jogos que leem o estado dela no meio do quadro. É preciso uma lista de exceções por jogo.
4. **O teto da VU1 em thread própria é limitado.** Na cena de 300 figuras, o quadro leva 38,5 ms: 23 a 25 ms de VU1, VIF e GIF, e 14 a 16 ms do resto. Separar daria **no máximo 1,6 a 1,7 vez**, cerca de 41 a 44 fps. Para chegar a 60, o lado da VU1 ainda precisa encolher uns 30%. [inferência]
5. **GS em WebGPU**: seção 5.
6. **Celular.** O TabStationToo lista telefones como "not there yet", e o plano dele previa "light titles at best". Aquecimento, memória e falta de dual-source no iOS pesam contra. Não testei em nenhum aparelho: **não verificado**.
7. **Hospedagem na Raspberry Pi.** A Pi 3 só entrega arquivos, mas a página precisa de:
   - **HTTPS.** `http://192.168.x.x` não é contexto seguro, e sem isso não há SharedArrayBuffer nem WebGPU (MDN).
   - **COOP e COEP.** Testei com `same-origin` e `require-corp`. [medido]
   - **Requisições Range**, se a imagem do disco ficar na Pi. Abrir o arquivo no próprio aparelho evita isso.
8. **Licenças.** Play! é BSD, ps2-web-recomp é MIT, flycast-wasm é GPL-2 e PCSX2/TabStationToo são GPL-3. Código GPL não pode ir para um Play! que continue BSD; as técnicas podem.
9. **Conteúdo.** BIOS e discos precisam ser do próprio usuário. Não coloque jogos nem recompilações derivadas em servidor público.

## 7. Roteiro

Referência: `bench.elf`, 300 figuras, limitador desligado, neste PC. Ponto de partida do Play!: **26 fps**.

Esforço pelo volume de código: **P** até centenas de linhas, **M** de 1 a 3 mil, **G** acima de 3 mil. Não converto em semanas, porque não tenho base confiável para isso.

### Fase 0: decidir a base (P)

Rodar o `bench.elf` no TabStationToo, neste PC, com a BIOS extraída do próprio console.

- **Se passar de 60 fps com 300 figuras:** siga a trilha A.
- **Se não passar, ou se usar BIOS for inaceitável:** siga a trilha B.

### Trilha A: TabStationToo (recomendada)

| Fase | Trabalho | Esforço | Critério de sucesso |
|---|---|---|---|
| A1 | Servir pela Pi com HTTPS, COOP e COEP | P | `crossOriginIsolated` verdadeiro em outro aparelho da rede; mesmo fps do servidor local |
| A2 | Medir 3 a 5 jogos seus no PC e no celular | P | Tabela de velocidade e thread limitante por jogo |
| A3 | Regiões no EE, se a A2 mostrar o EE como limite | G | Ganho de pelo menos 25% em um jogo limitado pelo EE; 0 diferenças contra o interpretador |
| A4 | Alternativa ao dual-source para iOS | M | O `bench.elf` desenha igual ao PC em um iPhone |

### Trilha B: Play!

| Fase | Trabalho | Esforço | Critério de sucesso |
|---|---|---|---|
| B1 | Chamadas sem JavaScript; `SDL/SDR/LDL/LDR` embutidos | P | 28 fps ou mais (27,8 já medidos só com a primeira parte); menos de 10 mil saídas por quadro |
| B2 | Teste diferencial: build web contra nativa, por bloco | M | 10 mil blocos de EE e VU sem diferença não explicada |
| B3 | Gerações por página para código automodificável | M | Um ELF que reescreve o próprio código roda certo; perda menor que 3% |
| B4 | Encadeamento e módulos com vários blocos | M | Despacho do EE abaixo de 3% da thread (hoje 8 a 10%) |
| B5 | VU1, VIF1 e GIF em thread própria | M | 40 fps ou mais |
| B6 | VU1 com registradores em variáveis locais e laços inteiros por função | G | **60 fps ou mais**; lado da VU1 abaixo de 16,7 ms por quadro |
| B7 | Registradores do EE em variáveis locais | G | Código gerado do EE 30% mais rápido na mesma cena |
| B8 | GS em WebGPU com compute | G | Imagens iguais às da build nativa em um conjunto de cenas; GS abaixo de 8 ms por quadro |

B2 vem antes das otimizações grandes porque, sem ela, um erro de tradução só aparece como defeito visual dentro de um jogo.

**Ponto de parada:** se a B5 ficar abaixo de 35 fps, o modelo da seção 6 está errado. Refaça o perfil antes de começar a B6.

## 8. O que não foi verificado

- Desempenho em celular, em qualquer dos projetos.
- Desempenho do TabStationToo e do ps2-web-recomp neste PC.
- Jogos comerciais no Play! web.
- Diferença entre o Play! nativo e o Play! web.
- Firefox e Safari.
- Compatibilidade de jogos do Play! em comparação com o PCSX2.

## 9. Como repetir as medições

```bash
cd medidor
node medir.mjs --elf=bench --warm=0 --secs=56 --tag=teste
node fases.mjs ../resultados/teste.json
node medir.mjs --build=nomes --elf=bench --phase=300 --warm=1 --secs=8 --profile=1 --tag=perfil
node agrupar.mjs perfil
```

Builds em `builds/`: `release` (original), `nomes` (com nomes de funções, para perfil), `contagem` (instrumentada) e `semjs` (experimento). Dados brutos, perfis `.cpuprofile` e capturas em `resultados/`.

## 10. Fontes

**Repositórios e versões**

| Projeto | Commit | Licença |
|---|---|---|
| [Play!](https://github.com/jpd002/Play-) | `c15873b58aeaa6ae6dd0e2886b6d4804afa9c76d` | BSD |
| CodeGen (submódulo do Play!) | `a5009f7dca062695b8e5aebbd71e67b4ddfa9251` | BSD |
| [flycast-wasm](https://github.com/nasomers/flycast-wasm) | `16e9c7b4b7065a4bd42e7490e8aab3e9283d5415` | GPL-2.0 |
| [ps2-web-recomp](https://github.com/snuri00/ps2-web-recomp) | `36006f7001ed00bfb3db56916ec21c93274874c9` | MIT |
| [PCSX2](https://github.com/PCSX2/pcsx2) | `6025d9289441b8e58d8978ba164a8370d58d5cc1` | GPL-3.0 |
| [TabStationToo](https://github.com/TabStationToo/TabStationToo) | `d76ba9ff3e94093e6982408f08329b40cb553141` | GPL-3.0 |
| [emsdk](https://github.com/emscripten-core/emsdk) | `99c1928d46a29232be300eb18ebe8b3a8069b414` | MIT |

**Documentos dos projetos**

- flycast-wasm: `TECHNICAL_WRITEUP.md`, `patches/rec_wasm.cpp`, `patches/wasm_emit.h`
- ps2-web-recomp: `README.md`, `runtime/src/gs/gpu/gs.wgsl`, `runtime/src/vu_jit.cpp`
- TabStationToo: `docs/web-port/` (`PERFORMANCE.md`, `PLAN.md`, `VU1-JIT-DESIGN.md`, `WEBGPU-DESIGN.md`, `EE-JIT-REGIONS.md`), `tools/wasm/bench/README.md`
- Play!: `README.md`, seção "Browser environment caveats"

**WebGPU e navegador**

- Framebuffer fetch: [gpuweb #11089](https://github.com/gpuweb/gpuweb/issues/11089), [PR #11090](https://github.com/gpuweb/gpuweb/pull/11090), [#396](https://github.com/gpuweb/gpuweb/issues/396), [extensão experimental do Dawn](https://dawn.googlesource.com/dawn/+/refs/heads/chromium/6552/docs/tint/extensions/chromium_experimental_framebuffer_fetch.md)
- Dual-source blending: [web3dsurvey](https://web3dsurvey.com/webgpu/features/dual-source-blending), [webgpu.report](https://webgpu.report/features/dual-source-blending)
- Suporte a WebGPU: [threejsresources](https://threejsresources.com/webgpu/browser-support)
- MDN: [SharedArrayBuffer](https://developer.mozilla.org/en-US/docs/Web/JavaScript/Reference/Global_Objects/SharedArrayBuffer), [WebGPU API](https://developer.mozilla.org/en-US/docs/Web/API/WebGPU_API), [Secure Contexts](https://developer.mozilla.org/en-US/docs/Web/Security/Secure_Contexts)

**Imprensa sobre o TabStationToo**

- [Digital Trends](https://www.digitaltrends.com/gaming/claude-ps2-emulator-browser-tabstationtoo/)
- [XDA](https://www.xda-developers.com/two-people-used-claude-to-make-a-ps2-emulator-that-runs-in-your-browser/)
