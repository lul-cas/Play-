set -eu
. "$(dirname "${BASH_SOURCE[0]}")/env.sh"
emcmake cmake -S "$W/.." -B "$W/out/web-rastro" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_PSFPLAYER=OFF -DBUILD_TESTS=OFF -DBUILD_BLOCK_TRACE=ON -DUSE_QT=OFF > "$W/out/web-rastro-configure.log" 2>&1
cmake --build "$W/out/web-rastro" --target BlockTrace > "$W/out/web-rastro-build.log" 2>&1
echo ok
