#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
probe_manual.py — hold a DTR/RTS combo, user presses RST, capture ROM output.
READ-ONLY: only opens the port and reads UART. No flash writes.
"""
import serial, time, sys

PORT = "COM7"
BAUD = 115200

def capture(s, seconds=5.0):
    s.timeout = 0.2
    buf = bytearray()
    deadline = time.time() + seconds
    while time.time() < deadline:
        n = s.in_waiting
        if n:
            buf.extend(s.read(n))
        else:
            time.sleep(0.02)
    s.timeout = None
    return bytes(buf)

def main():
    dtr = (sys.argv[1] == "1") if len(sys.argv) > 1 else True
    rts = (sys.argv[2] == "1") if len(sys.argv) > 2 else False
    print(f"Opening {PORT} @ {BAUD}, holding dtr={dtr} rts={rts}")
    s = serial.Serial(PORT, BAUD, timeout=None)
    time.sleep(0.3)
    # drain any stale
    s.timeout = 0.05
    while s.in_waiting:
        s.read(s.in_waiting); time.sleep(0.05)
    s.timeout = None
    s.dtr = dtr
    s.rts = rts
    print(f">>> dtr={dtr} rts={rts} held. NOW press board RESET button...")
    b = capture(s, seconds=8.0)
    print(f"Captured {len(b)} bytes in 8s:")
    # print hex + ascii
    for i in range(0, len(b), 16):
        chunk = b[i:i+16]
        hexs = " ".join(f"{x:02X}" for x in chunk)
        asci = "".join(chr(x) if 32 <= x < 127 else "." for x in chunk)
        print(f"  {i:04X}: {hexs:<48} {asci}")
    if b"Ready to load" in b:
        print("\n>>> DOWNLOAD MODE CONFIRMED (Ready to load at 0x10A000)")
    elif b"\x43" in b and len(b) < 200:
        print("\n>>> DOWNLOAD MODE CONFIRMED (YMODEM 'C' invites)")
    else:
        print("\n>>> not download mode")
    s.close()

if __name__ == "__main__":
    main()
