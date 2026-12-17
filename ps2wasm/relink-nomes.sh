set -eu
. "$(dirname "${BASH_SOURCE[0]}")/env.sh"
destino="$1"
mkdir -p "$W/builds/$destino"
cd "$W/out/web"
ninja -t commands Source/ui_js/Play.js | tail -1 > "$W/out/link.txt"
python -I - "$W" "$destino" <<'P'
import re,sys
w,d=sys.argv[1:]
s=open(w+'/out/link.txt').read()
s,n=re.subn(r'-o Source[\\/]ui_js[\\/]Play\.js',lambda m:f'--profiling-funcs -o {w}/builds/{d}/Play.js',s)
assert n==1
m=re.search(r'cmd\.exe /C "(.*)"\s*$',s,re.S)
open(w+'/out/link.bat','w').write('@echo off\ncd /d '+(w+'/out/web').replace('/','\\')+'\n'+'\n'.join('call '+p.strip() for p in (m.group(1) if m else s).split('&&') if 'em++' in p)+'\n')
P
cmd //c "$(cygpath -w "$W/out/link.bat")"
