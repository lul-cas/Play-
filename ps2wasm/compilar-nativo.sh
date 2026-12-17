set -eu
R="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; W="$(cygpath -m "$R")"
VS="$("/c/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -property installationPath)"
mkdir -p "$R/out"
rastro="$1"; shift
D="$W/out/nativo-$rastro"
cat > "$W/out/nativo.bat" <<B
@echo off
call "$VS\\Common7\\Tools\\VsDevCmd.bat" -arch=amd64 -no_logo
cmake -S "$W/nativo" -B "$D" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_BLOCK_TRACE=$([ "$rastro" = rastro ] && echo ON || echo OFF) > "$D-configure.log" 2>&1 || exit /b 1
cmake --build "$D" --target $* > "$D-build.log" 2>&1 || exit /b 1
B
cmd //c "$(cygpath -w "$R/out/nativo.bat")"
echo ok
