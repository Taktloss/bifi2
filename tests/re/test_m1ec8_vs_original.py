#!/usr/bin/env python3
"""Differenztest XP01 1EC8 (globale und Raum-Samples aus PSMP2L.DAT, Entwicklermodus ohne
SMP-Dateien, Freigeben)."""
import struct
import sys

from xp01diff import Xp01Diff


def main():
    d = Xp01Diff()
    e = d.emu
    ds = e.seg(0x350A)
    argv = e.alloc(64)
    e.write(argv, 16, b"C:\\BIFI2\\\0")
    e.write(argv, 0, struct.pack("<HH", 16, argv))
    e.write(ds, 0x61, struct.pack("<HH", 0, argv))
    e.write(ds, 0x1F4A, bytes(48 * 4))

    def seq(digital, flags, calls, label):
        d.heap.init(0x3060, 0x6800)
        e.write(ds, 0x02B0, struct.pack("<H", digital))
        e.write(ds, 0x1F38, struct.pack("<H", flags))
        e.write(ds, 0x1F4A, bytes(48 * 4))
        d.check_seq([("1E5C:0009", [1, 1], 0)] + calls + [("1E5C:0119", [], 0)], label)

    seq(0, 0, [("1EC8:01CC", [], 0), ("1EC8:00FA", [4], 0)], "ohne Digital")
    seq(1, 0, [("1EC8:01CC", [], 0)], "global")
    seq(1, 0x8000, [("1EC8:01CC", [], 0), ("1EC8:00FA", [4], 0)], "Entwickler ohne SMP")
    for room in range(-1, 41):
        seq(1, 0, [("1EC8:00FA", [room & 0xFFFF], 0), ("1EC8:00FA", [room & 0xFFFF], 0),
                   ("1EC8:0187", [], 0)], "Raum %d" % room)
    seq(1, 0, [("1EC8:01CC", [], 0), ("1EC8:00FA", [5], 0), ("1EC8:0187", [], 0), ("1EC8:00FA", [9], 0)],
        "Wechsel")
    sys.exit(d.report())


if __name__ == "__main__":
    main()
