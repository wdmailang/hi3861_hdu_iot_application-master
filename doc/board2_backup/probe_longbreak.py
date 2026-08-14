#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
probe_longbreak.py — READ-ONLY. Hold TX LOW (serial break) for 12s while the
user presses RST, to see if the Hi3861 ROM enters download mode when RX is low
during reset. No flash writes.
"""
import serial, time

PORT = "COM7"
BAUD = 115200

def drain(s):
    s.timeout = 0.05
    while s.in_waiting:
        s.read(s.in_waiting); time.sleep(0.02)
    s.timeout = None

def capture(s, seconds):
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
    drain(s)

    print(">>> SENDING CONTINUOUS BREAK (TX low) for 12 seconds.")
    print(">>>  >>>  >>>  >>>  >>>  PRESS AND RELEASE board RESET NOW.  <<<  <<<  <<<  <<<  <<<")
    s.send_break(12)     # hold TX low for 12s (blocking)
    print(">>> break released. Capturing 8s...")
    b = capture(s, seconds=8.0)
    print(f"captured {len(b)} bytes:")
    for i in range(0, len(b), 16):
        chunk = b[i:i+16]
        hexs = " ".join(f"{x:02X}" for x in chunk)
        asci = "".join(chr(x) if 32 <= x < 127 else "." for x in chunk)
        print(f"  {i:04X}: {hexs:<48} {asci}")
    if b"Ready to load" in b:
        print("\n>>> >>> DOWNLOAD MODE CONFIRMED! RX-low-during-reset is the trigger. <<< <<<")
    elif b and b"OpenHarmony" in b or b"Filesystem" in b or b"wifi init" in b:
        print("\n>>> board booted normally (normal boot, break did not trigger download)")
    else:
        print("\n>>> no download mode observed")
    s.close()

if __name__ == "__main__":
    main()
