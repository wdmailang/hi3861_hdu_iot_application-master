#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
probe_open.py — READ-ONLY. Does merely OPENING the COM port (CH340 DTR/RTS
transients) reset the board? Captures output after open/close cycles.
"""
import serial, time

PORT = "COM7"
BAUD = 115200

def capture_open(name, dtr=None, rts=None, seconds=6.0):
    print(f"\n=== test: {name} ===")
    s = serial.Serial(PORT, BAUD, timeout=None)
    time.sleep(0.3)
    if dtr is not None:
        s.dtr = dtr
    if rts is not None:
        s.rts = rts
    buf = bytearray()
    s.timeout = 0.15
    dl = time.time() + seconds
    while time.time() < dl:
        n = s.in_waiting
        if n:
            buf += s.read(n)
        else:
            time.sleep(0.02)
    s.timeout = None
    s.close()
    b = bytes(buf)
    print(f"  captured {len(b)}B")
    if b:
        for i in range(0, len(b), 16):
            chunk = b[i:i+16]
            print("   ", " ".join(f"{x:02X}" for x in chunk),
                  " ".join(chr(x) if 32 <= x < 127 else "." for x in chunk))
    if b"Ready to load" in b:
        return "DOWNLOAD"
    if b"OpenHarmony" in b or b"Filesystem" in b or b"wifi init" in b:
        return "NORMAL-BOOT"
    return "SILENT"

if __name__ == "__main__":
    r1 = capture_open("open default (no dtr/rts change)")
    r2 = capture_open("open + dtr=1,rts=0", dtr=True, rts=False)
    r3 = capture_open("open + dtr=0,rts=0", dtr=False, rts=False)
    print("\n=== results:", r1, "/", r2, "/", r3)
