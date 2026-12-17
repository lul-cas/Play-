set -u
R="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; RW="$(cygpath -m "$R")"
export PATH="$R/ps2dev-pkg/dll/mingw32/bin:$PATH"
CC="$R/ps2dev-pkg/ps2dev/ee/bin/mips64r5900el-ps2-elf-gcc.exe"
AS="$R/ps2dev-pkg/ps2dev/dvp/bin/dvp-as.exe"
W="$RW/ps2dev-pkg/ps2dev/ps2sdk"; S="$R/ps2dev-pkg/ps2dev/ps2sdk/samples/draw"
FL="-D_EE -G0 -O2 -I$W/ee/include -I$W/common/include"
LD="-T$W/ee/startup/linkfile -L$W/ee/lib -Wl,-zmax-page-size=128"
for s in cube teapot; do (cd "$S/$s" && "$CC" $FL -I. $LD -o "$RW/elf/$s.elf" $s.c -ldraw -lgraph -lmath3d -lpacket -ldma) 2>&1 | grep -iE 'error|cannot|undefined'; done
cd "$S/vu1" && "$AS" draw_3D.vsm -o "$RW/elf/draw_3D.o" && "$CC" $FL -I. -I"$RW/elf" $LD -o "$RW/elf/vu1.elf" main.c "$RW/elf/draw_3D.o" -ldraw -lgraph -lmath3d -lpacket2 -ldma 2>&1 | grep -iE 'error|cannot|undefined'
"$CC" $FL $LD -o "$RW/elf/smc.elf" "$RW/elf/fontes/smc.c" 2>&1 | grep -iE 'error|cannot|undefined|warning'
