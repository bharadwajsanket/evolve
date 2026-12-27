#!/bin/sh
# Leaderboard: which physics gives birth most often? Safe to run any time.
CSV=${1:-runs/results.csv}
[ -f "$CSV" ] || [ -f results.csv ] && [ ! -f "$CSV" ] && CSV=results.csv
[ -f "$CSV" ] || { echo "no results yet"; exit 0; }
awk -F'",' '{
    ops = substr($1, 2); split($2, v, ",")
    run[ops]++
    if (v[4] >= 0) { born[ops]++; sum[ops] += v[4] }
}
END {
    for (o in run)
        printf "%d %-16s %3d of %-3d alive   mean birth epoch %s\n",
               100 * born[o] / run[o], o, born[o], run[o],
               born[o] ? int(sum[o] / born[o]) : "-"
}' "$CSV" | sort -rn | awk '{ $1 = sprintf("%3d%%", $1); print }' OFS=' '
