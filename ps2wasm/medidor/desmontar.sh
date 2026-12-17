R="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
export PATH="$R/ps2dev-pkg/dll/mingw32/bin:$PATH"
"$R/ps2dev-pkg/ps2dev/ee/bin/mips64r5900el-ps2-elf-objdump.exe" -D -b binary -m mips:5900 -EL --start-address=$2 --stop-address=$3 "$1" | tail -n +8
