#!/usr/bin/env python3
"""Differenztest XP01 1E5C (RESOURCE\\PSMP2L.DAT: öffnen, Samples, PLX, Musikstücke, schließen)
mit der echten Datei; enthält 1000:02F2 (Huge-Zeiger-Addition) über p2l_get_song/p2l_read_at.
Mit --xp00 gegen XP00 147F (gleicher Code, Funktionen 5 Byte tiefer, DGROUP-Offsets −ABEh,
argv DS:006D, Huge-Addition 1000:02CE)."""
import struct
import sys

from xp01diff import Xp01Diff

FULL = 0xFFFFFFFF


def lw(v):
    return [v & 0xFFFF, (v >> 16) & 0xFFFF]


def main():
    xp00 = "--xp00" in sys.argv
    if xp00:
        from xp00diff import Xp00Diff
        d = Xp00Diff()
    else:
        d = Xp01Diff()
    e = d.emu
    ds = e.seg(d.prog.dgroup)
    argv = e.alloc(64)
    e.write(argv, 16, b"C:\\BIFI2\\\0")
    e.write(argv, 0, struct.pack("<HH", 16, argv))
    e.write(ds, 0x6D if xp00 else 0x61, struct.pack("<HH", 0, argv))
    buf = e.alloc(0x10000)

    def seq(music, samples, calls, label):
        d.heap.init(0x6800)
        c = [("1E5C:0009", [music, samples], 0)] + calls + [("1E5C:0119", [], 0)]
        d.check_seq(c, label)

    seq(0, 0, [("1E5C:0210", lw(3) + [0, 0] + lw(0), FULL), ("1E5C:028F", lw(1) + [0, 0] + lw(0), FULL)], "aus")
    seq(1, 1, [("1E5C:0210", lw(i) + [0, 0] + lw(0), FULL) for i in (0, 1, 17, 49)], "Samples neu")
    seq(1, 1, [("1E5C:0210", lw(i) + [0, buf] + lw(0x10000), FULL) for i in (2, 30)], "Samples Puffer")
    seq(1, 1, [("1E5C:0191", lw(i) + [0, 0] + lw(0), FULL) for i in (0, 3)], "PLX (Anzahl 0)")
    for i in range(12):
        seq(1, 1, [("1E5C:028F", lw(i) + [0, 0] + lw(0), FULL)], "Stück %d" % i)
    seq(1, 1, [("1E5C:028F", lw(5) + [0, buf] + lw(0x10000), FULL)], "Stück Puffer")
    for i in (0, 4, 11):
        seq(1, 0, [("1E5C:028F", lw(i) + [0, 0] + lw(0), FULL)], "Stück ohne Samples %d" % i)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
