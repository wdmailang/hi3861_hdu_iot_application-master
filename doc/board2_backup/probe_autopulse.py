#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
probe_autopulse.py — READ-ONLY. Pulse every DTR/RTS combination to see if the
board has a CH340 auto-reset/download circuit. No flash writes.
Reports: NORMAL-BOOT (OpenHarmony log) / DOWNLOAD (Ready to load + 'C') / SILENT.
"""
import serial, time

PORT = "COM7"
BAUD = 115200

def capture(s, seconds=2.5):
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

def classify(b):
    if b"Ready to load" in b:
        return "DOWNLOAD"
    t = b.decode('ascii', 'ignore').lower()
    if "openharmony" in t or "filesystem" in t or "wifi init" in t or "product params" in t:
        return "NORMAL-BOOT"
    if "verify boot image" in t or "efuse" in t:
        return "ROM-MESSAGE"
    return "SILENT" if not b else f"OTHER({len(b)}B)"

def main():
    print("Opening", PORT, "@", BAUD)
    s = serial.Serial(PORT, BAUD, timeout=None)
    time.sleep(0.4)
    # drain
    s.timeout = 0.05
    while s.in_waiting: s.read(s.in_waiting); time.sleep(0.02)
    s.timeout = None

    # Steady states (dtr, rts)
    steady = [(True,False),(False,True),(False,False),(True,True)]
    results = {}
    for dtr, rts in steady:
        for pulse_to_opposite in (True, False):
            # Set steady
            s.dtr = dtr; s.rts = rts
            time.sleep(0.25)
            # Pulse BOTH lines either to opposite or to same-inverted for 300ms
            if pulse_to_opposite:
                pd, pr = (not dtr, not rts)
            else:
                pd, pr = (dtr, rts)
            s.dtr = pd; s.rts = pr
            time.sleep(0.30)
            s.dtr = dtr; s.rts = rts
            time.sleep(0.15)
            b = capture(s)
            tag = classify(b)
            key = f"steady(dtr={int(dtr)},rts={int(rts)}) pulse->({int(pd)},{int(pr)})"
            print(f"{key:52s} => {tag}")
            if tag == "DOWNLOAD":
                print("  DOWNLOAD MODE! bytes:", b[:120].hex())
            if tag == "NORMAL-BOOT":
                print("  first:", b[:80])
            results[key] = tag
    s.close()
    print("\n=== summary ===")
    for k, v in results.items():
        print(f"  {k:52s} => {v}")
    if "DOWNLOAD" in results.values():
        print("\n>>> AUTO-DOWNLOAD CIRCUIT WORKS via DTR/RTS")
    elif "NORMAL-BOOT" in results.values():
        print("\n>>> DTR/RTS CAN RESET THE BOARD but BOOT is always high (no BOOT strap control)")
    else:
        print("\n>>> DTR/RTS DO NOTHING on this board (no auto-reset circuit)")

if __name__ == "__main__":
    main()
