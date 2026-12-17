printf '%s\n' "$@" | curl -s --max-time 280 --data-binary @- http://127.0.0.1:${PORTA:-8177}/
