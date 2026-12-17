. "$(dirname "${BASH_SOURCE[0]}")/env.sh"
cd "$PESQ"
export D=rastros/auto L="${LIMITE:-3000000}"
rm -rf $D; mkdir -p $D
um() {
	elf="$1"; nome=$(echo "${elf#ps2autotests/tests/}" | tr '/' '-'); nome="${nome%.elf}"
	timeout 120 out/nativo-rastro/BlockTrace/BlockTrace.exe elf ps2 "$elf" "$D/$nome.p" "$L" > "$D/$nome.erro" 2>&1 || echo "p: saida $?" >> "$D/$nome.erro"
	timeout 120 out/nativo-rastro/BlockTrace/BlockTrace.exe elf wasm "$elf" "$D/$nome.n" "$L" >> "$D/$nome.erro" 2>&1 || echo "n: saida $?" >> "$D/$nome.erro"
	timeout 300 node out/web-rastro/tools/BlockTrace/BlockTrace.js elf wasm "$elf" "$D/$nome.w" "$L" >> "$D/$nome.erro" 2>&1 || echo "w: saida $?" >> "$D/$nome.erro"
	linha="$nome"
	for m in p n w; do
		q=$(diff --strip-trailing-cr "${elf%.elf}.expected" "$D/$nome.$m.stdout" 2>/dev/null | grep -c '^[<>]')
		linha="$linha|$q"
	done
	r=$(node medidor/comparar-rastros.mjs "$D/$nome.n" "$D/$nome.w" 1 2>&1)
	linha="$linha|$(echo "$r" | grep -oE 'comparados: [0-9]+' | cut -d' ' -f2)|$(echo "$r" | grep -oE 'diferencas: [0-9]+' | cut -d' ' -f2)|$(tr '\n' ' ' < "$D/$nome.erro" | cut -c1-60)"
	echo "$linha"
	rm -f "$D/$nome".{p,n,w}
}
export -f um
echo "teste|linhas erradas nativa ps2|nativa modo wasm|wasm|blocos comparados|blocos diferentes|erros"
find ps2autotests/tests -name "*.elf" | sort | xargs -P 5 -I{} bash -c 'um {}' | sort
