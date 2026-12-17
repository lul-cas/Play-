set -e
. "$(dirname "${BASH_SOURCE[0]}")/env.sh"
D="$PESQ/out/web/Source/ui_js/Source/CodeGen"
cp "$D/CodeGenTestSuite.js" "$D/CodeGenTestSuite.cjs"
cd "$D" && node -e 'require("./CodeGenTestSuite.cjs")().then(()=>console.log(process.exitCode?"FALHOU":"suite CodeGen passou"),e=>{console.log("FALHOU",e);process.exit(1)})'
