# B5: VU1, VIF1 e GIF em thread própria

## Objetivo
Tirar da thread da emulação o lado gráfico, hoje cerca de 45% dela na corrida do NFS Most Wanted, e manter um modo que volta à thread única. O critério do roteiro é 40 fps ou mais com 300 figuras no `bench.elf`. A meta atual é fluidez: quadros e som estáveis no jogo.

## O que o jogo exige [medido, 20 s de corrida a 1/3, contando acessos do EE]
Por quadro desenhado:
- dois acessos a `D1_CHCR` (VIF1) e um disparo do canal 2 (GIF);
- uma leitura de `VIF1_MARK` e uma escrita em `VIF1_FBRST`, depois da interrupção do VIF1;
- uma escrita em `GIF_MODE`;
- nenhuma leitura de `VIF1_STAT` nem de `GIF_STAT`.

Ou seja, o jogo só espera o lado gráfico pela interrupção do VIF1 com `MARK`. É o caso ideal para a separação: o EE monta o quadro N+1 enquanto a VU1 desenha o N.

## Desenho
**Dono dos dados.** Com o modo ligado, só a thread nova toca em `CVpu` 1, `CVif1`, contexto e memórias da VU1, `CGIF` e no buffer de escrita do `CGSHandler`. A tabela de funções wasm é própria de cada thread, então compilar, executar e apagar blocos da VU1 também só pode acontecer nela.

**Uma fila, em ordem.** A thread do EE envia:
1. pacotes de DMA dos canais 1 e 2, com os dados copiados, porque o jogo pode reescrever a memória assim que vê o DMA terminar;
2. chamadas, com ou sem espera, para todo o resto: registradores, memória da VU1, `FBRST`, `CMSAR1`, troca de quadro, salvar e carregar estado.

**Pacote que não pode andar** (VIF1 parado por interrupção, PATH3 mascarado, `SIGNAL` pendente): o resto do pacote fica guardado na thread nova, por canal, e é tentado de novo depois de cada comando. A fila nunca para, então o comando que destrava sempre chega.

**Volta para o EE.** Interrupções do VIF1, da VU1 e do GS. `INTC_STAT` e o contador de atraso do VIF1 viram atômicos. `VIF1_MARK` é lido direto, sem sincronizar.

**Troca de quadro.** A thread do EE captura os registradores de exibição no vblank, e a troca segue pela fila, depois dos desenhos que vieram antes.

**Limite de atraso.** A thread do EE espera se houver mais de dois vblanks ou 16 MB na fila.

## Modo de compatibilidade
`Ee::CSubSystem::SetVu1Threaded(bool)`, desligado por padrão no núcleo e ligado na página. Desligado, o caminho é o de hoje.

## Diferenças de comportamento aceitas
- O DMA dos canais 1 e 2 termina na hora também quando o PATH3 está mascarado. No caminho atual ele fica ativo até a liberação. Jogo que dependa disso usa o modo de compatibilidade.
- O momento das interrupções gráficas deixa de ser determinístico. O teste diferencial da B2 continua valendo no modo de thread única.

## Arquivos
Novo `Source/ee/Vu1Thread.{h,cpp}`. Mudanças em `Ee_SubSystem`, `Vif`, `Vif1`, `GIF`, `INTC`, `GSHandler`, `PS2VM`, `BasicBlock` (o compilador estático passa a ser um por thread) e `ui_js`.

## Riscos
- **Corrida de dados esquecida.** Checagem: lista de todo acesso de fora do lado gráfico a esses objetos, feita por busca no código, e execução da build nativa com o modo ligado.
- **Travamento mútuo.** A thread nova nunca espera a do EE. Só espera a do GS, que não espera ninguém.
- **Latência maior.** A troca de quadro entra na fila atrás do quadro seguinte. Medir.

## Como medir
`regime.mjs` no jogo (velocidade, quadros desenhados, intervalo mediano e p99), `bench.elf` em 7 rodadas alternadas com a build anterior, capturas em quadros fixos nos dois modos, `testar.sh` e `autotestes.sh`.

## Fonte da ideia
Rodar a VU1 em thread própria é o modo MTVU do PCSX2 (GPL). Só a ideia foi usada. O PCSX2 deixa o VIF1 na thread do EE; aqui VIF1 e GIF vão junto, porque no Play! o DMA já termina de uma vez só.
