set -eu
. "$(dirname "${BASH_SOURCE[0]}")/env.sh"
destino="$1"
emcmake cmake -S "$W/.." -B "$W/out/web" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_PSFPLAYER=ON -DBUILD_TESTS=ON -DUSE_QT=OFF > "$W/out/web-configure.log" 2>&1
cmake --build "$W/out/web" --target Play PsfPlayer CodeGenTestSuite EeTest VuTest > "$W/out/web-build.log" 2>&1
mkdir -p "$W/builds/$destino"
cp "$W/out/web/Source/ui_js/Play.js" "$W/out/web/Source/ui_js/Play.wasm" "$W/builds/$destino/"
echo ok
