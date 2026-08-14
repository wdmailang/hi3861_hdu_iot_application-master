#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
probe_download.py — READ-ONLY probe: find the DTR/RTS combo that puts board#2
into Hi3861 ROM download mode. No flash writes, only resets + reads UART.

Detects:
  * "Ready to load" or 0x43 ('C') bytes  -> ROM download mode (YMODEM invite)
  * OpenHarmony boot log                  -> normal boot (BOOT strapped high)
"""
import serial, time, sys

PORT = "COM7"
BAUD = 115200

def drain(s):
    s.timeout = 0.05
    while s.in_waiting:
        s.read(s.in_waiting)
        time.sleep(0.05)
    s.timeout = None

def capture(s, seconds=1.6):
    s.timeout = 0.2
    buf = bytearray()
    deadline = time.time() + seconds
    while time.time() < deadline:
        n = s.in_waiting
        if n:
            chunk = s.read(n)
            buf.extend(chunk)
        else:
            time.sleep(0.02)
    s.timeout = None
    return bytes(buf)

def classify(b):
    if b"Ready to load" in b:
        return "DOWNLOAD-READY"
    if b"\x43" in b or b"C" in b:
        # 'C' is YMODEM receiver invite; also normal logs contain 'C' sometimes.
        if b"Ready to load" in b:
            return "DOWNLOAD-READY"
    low = b.lower()
    if b"openharmony" in low or b"boot" in low or b"welcome" in low or len(b) > 40:
        return "NORMAL-BOOT"
    return "SILENT"

def pulse_combos(s):
    """Try DTR/RTS combos; pulse RST via the DTR/RTS lines, capture output."""
    # (dtr,rts) pair meaning: pyserial dtr/rts set to True/False
    combos = [
        # name, dtr, rts
        ("DTR1/RTS0", True,  False),
        ("DTR0/RTS1", False, True),
        ("DTR0/RTS0", False, False),
        ("DTR1/RTS1", True,  True),
    ]
    for name, dtr, rts in combos:
        print(f"\n=== combo {name} (dtr={dtr} rts={rts}) ===")
        # hold reset: set RST-assert state, then release to trigger boot
        # We toggle the line we think is RST. To cover polarity, try both:
        # approach A: set dtr/rts, then clear dtr, then set both
        drain(s)
        s.dtr = dtr; s.rts = rts
        time.sleep(0.15)
        # pulse: toggle both off then on for ~80ms -> covers both polarities
        s.dtr = not dtr; s.rts = not rts
        time.sleep(0.08)
        s.dtr = dtr; s.rts = rts
        time.sleep(0.15)
        b = capture(s)
        tag = classify(b)
        print(f"  -> {tag}  ({len(b)} bytes)")
        if b:
            print("  data:", b[:200])
        if tag == "DOWNLOAD-READY":
            return name, dtr, rts
    return None, None, None

def main():
    print("Opening", PORT, "@", BAUD)
    s = serial.Serial(PORT, BAUD, timeout=None)
    time.sleep(0.3)
    drain(s)
    name, dtr, rts = pulse_combos(s)
    if name:
        print(f"\nSUCCESS: download mode via {name}. Keep dtr={dtr} rts={rts}.")
    else:
        print("\nNo auto-trigger detected. Board likely needs MANUAL reset press")
        print("while DTR/RTS hold BOOT low. Trying combos with manual reset...")
        for name, dtr, rts in [("DTR1/RTS0", True, False),
                                ("DTR0/RTS1", False, True)]:
            drain(s)
            s.dtr = dtr; s.rts = rts
            print(f"\n>>> Set {name} (dtr={dtr} rts={rts}). NOW press board RESET button...")
            for attempt in range(3):
                time.sleep(1.0)
                b = capture(s, seconds=1.0)
                tag = classify(b)
                print(f"  wait{attempt+1}: {tag} ({len(b)}B) {b[:120] if b else ''}")
                if tag == "DOWNLOAD-READY":
                    return
    s.close()

if __name__ == "__main__":
    main()
