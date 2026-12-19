# Progresso: Play! no navegador com JIT wasm (trilha B)

## Estado
- **Meta de 16/12/2026 atingida:** o Need for Speed: Most Wanted roda no navegador, do seletor de arquivo à corrida, com mediana de 100% da velocidade na pista. Falta uma pessoa jogar: o piloto simulado não completa uma volta. Relatório em `fases/MVP/relatorio.md`.
- **Como abrir:** `node mvp/servidor.mjs`, `http://localhost:8080`, escolher `jogo/nfsmw.iso`.
- **Próximo passo:** B5 (VU1, VIF1 e GIF em thread própria). É o que falta para o menu, hoje a 50 a 59%. Antes dela, completar a B4 com a medição do critério.

- **Meta em andamento desde 16/12/2026:** deixar o jogo fluido, com quadros e som estáveis. Build na página: `builds/w5` (a `w2` com as correções do Guitar Hero III). A anterior está em `mvp-anterior/`.
- **Próximo passo:** testar com uma pessoa jogando em pistas novas. Depois, se ainda faltar, baratear mais o código do EE (a pista C ainda cai a 22 quadros/s no pior segundo) e escrever os relatórios que faltam (B4, B5 e fluidez).

## Guitar Hero III, 18/12/2026 (build `w5`)
O `SLUS_216.72` parava na tela legal com a barra de carga, como na issue #962 do Play!, aberta desde 2021 ("stuck loading a screen before the menus"). Eram três causas, uma escondida atrás da outra:
1. **Resposta do IOP cedo demais.** O jogo pede a abertura de um arquivo, marca a leitura e só depois soma o pedido na conta de pendentes. No Play! a resposta da abertura chegava no meio disso (603 ciclos), a leitura ficava registrada com tipo 0 e a espera em `0x11DAB0` não terminava. A opção nova `SifPacketDelay` do `GameConfig.xml` segura cada pacote do IOP para o EE por 5000 ciclos, só neste jogo. Ela substitui o ajuste em `0x120B84` da `w3`, que tratava um sintoma da mesma corrida.
2. **Voz calada no bloco de silêncio.** O SPU2 só cala a voz quando o bloco tem a marca de fim sem a de repetição (bits 0 e 1). O Play! calava com qualquer marca de fim diferente de `0x03`. O streamer de áudio do jogo espera com a voz num bloco `0x07`; a voz calada fazia o streamer parar, e o filme de abertura esperava para sempre. Corrigido em `Iop_SpuBase.cpp`, para todos os jogos.
3. **Soma arredondada em vez de truncada.** O jogo calcula o ângulo de cada pista por `atan2(início - fim, altura)`. No PS2 as somas truncam e a pista central fica com 0,00006 de diferença. O WebAssembly só arredonda para o mais próximo, a diferença virava 0, e com ângulo 0 o jogo desenha a cauda da nota sem a marca de DMA: a lista do VIF1 quebrava e a imagem congelava na primeira nota longa da pista central. `BlockFpUseAccurateAddSub`, que já existia, trunca a soma nesse bloco (`0x2904F8`).

- A opção `NoEeSlowdownWhenLate` da `w3` continua: com a página atrasada, o EE rodava 16 vezes mais devagar e o IOP não, e as respostas voltavam a chegar cedo demais.
- O item 3 só aparece no navegador. No nativo a soma trunca, mas um estado salvo na página leva o ângulo errado junto e congela nos dois.
- A build nativa no Windows ganhou `/OPT:NOICF`: o MSVC juntava os dois trampolins vazios num endereço só, e a saída de salto de um bloco era ligada como a sequência (`fim + 4`).
- Verificado na página, no Chrome e no Brave: filmes, criação do save, menu principal, Quickplay e "Slow Ride" até a tela "Song Failed" (ninguém tocou as notas; 21% e 22% da música). Antes a imagem congelava entre 25 e 33 s. Menus a 46 a 60 quadros/s, música a 52 a 87% da velocidade, filmes abaixo de 60%.
- Verificado no som: `SpuTest` nativo, com a regra antiga e a nova, mais um teste das marcas 01, 03, 05 e 07. Só o resultado da 07 muda.
- Most Wanted com a `w5` no Brave: menu, salvar, carregar, recarregar e 216 s de corrida a 30 quadros/s e 100%. Sem limitador, `w3` e `w5` empatam quando o arquivo de blocos é gerado do mesmo jeito (pista D 77,1 e 78,4; corrida 71,0 e 70,9 vblanks/s, 3 rodadas).
- **Não resolvido:** a correção é parcial. No primeiro teste com uma pessoa jogando (19/12/2026), o jogo rodou com as texturas e o som defeituosos. Nos testes automáticos, as cores e texturas do palco e dos personagens saem corrompidas durante a música; notas, pista e menus saem certos. Os testes rodam sem som, por isso o defeito de som não apareceu neles. As duas causas não foram investigadas; a música abaixo de 100% da velocidade é uma suspeita para o som.
- **Não verificado:** uma música tocada até o fim, o modo carreira, o controle de guitarra, e Xenogears no PsfPlayer, que a regra antiga de som citava.

## Imagem em 16:9, 17/12/2026 (build `w2`)
- A saída do emulador passou de 640x480 para 854x480, e a página ficou em 16:9. A preferência de widescreen do Play! vem ligada na versão web: o console emulado informa tela 16:9 e a imagem não é mais reduzida a 4:3.
- O Most Wanted não liga o modo widescreen pela configuração do console; ele tem uma opção própria em Options > Video, desligada de fábrica. Um ajuste no `GameConfig.xml` troca o padrão para ligado: a função que preenche as opções de vídeo (`0x26D9F0` no `SLUS_213.51`) grava 1 no lugar de 0. O ajuste só vale com a saída em widescreen (atributo `WidescreenOnly`), para não mudar as outras plataformas.
- A versão web não incluía o `GameConfig.xml`; agora ele vai embutido no `Play.wasm`, e os ajustes por jogo do Play! passam a valer no navegador.
- **Estados salvos antes desta build abrem esticados**, porque a opção desligada fica gravada neles. Basta ligar Widescreen em Options > Video e salvar de novo.
- As corridas salvas do medidor ganharam cópias com a opção ligada (`pista-a-larga.zip` e as outras), com um byte trocado na RAM (`0xAAFE54`). O piloto simulado lê o minimapa na posição do layout widescreen.
- Custo: vazão 5% menor na mesma corrida (60,0 contra 63,4 vblanks/s, mediana de 5 rodadas). No regime travado em 30, pistas C e D, 2 rodadas alternadas, com e sem a opção: sem diferença numa rodada; na outra, 1,5 a 3 quadros/s a menos andando. Falhas de som iguais.
- Verificado: partida do zero até a corrida em 16:9 sem mexer em opções; página de teste de ponta a ponta no Brave (carga, menu, salvar, carregar, recarregar, corrida, pausa).
- As capturas de referência mudaram de tamanho e não batem mais com as da `b2`; a nova referência é `capturas/w2`.

## Repositório no GitHub, 17/12/2026
- Um fork público, https://github.com/lul-cas/Play-. O trabalho fica na branch `ps2wasm`; `codegen` e `dependencies` guardam as versões alteradas dos dois submódulos. O `master` é igual ao do projeto original.
- A `ps2wasm` do Play! tem os commits da `wasm-controle`, a troca dos endereços dos submódulos e a pasta `ps2wasm/`. As branches `wasm-*` citadas abaixo são locais e anteriores aos forks.
- Não sobem: o jogo e o que deriva dele (`jogo/`, `blocos.bin`, estados, capturas, `rastros/`), as builds antigas, as ferramentas, os projetos de terceiros e os ELFs. O `bench.elf` vem do código do TabStationToo (GPL).
- O `.gitignore` de `ps2wasm/` ignora tudo e libera só o que pode subir.

## Controle (joystick), 16/12/2026 (branch `wasm-controle`)
- A página lê o controle pela Gamepad API e passa botões e analógicos ao emulador por `setGamepadInput`; o teclado continua valendo ao mesmo tempo, com prioridade quando uma tecla está apertada.
- A tradução dos botões fica na página, então mudar o mapa não exige recompilar nem refazer o `blocos.bin`.
- Só controles que o navegador entrega no mapa padrão (os do tipo Xbox, por exemplo). Nos outros, a página avisa.
- Um controle, sempre como jogador 1. Sem vibração.
- Verificado com controle simulado no Brave: os 16 botões, o volante em cinco posições na mesma cena, e o caminho da página do menu à corrida e à pausa. Teclado conferido de novo na mesma build. 14 de 14 capturas idênticas à `b2`.
- **Não verificado:** controle físico.
- Ferramentas: `medidor/controle.mjs`, `controle-mapa.mjs`, `controle-volante.mjs`.

## Engasgos em pistas novas, medido em 16/12/2026 (branch `wasm-ee`)
Eram três causas, uma escondida atrás da outra:
1. **Código do EE caro.** Thread do EE em 100% nas cenas pesadas. Acesso à memória numa operação só, fim de bloco mais curto e salto indireto sem voltar ao C++ (`p2`).
2. **Texturas reenviadas.** O jogo recarrega as mesmas texturas na memória do GS a cada quadro. Agora são reaproveitadas pelo conteúdo: de 162 para 6 envios por quadro, e de 178 para 26 esvaziamentos da fila de desenhos (`p3`).
3. **Código novo em rajada.** 1,2 a 1,8 MB de blocos criados por corrida numa pista nova, com pausas de 150 a 250 ms. `medidor/varrer-codigo.mjs` varre o executável e gera todos os blocos antes (18 s, 110 MB no total); restam 0 a 22 KB por corrida (`p4`, `p5`).

Vazão sem limitador, mediana de 3 rodadas, em vblanks por segundo:

| Cena | `o1` | `p1` | `p2` | `p3` |
|---|---|---|---|---|
| pista C | 44,2 | 45,9 / 50,9 | 75,1 / 72,5 | 75,3 |
| pista D | 50,0 | 52,8 / 56,7 | 88,9 / 84,7 | 85,2 |
| corrida | 47,1 | 48,7 / 50,5 | 75,6 / 75,7 | 75,3 |
| menu | 168,2 | 176,4 / 178,5 | 174,9 / 175,1 | 175,7 |

Dois números na mesma célula são de comparações diferentes; só vale comparar dentro de cada par.

Regime travado em 30, pistas A a D, 45 s, Brave, `p5`, com a otimização em segundo plano já terminada:

| Pista | Quadros/s | Andando: média / pior segundo | Falhas de som |
|---|---|---|---|
| A | 29,8 | 30,0 / 29 | 1 |
| B | 29,7 | 29,8 / 26 | 1 |
| C | 29,0 | 28,0 / 22 | 2 |
| D | 29,7 | 29,9 / 28 | 3 |

- Uma das falhas de som de cada linha é a própria carga do estado.
- A otimização em segundo plano ocupa uns 4 núcleos por 42 s depois de abrir a página (eram 8 s). Entrar numa corrida antes disso ainda engasga.
- **Acelerar o EE acima de 1x não ajuda:** testado em 1,5x e 2x nas pistas B, C e D.
- Na página real, o carro simulado ficou preso na parede boa parte do tempo; os 30 quadros/s de lá valem menos que a tabela.
- Verificado na `p5`: 14 de 14 capturas idênticas à `b2`; suítes nativas e wasm; `smc.elf` sem falhas; 55 programas do `ps2autotests` com o mesmo resultado da B2; 20 mil blocos aleatórios idênticos aos do código anterior. O teste diferencial não cobre a ligação entre blocos nem o salto indireto, que ficam desligados nele.
- A suíte nativa do CodeGen estava rodando um binário antigo, porque a build nativa não compilava desde a `wasm-otimizar`. Corrigido, e `testar.sh` agora para quando uma build falha.
- Não feito: 7 rodadas do bench; capturas com cache carregado.

## Fluidez, medido em 16/12/2026
Trava de 30 fps ligada, EE inteiro, cache de blocos cheio, Ryzen 5 5600, RTX 3060.

| Cena | `t5` (início do dia) | `a2` | `d1` | `o1` |
|---|---|---|---|---|
| Menu, quadros/s em regime | 23,7 a 25 | 27,5 | 30,0 | 30 (página real) |
| Corrida salva, primeiros 15 s | não separado | não separado | 22,6 a 23,3 | 27,1 a 27,8 |
| Corrida salva, regime | 29,1 a 29,6 | 30,0 | 30,0 | 29,9 a 30,0 |
| Corrida salva, só segundos com o carro andando | não medido | não medido | 28,6 a 28,8 | 28,5 a 29,4 |

- Som na página real com a `o1`: 220 s sem falha com a pista no cache, 3 falhas com a pista nova. Ninguém ouviu; só foi medido.
- **Limite da medição:** o piloto simulado bate e fica parado. Não há medida de uma corrida inteira em velocidade. Na última rodada da página real o carro não saiu do lugar.
- **No Brave,** com a `o1`: corrida salva com 27,8 a 27,9 quadros/s nos primeiros 15 s, 30,0 em regime e 29,3 a 29,5 andando; página real com 8 falhas de som em 220 s. Para testar nele: `NAVEGADOR=<caminho do brave.exe>` antes dos scripts do `medidor`.
- Pista nova, fora do cache: 18 a 28 quadros/s enquanto os blocos são compilados.
- Verificado na `o1`: 14 de 14 capturas idênticas à `b2` sem cache e com cache; suítes do CodeGen, EeTest e VuTest em wasm; `smc.elf` sem falhas. Suítes nativas passaram na `d1`.
- Não feito na `o1`: 7 rodadas do bench, teste diferencial, `autotestes.sh`.

## Fases
| Fase | Situação | Resultado |
|---|---|---|
| B1 | concluída | 300 figuras: 26,5 para 29,0 fps; 9.647 saídas por quadro. `fases/B1/relatorio.md` |
| B2 | concluída | critério atingido: zero diferença em 10 mil blocos de EE e 10 mil de VU; sete erros do Play! original corrigidos. `fases/B2/relatorio.md` |
| MVP | concluído | corrida com mediana de 100% na página real, com o EE a 1/4 (mínimo de 63% nos 269 s em movimento). `fases/MVP/relatorio.md` |
| B3 | concluída | `smc.elf` 24 de 24 (era 0); pior fase do bench em −0,4%. Era a causa do congelamento do jogo. `fases/B3/relatorio.md` |
| B4 | feita em parte, dentro do MVP | blocos ligados e módulos juntados de 64 em 64. O critério (despacho abaixo de 3%) não foi atingido: 8,7% da thread na corrida |

## Branches
| Branch | Play! | CodeGen | Conteúdo |
|---|---|---|---|
| `wasm-b0` | a partir de `c15873b5` | sem mudança (`a5009f7d`) | só ferramentas de teste; é a build de base nas comparações |
| `wasm-b1` | sobre `wasm-b0` | a partir de `a5009f7d` | fase B1 |
| `wasm-b2` | sobre `wasm-b1` | sobre `wasm-b1` | fase B2 |
| `wasm-mvp` | sobre `wasm-b2` | sobre `wasm-b2` | MVP. Também há `wasm-mvp` em `deps/Dependencies`, com as opções de compilação |
| `wasm-b3` | sobre `wasm-mvp` | sem mudança (`wasm-mvp`) | B3, leitura do disco em blocos e escala do EE. **É a build da página** (`builds/mvp11`) |

| `wasm-b5`, `wasm-cache`, `wasm-som`, `wasm-ritmo`, `wasm-gl`, `wasm-adiantado`, `wasm-desenhos`, `wasm-otimizar` | empilhados nesta ordem | `wasm-otimizar` sobre `wasm-cache` | VU1 em thread própria, cache de blocos, som, ritmo, fila de GL, aviso adiantado de fim de desenho, junção de desenhos, otimização antecipada dos blocos |

| `wasm-ee` | sobre `wasm-otimizar` | sobre `wasm-otimizar` | código do EE mais barato, texturas por conteúdo, blocos gerados antes (`builds/p5`) |
| `wasm-controle` | sobre `wasm-ee` | sem mudança (`wasm-ee`) | controle pela Gamepad API (`builds/p6`) |
| `ps2wasm` | sobre `wasm-controle` | `codegen`, igual a `wasm-ee` | o que está no GitHub, com a `w2` (16:9) e a `w5` (Guitar Hero III). **É a build da página** |

## Decisões
- **16/12/2026, blocos gerados antes:** cada bloco depende só do endereço em que começa, então varrer o executável dá as mesmas chaves do cache. Feito por ferramenta, com a faixa de código deste jogo (`0x100000` a `0x4BE880` e `0x5A6B68` a `0x5A8520`). O arquivo deriva do jogo e não sai da máquina.
- **19/12/2026, ordem de geração dos blocos:** primeiro `vazao.mjs <build> --aquecer=1`, que roda as corridas, e só depois `varrer-codigo.mjs <build>`. O emulador agrupa os blocos na ordem do arquivo, e as corridas deixam os mais usados juntos. Com a varredura antes, o mesmo `w3` perdeu 8 a 9% sem limitador (pista D de 83,9 para 77,1; corrida de 78,0 para 71,0 vblanks/s).
- **16/12/2026, 30 fps fixos por padrão:** sem a trava a corrida faz 40 quadros/s, mas alternando intervalos de 1 e 2 vblanks (53% e 46%), o que aparece como tremor.
- **16/12/2026, junção de desenhos:** o jogo desenha cada peça em até três passadas. A fila de GL junta passadas aditivas que comutam entre si e com o desenho opaco de mesma geometria: de 5.248 para 474 desenhos por quadro no menu.
- **16/12/2026, otimização antecipada:** o V8 só otimiza uma função depois de muitas execuções, e o EE ficava sem folga. Uma thread auxiliar cria os mesmos módulos e dispara a otimização; o navegador compartilha o código entre threads quando o conteúdo é igual. Depende de comportamento interno do Chrome (medido na versão 159); se mudar, o jogo continua certo, só mais lento na largada.
- **16/12/2026, página de teste:** `medidor/mvp.mjs` usa `mvp-teste/`. Só vai para `mvp/` o que passar ali, porque uma build quebrada ficou alguns minutos na página de uso.
- **16/12/2026, branch `wasm-b0`:** as capturas em quadros fixos exigem um gancho no GS. Ele fica num branch próprio, abaixo da B1, para que a build de base e a nova tenham o mesmo gancho.
- **16/12/2026, builds fora do repositório:** em `out/`, com Ninja, para compilar em paralelo. A build da pesquisa usou um processo só e levou 15 min 43 s.

- **16/12/2026, medidor:** passou a ler a saída do bench a cada 4 ms (eram 50 ms). A fase de 1 figura dura 450 ms e não dava para ver 2% nela.

- **16/12/2026, jogo comercial:** os testes usam uma cópia própria do jogo. Nada de BIOS, nada de baixar jogos, e nada do jogo entra nos repositórios.
- **16/12/2026, build nativa:** projeto CMake próprio em `nativo/`, só com o núcleo e os testes, para não instalar o SDK do Vulkan.
- **16/12/2026, testes de hardware:** os 55 programas do `ps2autotests` (ISC) entram como rede de segurança, em `autotestes.sh`.

- **16/12/2026, EE a 1/4 como padrão no jogo:** na frequência inteira a corrida fica em 41%. A 1/3 desenha mais quadros (29 contra 21 por segundo), mas cai para 92% e o som falha.
- **16/12/2026, B3 com tabela de páginas de escrita:** no lugar do contador de gerações previsto. Cumpre o critério, e o contador teria custo em toda escrita e em todo salto entre blocos. O contador não foi medido.
- **16/12/2026, testar sempre a página real:** a página de teste ajustava a escala do EE depois da partida e escondia um erro que deixava a página do MVP na metade da velocidade.

## Última medição
B3, 7 rodadas alternadas (a de 1 figura, 15 pares), mediana em fps:

| Figuras | `mvp10` | `b3b` |
|---|---|---|
| 1 | 816,7 | 814,8 |
| 100 | 80,7 | 81,1 |
| 200 | 54,8 | 56,1 |
| 300 | 39,9 | 39,7 |

B1, 7 rodadas alternadas (a de 1 figura, 15 pares), mediana em fps:

| Figuras | `b0` | `b1` |
|---|---|---|
| 1 | 688,6 | 695,7 |
| 100 | 58,3 | 64,5 |
| 200 | 34,5 | 37,0 |
| 300 | 26,5 | 29,0 |

## Pendências
- **Menu do jogo a 50 a 59%**: B5, B6 e B8.
- **Cartão de memória** não persiste ao recarregar a página.
- **Encadeamento de blocos** fora do teste diferencial, porque o rastreio desliga a ligação.
- **`teapot.elf` trava também na build nativa**, esperando o bit `FINISH` do GS. Não é do wasm nem do JIT. Causa não investigada; fica fora das capturas.
- **`TriAceTest`** pulado em wasm: depende de truncamento, que o WebAssembly não oferece.
- **PsfPlayer** compila com a B1, mas não foi executado.
