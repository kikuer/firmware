#!/bin/sh
# Avoid sending monitoring traffic while the MCU is erasing/programming Flash.
set -u
if [ "$#" -ne 2 ]; then echo "Usage: $0 can0 firmware.bin" >&2; exit 2; fi
service=/etc/init.d/S95industrial-can
pidfile=/run/industrial-can-supervisor.pid
was_running=0
if [ -r "$pidfile" ]; then
    pid=$(cat "$pidfile")
    if kill -0 "$pid" 2>/dev/null; then was_running=1; fi
fi
restore_service() {
    if [ "$was_running" -eq 1 ]; then "$service" start || echo 'Failed to restart monitoring service' >&2; fi
}
trap restore_service 0
trap 'exit 1' INT TERM
if [ "$was_running" -eq 1 ]; then
    "$service" stop || exit 1
    # Let the supervisor stop its own child; do not kill unrelated monitors.
    sleep 2
fi
/root/industrial-device-system/can_firmware_update "$1" "$2"
