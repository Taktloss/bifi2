#!/usr/bin/env python3
"""Differenztest: Helligkeitsrampen (gfx/palette.cpp) gegen XP01 12AF:01A0 pal_ramp_build.

Für alle Startwerte 0..63 und n 1..64 wird Rampe 0 im emulierten Original gebaut und die
Tabelle (12AF CS:00A0, 64 Byte) mit build/bifi_probe verglichen.
Aufruf: python3 tests/re/test_palette_vs_original.py
"""
import os
import subprocess
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
sys.path.insert(0, os.path.join(ROOT, "tools", "re"))
from emu import Emu  # noqa: E402


def main():
    emu = Emu(os.path.join(ROOT, "re/private/unpacked/xp01.unp.exe"), dgroup=0x350A)
    got = subprocess.run([os.path.join(ROOT, "build/bifi_probe"), "ramps"], capture_output=True,
                         text=True, check=True).stdout.split()
    bad = 0
    k = 0
    for start in range(64):
        for n in range(1, 65):
            emu.call_far(0x12AF, 0x01A0, [0, start, n])
            ref = emu.read(0x12AF, 0x00A0, 64).hex()
            if ref != got[k]:
                bad += 1
                if bad <= 5:
                    print("start %d n %d: Original %s, Port %s" % (start, n, ref, got[k]))
            k += 1
    print("%d Rampen, %d Abweichungen" % (k, bad))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
