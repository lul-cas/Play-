cd "$(dirname "${BASH_SOURCE[0]}")"
until curl -s http://127.0.0.1:${PORTA:-8177}/ --data "fps 1" 2>/dev/null | grep -q running; do sleep 1; done
bash jogo.sh "ev new Promise(r=>{const i=setInterval(()=>{if(window.discBytes>19000000){clearInterval(i);r(performance.now()-window.t0)}},200)})" "key Enter" "wait 2500" "key Enter" "wait 2500" "key Enter" "wait 4000" "shot m0" "key KeyZ" "wait 5000" "shot m1" "key KeyZ" "wait 5000" "shot m2" "key KeyZ" "wait 9000" "shot m3" "fps 5"
