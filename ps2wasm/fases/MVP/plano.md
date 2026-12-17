# MVP: Need for Speed: Most Wanted no navegador

## Objetivo
Abrir um jogo comercial numa página, a partir de uma cópia própria, com imagem, som, teclado e velocidade suficiente para dirigir.

## Abordagem
1. Extrair a imagem do disco para `jogo/`, sem alterar o original.
2. Abrir na build `b2`, chegar ao menu e a uma corrida, e gravar um estado em cada ponto para medir sempre a mesma cena.
3. Atacar, um por vez, o maior custo que o perfil mostrar.
4. Entregar uma página em que a pessoa escolhe o próprio arquivo.

## Arquivos envolvidos
- Play!: `Source/ui_js/`, `Source/PS2VM.cpp`, `Source/BasicBlock.cpp`.
- CodeGen: `Jitter_CodeGen_Wasm`, `WasmModuleBuilder`, `MemoryFunction`.
- Fora dos repositórios: `mvp/` (página e servidor) e `medidor/`.

## Riscos
- Os defeitos que só um jogo comercial mostra, como código que reescreve a si mesmo (B3).
- Diferenças de arredondamento entre o wasm e o PS2 (ver `fases/B2/relatorio.md`).

## Medição
- `medidor/corrida.mjs`: carrega o estado da corrida e mede 300 quadros a partir do mesmo ponto, com o limitador desligado.
- `medidor/dirigir.mjs`: dirige com o limitador ligado, como uma pessoa faria.
- `medidor/mvp.mjs`: abre a página final e passa por arquivo, teclado, som, salvar e carregar.
