#!/bin/bash
# Compila per PC e tablet insieme e dice con certezza com'e' andata; se va bene aggiorna tablet/buddy
cd "$(dirname "$0")"
./compila.sh pc >/tmp/cp 2>&1 & A=$!; ./compila.sh tablet >/tmp/ct 2>&1 & B=$!
wait $A; a=$?; wait $B; b=$?; echo "pc $a, tablet $b"
[ $a = 0 ] || { grep -n "rror" -A5 /tmp/cp | head -40; exit 1; }
[ $b = 0 ] || { grep -n "rror" -A5 /tmp/ct | head -40; exit 1; }
cp /opt/zl10/app/tablet/buddy tablet/buddy
