#!/bin/sh
# Follow one Earth world long after life starts, with God Mode.
# Usage: sh afterlife.sh [world] [rules]
cd "$(dirname "$0")" || exit 1
SEED=${1:-1}
RULES=${2:-rules/rules-full.txt}
NAME=$(basename "$RULES" .txt)
DIR="afterlife/earth-$NAME-$SEED"
mkdir -p "$DIR" || exit 1
cc -O3 -std=c99 src/evolve.c -o "$DIR/evolve" -lpthread -lm || exit 1
cp src/dashboard.html src/server.py "$DIR/"
{ cat "$RULES"; echo "afterlife = 20000"; echo "spatial = 2"; echo "earth = 1"; echo "sense = 1"; } > "$DIR/rules.txt"
cd "$DIR" || exit 1
if [ ! -f checkpoint.bin ] && [ -f results.csv ]; then
    rm -f results.csv life.bin life.csv family.txt events.log hijackers.txt moments.csv moment-*.bin cmd.txt
fi
PORT=8738
python3 server.py $PORT >/dev/null 2>&1 &
SERVER=$!
trap 'kill $SERVER 2>/dev/null' EXIT
trap 'exit 0' INT TERM
sleep 1
kill -0 $SERVER 2>/dev/null || { echo "Port $PORT is busy."; exit 1; }
URL="http://127.0.0.1:$PORT/dashboard.html"
echo "Watch here: $URL"
command -v open >/dev/null && open "$URL"
AWAKE=$(command -v caffeinate && echo " -i")
$AWAKE ./evolve rules.txt "$SEED"
[ -f checkpoint.bin ] && exit 0
echo "Finished. Dashboard stays up until Ctrl-C."
wait $SERVER
