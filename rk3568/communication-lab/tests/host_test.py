#!/usr/bin/env python3
"""Host-only tests; no real serial port or board is accessed."""
import os
import pathlib
import select
import subprocess
import tempfile
import threading

ROOT = pathlib.Path(__file__).resolve().parents[1]


def serial_case(exe, corrupt):
    master, slave = os.openpty()
    path = os.ttyname(slave)
    failures = []

    def echo():
        try:
            ready, _, _ = select.select([master], [], [], 5)
            if not ready:
                raise AssertionError("no UART test output")
            data = os.read(master, 128)
            os.write(master, (b"X" + data[1:]) if corrupt else data)
        except Exception as exc:
            failures.append(exc)

    thread = threading.Thread(target=echo)
    thread.start()
    result = subprocess.run([str(exe), path], capture_output=True, text=True, timeout=6)
    thread.join(timeout=6)
    os.close(master)
    os.close(slave)
    assert not thread.is_alive() and not failures, failures
    assert result.returncode == (1 if corrupt else 0), (result.stdout, result.stderr)


def main():
    with tempfile.TemporaryDirectory() as tmp:
        target = pathlib.Path(tmp)
        for name in ("uart_loop", "spi_loop", "sh3001_read", "can_observe"):
            subprocess.run(["cc", "-O2", "-std=c11", "-Wall", "-Wextra", "-Wpedantic", "-Werror",
                            str(ROOT / "apps" / (name + ".c")), "-o", str(target / name)], check=True)
        serial_case(target / "uart_loop", False)
        serial_case(target / "uart_loop", True)
        assert subprocess.run([str(target / "spi_loop"), "/dev/null"], capture_output=True).returncode == 1
        sensor = target / "sensor"
        sensor.write_text("X=25 Y=10 Z=60\n")
        result = subprocess.run([str(target / "sh3001_read"), str(sensor)], capture_output=True, text=True)
        assert result.returncode == 0 and "X=25 Y=10 Z=60" in result.stdout
        assert subprocess.run([str(target / "can_observe"), "does-not-exist"], capture_output=True).returncode != 0
    print("host tests passed: UART PTY success/mismatch; SPI short read; sensor text; CAN missing interface")


if __name__ == "__main__":
    main()
