. "$(dirname "${BASH_SOURCE[0]}")/env.sh"; cd "$PESQ"
c=$1; v=$2; n=${3:-10000}; s=${4:-1}
I=$(cat rastros/rnd-$c-$v.idx)
out/nativo-rastro/BlockTrace/BlockTrace.exe random wasm $c rastros/d-$c-$v-n.bin $n $s $v $I
node out/web-rastro/tools/BlockTrace/BlockTrace.js random wasm $c rastros/d-$c-$v-w.bin $n $s $v $I
