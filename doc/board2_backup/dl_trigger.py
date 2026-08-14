#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
dl_trigger.py — READ-ONLY trigger test for board #2 (COM7).
Holds TX LOW (continuous serial break) for a long window while the user presses
RST, and captures everything the chip sends. If the ROM enters download mode we
see "Ready to load". No flash writes, ever.

Also logs a trailing normal-boot check: after the window, releases the line and
keeps capturing in case the ROM boots into OpenHarmony (which would tell us the
break did NOT trigger download mode).
"""
import serial, time, sys

PORT = "COM7"
BAUD = 115200
WINDOW = 65  # seconds TX is held low

def hold_break(s, on):
    """Hold TX low continuously via SetCommBreak / ClearCommBreak."""
    try:
        from serial import win32
        if on:
            win32.SetCommBreak(s._port_handle)
        else:
            win32.ClearCommBreak(s._port_handle)
        return True
    except Exception as e:
        return None  # method unavailable -> fallback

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

def dump(b, limit=3000):
    out = []
    for i in range(0, min(len(b), limit), 16):
        chunk = b[i:i+16]
        hexs = " ".join(f"{x:02X}" for x in chunk)
        asci = "".join(chr(x) if 32 <= x < 127 else "." for x in chunk)
        out.append(f"  {i:04X}: {hexs:<48} {asci}")
    if len(b) > limit:
        out.append(f"  ... ({len(b)} bytes total)")
    return "\n".join(out)

def main():
    print(f"Opening {PORT} @ {BAUD}")
    s = serial.Serial(PORT, BAUD, timeout=None)
    time.sleep(0.4)
    s.timeout = 0.05
    while s.in_waiting: s.read(s.in_waiting); time.sleep(0.02)
    s.timeout = None

    print("=" * 70)
    print(">>> HOLDING TX LOW (continuous BREAK) for the next %d seconds." % WINDOW)
    print(">>>  ***** NOW, DURING THIS WINDOW, PRESS THE BOARD RESET BUTTON ONCE *****")
    print(">>>  (按一下板子上的 RESET 键，然后松开)")
    print("=" * 70)

    held = hold_break(s, True)
    if held is None:
        print("(SetCommBreak unavailable; falling back to send_break pulses)")
        # fallback: 1s break + 0.3s read, loop
        deadline = time.time() + WINDOW
        buf = bytearray()
        s.timeout = 0.1
        while time.time() < deadline:
            s.send_break(1.0)
            n = s.in_waiting
            if n: buf += s.read(n)
            time.sleep(0.3)
        s.timeout = None
        b = bytes(buf)
    else:
        b = capture(s, WINDOW)
        print(">>> releasing break (TX back to idle high)...")
        hold_break(s, False)

    # drain any stragglers
    s.timeout = 0.2
    extra = s.read(s.in_waiting) if s.in_waiting else b""
    b = b + extra

    print(f"\ncaptured {len(b)} bytes during break window:")
    print(dump(b))

    if b"Ready to load" in b or b"0x10A000" in b:
        print("\n>>> >>> DOWNLOAD MODE CONFIRMED: RX-low-during-reset IS the trigger! <<< <<<")
        print(">>> Next step: run the full dump (loader YMODEM upload + CMD_UL_DATA read).")
    elif b"OpenHarmony" in b or b"ready to OS" in b or b"FileSystem" in b:
        print("\n>>> board BOOTED NORMALLY (RX-low during reset does NOT trigger download)")
    else:
        print("\n>>> nothing meaningful captured (no reset press? or silent)")

    # Post-window: 8s normal capture to see if a late press boots normally
    print("\n--- post-window 8s capture (line released) ---")
    b2 = capture(s, 8.0)
    print(f"captured {len(b2)} bytes:")
    print(dump(b2))
    if b2 and (b"OpenHarmony" in b2 or b"ready to OS" in b2):
        print(">>> (late reset pressed -> normal boot)")
    s.close()

if __name__ == "__main__":
    main()
