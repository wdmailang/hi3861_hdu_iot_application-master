#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
probe_break.py — READ-ONLY. Test whether a serial BREAK (TX held low) during a
manual RST press triggers Hi3861 ROM download mode. No flash writes.
"""
import serial, time

PORT = "COM7"
BAUD = 115200

def capture(s, seconds=6.0):
    s.timeout = 0.15
    buf = bytearray()
    dl = time.time() + seconds
    while time.time() < dl:
        n = s.in_waiting
        if n:
            buf += s.read(n)
        else:
            time.sleep(0.02)
    s.timeout = None
    return bytes(buf)

def main():
    print(f"Opening {PORT} @ {BAUD}")
    s = serial.Serial(PORT, BAUD, timeout=None)
    time.sleep(0.4)
    # drain
    s.timeout = 0.05
    while s.in_waiting: s.read(s.in_waiting); time.sleep(0.02)
    s.timeout = None

    # Test 1: send break, then while holding break ask user to press RST
    print(">>> Test BREAK: sending serial break now. PRESS board RST within 5s...")
    s.send_break(0.3)   # TX held low 300ms
    s.write(b"\x00")    # keep a low byte on the line
    b = capture(s, seconds=5.0)
    s.write(b"\xFF")    # restore high
    print(f"  captured {len(b)}B:", b[:160].hex() if b else "(empty)")
    if b"Ready to load" in b:
        print("  >>> DOWNLOAD MODE via BREAK!")
        return
    if b"OpenHarmony" in b or b"Filesystem" in b or b"wifi init" in b:
        print("  -> normal boot (break did not trigger download)")

    # Test 2: send data pattern before reset (simulate burn tool handshake)
    print(">>> Test 2: sending 0x7E idle pattern then RST press...")
    s.write(b"\x7E" * 32)
    s.flush()
    b = capture(s, seconds=5.0)
    print(f"  captured {len(b)}B:", b[:160].hex() if b else "(empty)")
    if b"Ready to load" in b:
        print("  >>> DOWNLOAD MODE via data pattern!")
        return
    s.close()

if __name__ == "__main__":
    main()
