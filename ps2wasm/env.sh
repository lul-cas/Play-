export PESQ="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export W="$(cygpath -m "$PESQ" 2>/dev/null || echo "$PESQ")"
export EM_CACHE="$PESQ/em_cache"
export PATH="$PESQ/tools/venv/Scripts:$PESQ/tools/venv/bin:$PATH"
[ -f "$PESQ/emsdk/emsdk_env.sh" ] || { echo "Falta emsdk/. Veja 'Building' no README.md." >&2; return 1; }
mkdir -p "$PESQ/out"
source "$PESQ/emsdk/emsdk_env.sh" >/dev/null 2>&1
