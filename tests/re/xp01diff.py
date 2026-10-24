#!/usr/bin/env python3
"""Gemeinsamer Prüfstand: XP01-Funktion im emulierten Original und im Port auf demselben
Speicherabbild ausführen und den gesamten Speicher vergleichen.

Original und Port laden XP01 wie DOSBox (PSP 0814h, Abbild ab 0824h). Verglichen wird der
ganze Speicher außer dem Emulator-Stapel (Segment 9000h) und der Rücksprungmarke (0F00:0000).

    d = Xp01Diff()
    seg = d.emu.alloc(256); d.emu.write(seg, 0, b"...")
    d.check("10D7:0220", [off, seg, lo, hi])   # Ghidra-Adresse, Wortargumente wie gepusht
"""
import os
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
sys.path.insert(0, os.path.join(ROOT, "tools", "re"))
from emu import Emu  # noqa: E402

PROBE = os.path.join(ROOT, "build/bifi_probe")
MEM = 0x110000
SKIP = [(0x90000, 0xA0000), (0xF000, 0xF010)]


class Xp01Diff:
    def __init__(self):
        self.emu = Emu(os.path.join(ROOT, "re/private/unpacked/xp01.unp.exe"),
                       dgroup=0x350A - 0x1000 + 0x0824, load_seg=0x0824)
        self.tmp = tempfile.mkdtemp()
        self.failures = 0
        self.cases = 0

    def check(self, addr, args, label=""):
        seg, off = (int(x, 16) for x in addr.split(":"))
        before = self.emu.snapshot(MEM)
        src = os.path.join(self.tmp, "in.bin")
        dst = os.path.join(self.tmp, "out.bin")
        open(src, "wb").write(before)
        ax, dx = self.emu.call_far(self.emu.seg(seg), off, args)
        after = self.emu.snapshot(MEM)
        out = subprocess.run([PROBE, "call", addr, src, dst] + [str(a & 0xFFFF) for a in args],
                             capture_output=True, text=True)
        self.cases += 1
        if out.returncode != 0:
            self.failures += 1
            print("%s %s: Probe-Fehler %s" % (addr, label, out.stderr.strip()))
            return False
        mine = open(dst, "rb").read()
        r_port = int(out.stdout.strip(), 16)
        diff = []
        for a in range(0, MEM, 4096):
            if any(lo <= a < hi for lo, hi in SKIP):
                continue
            if after[a:a + 4096] != mine[a:a + 4096]:
                for i in range(a, a + 4096):
                    if after[i] != mine[i] and not any(lo <= i < hi for lo, hi in SKIP):
                        diff.append(i)
        r_orig = (dx << 16) | ax
        ok = not diff
        if not ok:
            self.failures += 1
            print("%s %s: %d Speicherabweichungen, erste bei %05X (Original %02X, Port %02X)" % (
                addr, label, len(diff), diff[0], after[diff[0]], mine[diff[0]]))
        return ok, r_orig, r_port

    def report(self):
        print("%d Fälle, %d Abweichungen" % (self.cases, self.failures))
        return 1 if self.failures else 0
