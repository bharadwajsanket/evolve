#!/bin/sh
# Builds, opens the dashboard, runs the multi-rule experiment in ./runs/.
# Ctrl-C stops everything; run it again to continue where you left off.
cd "$(dirname "$0")" || exit 1
mkdir -p runs || exit 1
cc -O3 -std=c99 src/evolve.c -o runs/evolve -lpthread -lm || exit 1
cp src/dashboard.html src/server.py runs/
cd runs || exit 1
PORT=8737
python3 server.py $PORT >/dev/null 2>&1 &
SERVER=$!
trap 'kill $SERVER 2>/dev/null' EXIT
trap 'exit 0' INT TERM
sleep 1
kill -0 $SERVER 2>/dev/null || { echo "Port $PORT is busy. Is E.V.O.L.V.E already running?"; exit 1; }
URL="http://127.0.0.1:$PORT/dashboard.html"
echo "Watch here: $URL"
command -v open >/dev/null && open "$URL"
AWAKE=$(command -v caffeinate && echo " -i")
for seed in $(seq 1 20); do
    for r in ../rules/rules-*.txt; do
        $AWAKE ./evolve "$r" "$seed" || exit 1
        [ -f checkpoint.bin ] && exit 0
    done
done
echo "All universes done. Dashboard stays up until Ctrl-C."
wait $SERVER
