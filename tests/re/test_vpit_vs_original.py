#!/usr/bin/env python3
"""Differenztest: virtueller PIT (core/vtime.cpp) gegen die Zähler-ISR XP01 29C8:0A3F (Unicorn).

Startzustand wie nach timer_init/timer_set_counters (Reste 0, 1/10-Teiler 10). Je Periode
werden N IRQs im Original ausgeführt (Aufruf der ISR mit IRET-Rahmen) und der Zählerblock
sowie die BIOS-Ticks nach jedem IRQ mit build/bifi_probe verglichen.
Aufruf: python3 tests/re/test_vpit_vs_original.py
"""
import os
import struct
import subprocess
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
sys.path.insert(0, os.path.join(ROOT, "tools", "re"))
from emu import Emu  # noqa: E402

TSEG = 0x29C8


def run(period, irqs):
    emu = Emu(os.path.join(ROOT, "re/private/unpacked/xp01.unp.exe"), dgroup=0x350A)
    block = emu.alloc(32)
    bios = emu.alloc(16)
    # alter INT 8 (CS:008A): Stub "push ds; mov ds,bios; add [0],1; adc [2],0; pop ds; iret"
    code = bytes([0x1E, 0xB8]) + struct.pack("<H", bios) + bytes([0x8E, 0xD8,      # push ds; mov ax,bios; mov ds,ax
              0x83, 0x06, 0x00, 0x00, 0x01,                                         # add word [0],1
              0x83, 0x16, 0x02, 0x00, 0x00,                                         # adc word [2],0
              0x1F, 0xCF])                                                          # pop ds; iret
    stubseg = emu.alloc(len(code))
    emu.write(stubseg, 0, code)
    w = lambda off, v: emu.write(TSEG, off, struct.pack("<H", v))
    w(0x96, period)
    w(0xDE, 0)
    w(0xE0, block)
    for off in (0xE4, 0xE6, 0xE8, 0xEA):
        w(off, 0)
    emu.write(TSEG, 0xEC, b"\x0a")
    w(0x8A, 0)
    w(0x8C, stubseg)
    out = []
    for _ in range(irqs):
        emu.call_far(TSEG, 0x0A3F, [0x0202])  # IRET frame: IP, CS (sentinel), FLAGS
        c = struct.unpack("<12H", emu.read(block, 0, 24))
        b = struct.unpack("<I", emu.read(bios, 0, 4))[0]
        out.append("".join("%04x" % v for v in c) + " %d" % b)
    return out


def main():
    bad = 0
    for period, irqs in ((0x0952, 3000), (0x1000, 1500), (0x0300, 3000), (0xFFFF, 300), (0x2E9A, 500)):
        ref = run(period, irqs)
        got = subprocess.run([os.path.join(ROOT, "build/bifi_probe"), "vpit", str(period), str(irqs)],
                             capture_output=True, text=True, check=True).stdout.split("\n")
        diff = [i for i in range(irqs) if ref[i] != got[i]]
        bad += len(diff)
        print("Periode %04X: %d IRQs, %d Abweichungen" % (period, irqs, len(diff)))
        for i in diff[:3]:
            print("  IRQ %d: Original %s / Port %s" % (i, ref[i], got[i]))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
