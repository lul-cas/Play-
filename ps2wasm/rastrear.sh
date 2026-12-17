. "$(dirname "${BASH_SOURCE[0]}")/env.sh"
cd "$PESQ"
nome="$1"; shift
N=out/nativo-rastro/BlockTrace/BlockTrace.exe; W=out/web-rastro/tools/BlockTrace/BlockTrace.js
modo="$1"; shift
saida=rastros/$nome
if [ "$modo" = elf ]; then a="elf wasm $1"; else a="random wasm $1"; fi
shift
$N $a $saida-nativo.bin "$@" || echo "nativo saiu com erro"
node $W $a $saida-wasm.bin "$@" 2>&1 | cut -c1-200 | grep -v "^var Module"
node medidor/comparar-rastros.mjs $saida-nativo.bin $saida-wasm.bin
