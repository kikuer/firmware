#!/usr/bin/env python3
"""On an isolated test bus, reset the app and confirm a bad image is rejected."""
import select
import socket
import struct
import sys
import time

interface = sys.argv[1] if len(sys.argv) > 1 else 'can0'
sock = socket.socket(socket.AF_CAN, socket.SOCK_RAW, socket.CAN_RAW)
sock.bind((interface,))


def send(identifier, data):
    sock.send(struct.pack('=IB3x8s', identifier, 8, data.ljust(8, b'\0')))


def exchange(data, offset=0, tries=15, timeout=1):
    for _ in range(tries):
        send(0x7e4, data)
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if not select.select([sock], [], [], max(0, deadline - time.monotonic()))[0]:
                break
            identifier, _, reply = struct.unpack('=IB3x8s', sock.recv(16))
            if identifier == 0x7e5 and reply[0] == data[0] and int.from_bytes(reply[2:5], 'little') == offset:
                return reply[1]
    raise RuntimeError('bootloader response timed out')


send(0x7e3, b'BOOTUPD1')
if exchange(b'\x01' + struct.pack('<I', 16)) != 0:
    raise RuntimeError('size rejected')
if exchange(b'\x02' + struct.pack('<I', 0x12345678), timeout=15) != 0:
    raise RuntimeError('transfer start rejected')
image = struct.pack('<IIII', 0x20020000, 0x08020009, 0x11223344, 0x55667788)
for position in range(0, len(image), 4):
    if exchange(b'\x03' + position.to_bytes(3, 'little') + image[position:position + 4], position) != 0:
        raise RuntimeError('data rejected')
if exchange(b'\x04', timeout=3) != 1:
    raise RuntimeError('bad CRC was not rejected')
print('Bad CRC rejected; waiting for previous application telemetry...')
deadline = time.monotonic() + 15
while time.monotonic() < deadline:
    if select.select([sock], [], [], max(0, deadline - time.monotonic()))[0]:
        identifier, _, _ = struct.unpack('=IB3x8s', sock.recv(16))
        if identifier == 0x101:
            print('Previous application telemetry resumed.')
            break
else:
    raise RuntimeError('previous application telemetry timed out')
