#!/usr/bin/env python3
"""Stringreferenzen je Funktion finden (Turbo C, Large Model).

Strings liegen in DGROUP; Code lädt ihre Offsets als Immediate (`mov ax, ofs`/`push ofs`).
Ghidra erzeugt dafür keine Referenzen. Dieses Skript sammelt alle nullterminierten Strings
in DGROUP (Startbedingung: vorher NUL oder Segmentanfang) und meldet jede Funktion, die einen
solchen Offset als Immediate verwendet. Kandidaten, keine Beweise: kleine Werte (< 0x40)
werden ignoriert, Zufallstreffer sind möglich.

Aufruf: tools/re/strrefs.py EXE FUNCTIONS.txt DGROUP_GHIDRA_SEG [--strings]
  --strings  nur die Stringtabelle von DGROUP ausgeben
"""
import argparse
import os
import sys

from capstone import Cs, CS_ARCH_X86, CS_MODE_16
from capstone.x86 import X86_OP_IMM

sys.path.insert(0, os.path.dirname(__file__))
from mz import MZ  # noqa: E402
from funcmatch import load_functions  # noqa: E402


def printable(b):
    return b in (9, 10, 13) or 0x20 <= b < 0x7F or b >= 0x80


def dgroup_strings(img, base, minlen=3):
    data = img[base:base + 0x10000]
    out = {}
    i = 0
    while i < len(data):
        if (i == 0 or data[i - 1] == 0) and printable(data[i]):
            j = i
            while j < len(data) and data[j] != 0 and printable(data[j]):
                j += 1
            if j < len(data) and data[j] == 0 and j - i >= minlen:
                out[i] = bytes(data[i:j])
            i = j + 1
        else:
            i += 1
    return out


def show(s):
    t = s.decode("cp437").replace("\n", "\\n").replace("\r", "\\r")
    return t if len(t) <= 80 else t[:80] + "…"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("exe")
    ap.add_argument("funcs")
    ap.add_argument("dgroup", type=lambda x: int(x, 16))
    ap.add_argument("--strings", action="store_true")
    a = ap.parse_args()

    img = MZ(a.exe).image
    base = (a.dgroup - 0x1000) * 16
    strs = dgroup_strings(img, base)
    if a.strings:
        for off, s in sorted(strs.items()):
            print("%04X:%04X %s" % (a.dgroup, off, show(s)))
        return

    md = Cs(CS_ARCH_X86, CS_MODE_16)
    md.detail = True
    for seg, off, size, name in load_functions(a.funcs):
        lin = (seg - 0x1000) * 16 + off
        if lin >= base:  # Funktionen, die Ghidra in DGROUP angelegt hat, überspringen
            continue
        seen = []
        for ins in md.disasm(bytes(img[lin:lin + size]), off):
            for op in ins.operands:
                if op.type == X86_OP_IMM:
                    v = op.imm & 0xFFFF
                    if v >= 0x40 and v in strs and v not in seen:
                        seen.append(v)
        for v in seen:
            print("%04X:%04X\t%s\t%04X\t%s" % (seg, off, name, v, show(strs[v])))


if __name__ == "__main__":
    main()
