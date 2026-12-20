#!/bin/sh
# Observe the existing supervised monitor, without adding another CAN sender.
set -u
seconds=${1:-28800}
output=${2:-/root/industrial-device-system/soak-$(date -u +%Y%m%dT%H%M%SZ)}
log=/root/industrial-device-system/logs/can-watch.log
case "$seconds" in ''|*[!0-9]*) echo 'seconds must be a positive integer' >&2; exit 2;; esac
if [ "$seconds" -lt 10 ] || [ "$seconds" -gt 604800 ]; then echo 'duration must be 10..604800 seconds' >&2; exit 2; fi
if [ ! -r "$log" ] || ! pidof can_watch >/dev/null; then echo 'supervised monitor must already be running' >&2; exit 1; fi
if ! mkdir "$output"; then echo 'output directory must not already exist' >&2; exit 2; fi
echo RUNNING > "$output/result.txt"
date -u +%Y-%m-%dT%H:%M:%SZ > "$output/start-utc.txt"
ip -details -statistics link show can0 > "$output/can-before.txt" 2>&1 || true
# The last summary supplies baseline counters; new lines follow in real time.
grep ' SUMMARY ' "$log" | tail -1 > "$output/watch.log" || true
grep ' DHT_STATUS ' "$log" | tail -1 >> "$output/watch.log" || true
tail -n 0 -F "$log" >> "$output/watch.log" 2> "$output/tail-errors.log" &
follower=$!
interrupt() {
    kill "$follower" 2>/dev/null || true
    [ -n "${sleeper:-}" ] && kill "$sleeper" 2>/dev/null || true
    echo INTERRUPTED > "$output/result.txt"
    exit 1
}
trap interrupt INT TERM
sleep "$seconds" & sleeper=$!
wait "$sleeper"
kill "$follower" 2>/dev/null || true
wait "$follower" 2>/dev/null || true
ip -details -statistics link show can0 > "$output/can-after.txt" 2>&1 || true
date -u +%Y-%m-%dT%H:%M:%SZ > "$output/end-utc.txt"
counter_line() { awk '/re-started bus-errors/ { getline; print $1,$2,$3,$4,$5,$6; exit }' "$1"; }
before=$(counter_line "$output/can-before.txt")
after=$(counter_line "$output/can-after.txt")
if [ -n "$before" ] && [ "$before" = "$after" ] && grep -q 'can state ERROR-ACTIVE' "$output/can-after.txt" && awk -v seconds="$seconds" '
  / OFFLINE:/ || / CAN_ERROR / || / MCU_TX_REJECTED / || /SUPERVISOR starting can_watch/ { bad=1 }
  / DEVICE_ALARM mask=0x/ && $0 !~ /DEVICE_ALARM mask=0x0 / { bad=1 }
  / DHT_STATUS / {
    delete sensor;
    sn=split($0, sensor_fields, " ");
    for (si=1; si<=sn; ++si) { split(sensor_fields[si], skv, "="); if (length(skv[2])) sensor[skv[1]]=skv[2] }
    if (sensor["status"] != "0") bad=1;
    split("no_response timing checksum", sensor_keys, " ");
    if (!sensor_seen++) for (sj in sensor_keys) sensor_base[sensor_keys[sj]]=sensor[sensor_keys[sj]]+0;
    else for (sj in sensor_keys) if (sensor[sensor_keys[sj]]+0 != sensor_base[sensor_keys[sj]]) bad=1;
  }
  / SUMMARY / {
    delete v;
    n=split($0, fields, " ");
    for (i=1; i<=n; ++i) { split(fields[i], kv, "="); if (length(kv[2])) v[kv[1]]=kv[2] }
    if (v["state"] != "online" || v["fault_mask"] != "0" || v["mcu_tx_rejected"] == "" || v["mcu_tx_rejected"] == "unknown" || v["mcu_tx_expired"] == "" || v["mcu_tx_expired"] == "unknown" || v["mcu_cpu_permille"] == "" || v["mcu_cpu_permille"] == "unknown" ||
        v["mcu_stack_min_words"] == "" || v["mcu_stack_min_words"] == "unknown" || v["mcu_stack_min_words"] < 50 ||
        v["temperature_c"] == "" || v["temperature_c"] == "invalid" || v["humidity_percent"] == "" || v["humidity_percent"] == "invalid") bad=1;
    if (samples++ == 0) {
      split("telemetry sent replies timeouts send_errors heartbeat_errors disconnects recoveries seq_gaps duplicates reordered can_error_frames mcu_tx_rejected mcu_tx_expired mcu_rx_errors mcu_bus_off", keys, " ");
      for (j in keys) base[keys[j]]=v[keys[j]]+0;
    }
    for (j in keys) { if (!(keys[j] in v)) bad=1; last[keys[j]]=v[keys[j]]+0 }
  }
  END {
    if (samples < 2 || bad) exit 1;
    for (j in keys) if (last[keys[j]] < base[keys[j]]) exit 1;
    split("timeouts send_errors heartbeat_errors disconnects recoveries seq_gaps duplicates reordered can_error_frames mcu_tx_rejected mcu_tx_expired mcu_rx_errors mcu_bus_off", errors, " ");
    for (j in errors) if (last[errors[j]] != base[errors[j]]) exit 1;
    expected=seconds-120; if (expected < 0) expected=0;
    if (last["telemetry"]-base["telemetry"] < expected*9 || last["replies"]-base["replies"] < expected*0.95) exit 1;
    exit 0;
  }' "$output/watch.log"; then
    echo PASS > "$output/result.txt"
    exit 0
fi
echo FAIL > "$output/result.txt"
exit 1
