# MVP: Need for Speed: Most Wanted no navegador

## Resultado
O jogo abre na página `mvp/`, passa pelos vídeos e menus, e dá para correr com teclado, som e estados salvos.

| Cena, na página real | Velocidade |
|---|---|
| Vídeos de abertura e telas de carga | 98 a 100% [medido] |
| Corrida, com o carro em movimento, depois dos primeiros 40 s | mediana de 100%, 10% das amostras em 96% ou menos, mínimo de 63% (269 s) [medido] |
| Arrancada (drag), carro parado na pista | 86 a 96% [medido] |
| Primeiros 30 a 40 s de uma cena nova | oscila, com quedas a 15% ou menos enquanto o código é compilado [medido] |
| Menus | 45 a 81%, conforme a tela; o principal fica em 50 a 59% [medido] |

O cronômetro da prova andou 143 s em 144 s de relógio. [medido]

**Limite desta medição:** o piloto simulado (`medidor/piloto.js`) segue a rota do minimapa, mas bate e passa boa parte do tempo manobrando no mesmo trecho. Ele nunca completou uma volta. A velocidade numa volta inteira, com gente dirigindo: não verificado.

Condições: Chrome no computador de desenvolvimento, EE a 1/4 da frequência (ver "Frequência do EE"). Cópia própria do jogo, `SLUS_213.51`, extraída para `jogo/`. O original não foi alterado.

## Como usar
1. `node mvp/servidor.mjs` na pasta do projeto.
2. Abrir `http://localhost:8080` no Chrome.
3. Escolher `jogo/nfsmw.iso`. O arquivo é lido do disco e não sai do computador.

A página mostra a tabela de teclas.

## O que faltava e foi feito
| Problema | Correção | Efeito |
|---|---|---|
| Cada quadro atravessava para a thread da página | a thread do GS tem o seu próprio contexto WebGL num `OffscreenCanvas` e só envia a imagem pronta | a página fica livre [medido no perfil] |
| Cada bloco do jogo era um módulo wasm, e todo salto passava pelo despacho | blocos ligados por chamada de cauda, e módulos juntados de 64 em 64 | corrida de 34,1 para 38,9 fps a frio, e de 43,2 para 52,0 aquecida [medido] |
| Chamadas WebGL repetidas (49 mil `texParameteri` por quadro no menu) | filtro que só repassa o que mudou | menu de 24,6 para 34,1 fps [medido] |
| O processo de GPU do Chrome crescia 24 MB por segundo, até 5,8 GB | a thread do GS volta ao laço de eventos a cada quadro | estável em 200 a 240 MB [medido] |
| O limitador perdia tempo em todo quadro que atrasava | limite por prazo, com até 4 quadros de folga | dirigindo: de 49 para 59 fps [medido] |
| Ombros do controle não respondiam | códigos `Digit0` a `Digit9` | nitro, freio de mão e marchas funcionam |
| A página rodava na frequência inteira, mesmo com 1/4 escolhido | a partida do jogo apagava a escolha; agora ela é reaplicada | corrida na página: de 45% para 100% [medido] |
| Cada setor de 2 KB do disco era uma chamada à página | leitura em blocos de 128 KB, com os últimos 64 na memória | thread da página ociosa 96% do tempo, contra 72 a 73% [medido] |
| O jogo congelava depois de alguns minutos | detecção de código reescrito (fase B3) | ver `fases/B3/relatorio.md` |

### O que não funcionou
- **Ligar blocos sem juntar módulos:** 33,1 contra 34,1 fps, sem ganho. Milhares de módulos de uma função perdem no cache do processador: num teste sintético com 4 mil blocos, 120 ns por salto, contra 31 ns com os módulos juntados. [medido]
- **Opções de compilação do V8** (`--js-flags`): sem ganho que valesse, e não dá para ligá-las numa página. [medido]
- **Culpar a leitura do disco** pela lentidão da página real: ler em blocos não mudou a velocidade. A causa era a frequência do EE. A leitura em blocos ficou porque alivia a página.
- **Suspeitar do contexto WebGL perdido** como causa do congelamento: voltou a acontecer depois de corrigido o vazamento. A causa era outra.

## Frequência do EE
Com o processador do PS2 na frequência inteira, a corrida fica em 24,8 fps (41%). A 1/4 ela passa de 50. [medido] Os temporizadores e o vídeo continuam em tempo real, então o jogo anda na velocidade certa e desenha menos quadros: de 18 a 23 por segundo dirigindo. A 1/3 são 29, com a velocidade caindo para 92%. [medido] Quantos quadros o jogo desenha num PS2 real: não verificado. É uma troca de fluidez por velocidade. A página deixa escolher.

## Testes
| Teste | Resultado |
|---|---|
| Suíte do CodeGen, `EeTest` e `VuTest`, nativa e web, código final | passaram |
| Teste diferencial nativa contra web | zero diferença em 9,3 milhões de registros [medido] |
| Capturas em quadros fixos contra a B2 | 14 de 14 idênticas |
| `smc.elf` (código que se reescreve) | 24 de 24 |
| Página real, de ponta a ponta: escolher o arquivo, vídeos, menu, teclado, som, salvar, carregar, recarregar a página e carregar de novo, Quick Race, 3 min 36 s de corrida, pausa | passou [medido] |
| Entrar numa prova a partir do menu, 12 vezes seguidas, e de uma prova para outra | passou todas [medido] |
| 8 corridas de 150 s com direção simulada, mais 15 minutos contínuos | nenhum congelamento [medido] |

A tela "Quick Play Brief" pareceu travada num dos testes. Era o piloto simulado, que renovava a ré sem parar e nunca apertava o botão de aceitar. Com um toque limpo, o jogo seguiu. [medido]

Os testes usaram teclado simulado no Chrome sem janela. Ninguém jogou com as mãos, e o som só foi conferido pelo nível do sinal, não de ouvido.

O teste diferencial não cobre a ligação entre blocos, que o rastreio desliga. Ela é coberta pelas capturas, pelo `ExternJumpTest` do CodeGen e pelo jogo.

## Limites conhecidos
- **Menu a 50 a 59%:** as duas threads chegam ao limite, a do EE e VU1 e a do GS. É o alvo das fases B5, B6 e B8. O som falha enquanto a velocidade fica abaixo de 100%.
- **Quedas no começo de cada cena**, por causa da compilação.
- **De 18 a 23 quadros desenhados por segundo** a 1/4 da frequência.
- **O cartão de memória se perde ao recarregar a página.** Os estados salvos ficam.
- **Só foi testado em um computador e no Chrome.** Outros navegadores e celulares: não verificado.
- **Modo carreira, perseguições e disputas longas:** não verificado.

## Rascunhos de PR
**CodeGen: wasm: Chain blocks with tail calls and merge modules**

Blocks jump to each other with `return_call_indirect` through link slots in memory. Each block first gets its own module. Every 64 new functions are merged into one module whose element segment overwrites the same table entries, because thousands of one-function modules miss the CPU caches: 120 ns per jump against 31 ns with 4000 blocks.

**Play!: Link basic blocks on WebAssembly**

Uses the new external jumps. In a race of Need for Speed: Most Wanted, speed went from 34 to 39 fps cold and from 43 to 52 fps warmed up.

**Play!: gs: Give the GS thread its own WebGL context**

The GS thread owns the context on an `OffscreenCanvas` and posts finished frames to the page. It returns to the event loop after each frame. Otherwise Chrome never frees the presented frames, and the GPU process grew by 24 MB per second.

**Play!: Read the disc image in blocks on the web**

Every 2 KB sector took a call to the main thread and a polling wait. The stream now reads 128 KB blocks and keeps the last 64.

**Play!: ui_js: Keep the selected EE frequency scale across boots**

Resetting the VM sets the scale back to 1:1, so a scale selected before booting was lost.

**Play!: Pace frames against deadlines in the frame limiter**

The limiter slept for the rest of each frame and never made up for a late one. It now keeps a deadline, and lets up to 4 late frames catch up. Driving went from 49 to 59 fps.
