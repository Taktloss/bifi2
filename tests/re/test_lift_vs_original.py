#!/usr/bin/env python3
"""Differenztest XP01 2715 (Aufzug, Raum 36, docs/modules/rooms/lift.md) und 19B6:1820: Raum 36
laden, dann Knopf-Aktionen 0007/0079/0087 mit Knöpfen 64h…6Dh und anderen Objekten, wechselnden
DS:200C/200E/200A. Ganzer Speicher. Aufruf: test_lift_vs_original.py [SEED] [ANZAHL]"""
import random
import struct
import sys

import xp01diff
from xp01diff import Xp01Diff
from test_m1060_opts_vs_original import set_args
from test_panel_vs_original import setup

HEAP_END = 0x7780
xp01diff.NEAR |= {"19B6:0042"}


def main():
    rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 51)
    count = int(sys.argv[2]) if len(sys.argv) > 2 else 200
    d = Xp01Diff()
    e = d.emu
    e.next_free = HEAP_END
    ds = e.seg(0x350A)
    area = e.alloc(0x400)
    set_args(e, ds, area, [])
    e.write(ds, 0x02AC, struct.pack("<H", 1))
    e.write(ds, 0x02B0, struct.pack("<H", 1))
    clip = e.alloc(16)
    d.heap.init(0x3060, HEAP_END)
    setup(d, rng)
    ok = d.check_seq([("2819:0C80", [], 0xFFFF), ("1060:02CF", [], 0), ("173C:0007", [], 0),
                      ("1751:000D", [], 0), ("POKE:0000", [ds, 0x200E, 0], 0), ("POKE:0000", [ds, 0x200C, 0x24], 0),
                      ("19B6:0004", [], 0), ("POKE:0000", [ds, 0x200E, 0x24], 0), ("180C:0EAB", [1], 0),
                      ("POKE:0000", [ds, 0x19E4, 0]), ("POKE:0000", [ds, 0x19E6, clip]),
                      ("POKE:0000", [ds, 0x02C4, 0]), ("POKE:0000", [ds, 0x02C6, 0xA000]),
                      ("19B6:0212", [0x24, 1], 0)], "Raum 36 laden")
    if not (ok and ok[0]):
        sys.exit(d.report())
    for k in range(count):
        calls = [("POKE:0000", [ds, 0x200E, rng.choice([0x24, 0x24, 18, 19, 4])]),
                 ("POKE:0000", [ds, 0x200C, rng.choice([0x24, 18])]),
                 ("POKE:0000", [ds, 0x200A, rng.choice([0, 0x64])]),
                 ("POKE:0000", [ds, 0x2D46, rng.randrange(0x10000)]),
                 ("POKE:0000", [ds, 0x2D3C, rng.choice(list(range(0x63, 0x6F)) + [0, 0xA3, 0x7FFF])])]
        for _ in range(rng.randrange(1, 4)):
            fn = rng.choice(["2715:0007", "2715:0007", "2715:0079", "2715:0087", "19B6:1820"])
            calls.append((fn, [], 0 if fn == "19B6:1820" else 0xFFFF))  # 1820: void
        d.check_seq(calls, "Fall %d" % k)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
