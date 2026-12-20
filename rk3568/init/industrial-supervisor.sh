#!/bin/sh
# BusyBox-compatible supervisor: restores can0 and restarts the monitoring process.
set -u
APP_DIR=/root/industrial-device-system
LOG_DIR="$APP_DIR/logs"
LOG="$LOG_DIR/can-watch.log"
child=''
mkdir -p "$LOG_DIR"
log() { printf '%s SUPERVISOR %s\n' "$(date -u +%Y-%m-%dT%H:%M:%SZ)" "$*" >> "$LOG"; }
cleanup() {
    if [ -n "$child" ]; then kill "$child" 2>/dev/null || true; wait "$child" 2>/dev/null || true; fi
    log 'stopped'
    exit 0
}
trap cleanup INT TERM
log 'started'
while :; do
    if [ -r /sys/class/net/can0/flags ]; then
        flags=$(cat /sys/class/net/can0/flags)
        if [ $((flags & 1)) -eq 0 ]; then
            if ip link set can0 type can bitrate 500000 restart-ms 100 && ip link set can0 up; then
                log 'can0 enabled at 500000 bit/s'
            else
                log 'can0 enable failed; retrying'
            fi
        fi
    fi
    if [ -z "$child" ] || ! kill -0 "$child" 2>/dev/null; then
        if [ -n "$child" ]; then wait "$child" 2>/dev/null || true; fi
        if [ -x "$APP_DIR/can_watch" ]; then
            log 'starting can_watch'
            "$APP_DIR/can_watch" --interface can0 --report-seconds 60 >> "$LOG" 2>&1 &
            child=$!
        else
            log 'can_watch missing; retrying'
            child=''
        fi
    fi
    if [ -f "$LOG" ] && [ "$(wc -c < "$LOG")" -gt 1048576 ]; then
        # The monitor opens with O_APPEND; copy-truncate bounds disk usage.
        cp "$LOG" "$LOG.1" && : > "$LOG"
        log 'rotated; a few concurrent log lines may be lost'
    fi
    sleep 5 & wait $! || true
done
