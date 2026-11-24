#!/usr/bin/env bash
# gpuperf.sh - log and plot NVIDIA GPU performance (clocks, power, temp, throttle reasons)
#
# Usage:
#   ./gpuperf.sh log  [out.csv] [interval_ms]     # log until Ctrl+C, then plot
#   ./gpuperf.sh run  [out.csv] -- ./mysim args   # log while a command runs, then plot
#   ./gpuperf.sh plot out.csv                     # plot an existing log
#
# Env: GPU=0 (gpu index), INTERVAL=100 (ms)
# Needs: nvidia-smi, awk, gnuplot (for plotting)
 
set -u
GPU="${GPU:-0}"
INTERVAL="${INTERVAL:-100}"
 
# Driver renamed "throttle_reasons" to "event_reasons" in newer versions
if nvidia-smi --help-query-gpu 2>/dev/null | grep -q "clocks_event_reasons"; then
  R="clocks_event_reasons"
else
  R="clocks_throttle_reasons"
fi
 
FIELDS="timestamp,pstate,utilization.gpu,utilization.memory,clocks.sm,clocks.mem,power.draw,power.limit,temperature.gpu,$R.sw_power_cap,$R.sw_thermal_slowdown,$R.hw_slowdown,$R.hw_thermal_slowdown"
 
start_logger() {
  local out="$1"
  nvidia-smi -i "$GPU" --query-gpu="$FIELDS" --format=csv,noheader,nounits -lms "$INTERVAL" > "$out" &
  LOGGER_PID=$!
}
 
stop_logger() {
  [ -n "${LOGGER_PID:-}" ] && kill "$LOGGER_PID" 2>/dev/null && wait "$LOGGER_PID" 2>/dev/null
  LOGGER_PID=""
}
 
# Convert raw nvidia-smi CSV to: t,util,memutil,sm,mem,power,plimit,temp,pwrcap,thermal,hwslow,hwthermal,pstate
prepare() {
  awk -F', *' '
    function flag(s) { return (s == "Active") ? 1 : 0 }
    NF >= 13 {
      split($1, a, " "); split(a[2], h, ":")
      t = h[1]*3600 + h[2]*60 + h[3]
      if (!started) { t0 = t; prev = t; started = 1 }
      if (t < prev) off += 86400          # crossed midnight
      prev = t
      p = $2; sub(/^P/, "", p)
      printf "%.3f,%s,%s,%s,%s,%s,%s,%s,%d,%d,%d,%d,%s\n", t + off - t0, $3, $4, $5, $6, $7, $8, $9, flag($10), flag($11), flag($12), flag($13), p
    }' "$1"
}
 
summary() {
  awk -F, '
    { n++; sm=$4; if (n==1 || sm<min) min=sm; if (sm>max) max=sm; sum+=sm
      pw+=$10; th+=$11; hw+=$12; ht+=$13; if ($6!="" && $6+0>pmax) pmax=$6+0; if ($8+0>tmax) tmax=$8+0 }
    END { if (!n) { print "No samples."; exit }
      printf "\nSamples: %d\n", n
      printf "SM clock MHz: min %d / mean %.0f / max %d\n", min, sum/n, max
      printf "Max power: %.1f W, max temp: %d C\n", pmax, tmax
      printf "Time throttled: power cap %.1f%%, thermal(sw) %.1f%%, hw slowdown %.1f%%, hw thermal %.1f%%\n",
             100*pw/n, 100*th/n, 100*hw/n, 100*ht/n }' "$1"
}
 
plot() {
  local raw="$1"
  [ -s "$raw" ] || { echo "Log file empty or missing: $raw" >&2; exit 1; }
  local data="${raw%.csv}.prepared.csv"
  local png="${raw%.csv}.png"
  prepare "$raw" > "$data"
  summary "$data"
 
  if ! command -v gnuplot >/dev/null; then
    echo "gnuplot not found - install it to get the PNG (data is in $data)" >&2
    return
  fi
 
  gnuplot <<EOF
set terminal pngcairo size 1400,1100 font "sans,10"
set output "$png"
set datafile separator ","
set grid
set xlabel "time (s)"
set multiplot layout 4,1 title "GPU performance: $raw" font ",13"
 
set ylabel "MHz"
set yrange [0:*]
plot "$data" using 1:4 with lines lw 2 title "SM clock", \
     "$data" using 1:5 with lines lw 1 title "Mem clock"
 
set ylabel "Watts"
plot "$data" using 1:6 with lines lw 2 title "Power draw", \
     "$data" using 1:7 with lines lw 1 dt 2 title "Power limit"
 
set ylabel "% / C"
set yrange [0:105]
plot "$data" using 1:8 with lines lw 2 title "Temp (C)", \
     "$data" using 1:2 with lines lw 1 title "GPU util %", \
     "$data" using 1:3 with lines lw 1 title "Mem util %"
 
set ylabel "throttle flags"
set yrange [-0.5:7]
set ytics ("power cap" 0.4, "sw thermal" 2.0, "hw slowdown" 3.6, "hw thermal" 5.2)
plot "$data" using 1:(\$9*0.8)  with filledcurves y1=0 title "" lc rgb "#d95f02", \
     "$data" using 1:(\$10*0.8+1.6) with lines lw 3 title "" lc rgb "#e7298a", \
     "$data" using 1:(\$11*0.8+3.2) with lines lw 3 title "" lc rgb "#7570b3", \
     "$data" using 1:(\$12*0.8+4.8) with lines lw 3 title "" lc rgb "#e6ab02"
unset multiplot
EOF
  echo "Plot saved: $png"
}
 
cmd="${1:-}"
case "$cmd" in
  log)
    out="${2:-gpulog_$(date +%Y%m%d_%H%M%S).csv}"
    [ -n "${3:-}" ] && INTERVAL="$3"
    trap 'stop_logger; plot "$out"; exit 0' INT TERM
    echo "Logging every ${INTERVAL} ms to $out (Ctrl+C to stop and plot)"
    start_logger "$out"
    wait "$LOGGER_PID"
    ;;
  run)
    shift
    out="gpulog_$(date +%Y%m%d_%H%M%S).csv"
    if [ "${1:-}" != "--" ] && [ -n "${1:-}" ]; then out="$1"; shift; fi
    [ "${1:-}" = "--" ] && shift
    [ $# -gt 0 ] || { echo "Usage: $0 run [out.csv] -- command args" >&2; exit 1; }
    trap 'stop_logger' EXIT
    start_logger "$out"
    sleep 0.5            # let the logger spin up
    "$@"
    stop_logger
    trap - EXIT
    plot "$out"
    ;;
  plot)
    [ -n "${2:-}" ] || { echo "Usage: $0 plot out.csv" >&2; exit 1; }
    plot "$2"
    ;;
  *)
    sed -n '2,11p' "$0" | sed 's/^# \{0,1\}//'
    exit 1
    ;;
esac

