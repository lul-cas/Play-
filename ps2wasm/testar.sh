cd "$(dirname "${BASH_SOURCE[0]}")"
[ "${1:-}" = so-web ] || { bash compilar-nativo.sh rastro EeTest VuTest CodeGenTestSuite 2>/dev/null || { grep -hE "error|FAILED" out/nativo-rastro-build.log | cut -c1-220 | head -8; echo 'BUILD NATIVA FALHOU'; exit 1; }; }
. ./env.sh || exit 1
cmake --build out/web --target CodeGenTestSuite EeTest VuTest > out/web-build.log 2>&1 || { grep -E "error" out/web-build.log | cut -c1-220 | head -8; echo 'BUILD WEB FALHOU'; exit 1; }
if [ "${1:-}" != so-web ]; then
	for t in EeTest VuTest CodeGenTestSuite; do
		echo "== nativo $t"
		"$(find out/nativo-rastro -name "$t.exe" | head -1)" 2>&1 | cut -c1-200 | tail -4
		echo "saida ${PIPESTATUS[0]}"
	done
fi
echo "== wasm CodeGenTestSuite"; bash testar-codegen.sh 2>&1 | cut -c1-200 | tail -3
for t in EeTest VuTest; do
	echo "== wasm $t"
	(cd "out/web/tools/$t" && node "$t.js" 2>&1 | cut -c1-200 | head -4; echo "saida ${PIPESTATUS[0]}")
done
