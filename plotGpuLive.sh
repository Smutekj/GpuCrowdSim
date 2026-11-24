#!/usr/bin/env bash
# gpulive.sh - live rolling plot of a gpuperf.sh log while it is being written
#
# Usage:  ./gpulive.sh log.csv [window_seconds] [refresh_seconds]
# Env:    TERM_GP=qt   (gnuplot terminal: qt, x11, wxt)
# Needs:  gnuplot with an interactive terminal

set -u
LOG="${1:?Usage: $0 log.csv [window_s] [refresh_s]}"
WINDOW="${2:-30}"
REFRESH="${3:-1}"
TERM_GP="${TERM_GP:-qt}"
INTERVAL_MS="${INTERVAL:-100}"
NROWS=$(( WINDOW * 1000 / INTERVAL_MS + 20 ))   # rows to keep (match your log interval)

DATA="$(mktemp /tmp/gpulive.XXXXXX)"
cleanup() { kill "${PREP_PID:-}" 2>/dev/null; rm -f "$DATA" "$DATA.new"; }
trap cleanup EXIT INT TERM

# Same conversion as gpuperf.sh, but time is "seconds before the latest sample"
prepare_tail() {
  tail -n "$NROWS" "$LOG" | awk -F', *' -v win="$WINDOW" '
    function flag(s) { return (s == "Active") ? 1 : 0 }
    NF >= 13 {
      split($1, a, " "); split(a[2], h, ":")
      t = h[1]*3600 + h[2]*60 + h[3]
      if (n && t < prev) off += 86400
      prev = t; n++
      T[n] = t + off
      p = $2; sub(/^P/, "", p)
      L[n] = sprintf("%s,%s,%s,%s,%s,%s,%s,%d,%d,%d,%d,%s", $3,$4,$5,$6,$7,$8,$9,flag($10),flag($11),flag($12),flag($13),p)
    }
    END { for (i = 1; i <= n; i++) if (T[n]-T[i] <= win) printf "%.3f,%s\n", T[i]-T[n], L[i] }'
}

# Background loop: refresh the prepared data file atomically
( while :; do
    prepare_tail > "$DATA.new" 2>/dev/null && mv -f "$DATA.new" "$DATA"
    sleep "$REFRESH"
  done ) &
PREP_PID=$!

# Wait for first data
until [ -s "$DATA" ]; do sleep 0.2; done
echo "First prepared row (t,util,memutil,sm,mem,power,plimit,temp,flags...,pstate):"
head -n 1 "$DATA"

GP="$(mktemp /tmp/gpulive.XXXXXX.gp)"
trap 'kill "${PREP_PID:-}" 2>/dev/null; rm -f "$DATA" "$DATA.new" "$GP"' EXIT INT TERM

cat > "$GP" <<EOF
set datafile separator ","
set datafile missing "N/A"
set grid
set xlabel "seconds ago"
set xrange [-$WINDOW:0]
set multiplot layout 4,1 title "GPU live (last ${WINDOW}s)"

set ylabel "MHz"
set yrange [0:*]
plot "$DATA" using 1:4 with lines lw 2 title "SM clock", \\
     "$DATA" using 1:5 with lines lw 1 title "Mem clock"

set ylabel "Watts"
set yrange [0:*]
plot "$DATA" using 1:6 with lines lw 2 title "Power draw", \\
     "$DATA" using 1:7 with lines lw 1 title "Power limit"

set ylabel "% / C"
set yrange [0:105]
plot "$DATA" using 1:8 with lines lw 2 title "Temp (C)", \\
     "$DATA" using 1:2 with lines lw 1 title "GPU util %", \\
     "$DATA" using 1:3 with lines lw 1 title "Mem util %"

set ylabel "throttle"
set yrange [-0.5:7]
set ytics ("power cap" 0.4, "sw thermal" 2.0, "hw slowdown" 3.6, "hw thermal" 5.2)
plot "$DATA" using 1:(\$9*0.8)      with lines lw 3 notitle, \\
     "$DATA" using 1:(\$10*0.8+1.6) with lines lw 3 notitle, \\
     "$DATA" using 1:(\$11*0.8+3.2) with lines lw 3 notitle, \\
     "$DATA" using 1:(\$12*0.8+4.8) with lines lw 3 notitle

unset multiplot
set ytics auto
pause $REFRESH
reread
EOF

gnuplot -e "set terminal $TERM_GP size 1200,950 noraise" "$GP"