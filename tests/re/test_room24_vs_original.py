#!/usr/bin/env python3
"""Differenztest XP01 25EB (Raum 24, docs/modules/rooms/room24.md): Raum 24 laden wie im
room_setup-Test, Zeiger wie room24_main (DS:2F54 Sprite F2h, DS:2F58 Gruppe F0h, DS:2F50 Objekt
F0h), dann je Fall zufällige Spielvariablen, Raumzustand 2F48…2F4E, Inventar und eine Folge von
Aktionshandlern, Dialogereignissen (über 186C) und ANI-Ereignissen (über 1A75).
Ganzer Speicher. Aufruf: test_room24_vs_original.py [SEED] [ANZAHL]"""
import random
import struct
import sys

import xp01diff
from xp01diff import Xp01Diff
from test_m1060_opts_vs_original import set_args
from test_panel_vs_original import setup

HEAP_END = 0x7780
xp01diff.NEAR |= {"19B6:0042"}
ACTS = ["000F", "0064", "008A"]


def main():
    rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 31)
    count = int(sys.argv[2]) if len(sys.argv) > 2 else 300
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
    e.write(e.seg(0x303D), 2, struct.pack("<I", rng.getrandbits(32)))
    ok = d.check_seq([("2819:0C80", [], 0xFFFF), ("1060:02CF", [], 0), ("173C:0007", [], 0),
                      ("1751:000D", [], 0), ("POKE:0000", [ds, 0x200E, 0], 0), ("POKE:0000", [ds, 0x200C, 0x18], 0),
                      ("19B6:0004", [], 0), ("POKE:0000", [ds, 0x200E, 0x18], 0), ("180C:0EAB", [1], 0),
                      ("POKE:0000", [ds, 0x19E4, 0]), ("POKE:0000", [ds, 0x19E6, clip]),
                      ("POKE:0000", [ds, 0x02C4, 0]), ("POKE:0000", [ds, 0x02C6, 0xA000]),
                      ("POKE:0000", [ds, 0x1ED8, 1]), ("19B6:0212", [0x18, 0xFFFF], 0)], "Raum 24 laden")
    if not (ok and ok[0]):
        sys.exit(d.report())
    # wie room24_main
    fake = e.alloc(0x40)
    ptrs = {}
    for name, fn, arg in (("s", "16E3:047E", 0xF2), ("g", "1F48:0784", 0xF0), ("o", "16E3:04EF", 0xF0)):
        r = d.check_seq([(fn, [arg], 0xFFFFFFFF)], name)
        ptrs[name] = r[1][0] if r and r[0] else 0
    pokes = []
    for name, off in (("s", 0x2F54), ("g", 0x2F58), ("o", 0x2F50)):
        pokes += [("POKE:0000", [ds, off, ptrs[name] & 0xFFFF]), ("POKE:0000", [ds, off + 2, ptrs[name] >> 16])]
    d.check_seq(pokes, "Zeiger setzen")
    for k in range(count):
        calls = []
        for off, vals in ((0x2BA6, [0, 1, 2, 2, 3]), (0x2BC6, [0, 1]), (0x2BC7, [0, 1, 2, 2, 3]),
                          (0x2BC8, [0, 1]), (0x2B9E, [0, 1]), (0x2BBF, [0, 3])):
            hi = e.read(ds, off + 1, 1)[0]
            calls.append(("POKE:0000", [ds, off, rng.choice(vals) | hi << 8]))
        for off in (0x2F48, 0x2F4A, 0x2F4C, 0x2F4E):
            calls.append(("POKE:0000", [ds, off, rng.choice([0, 0, 1, 2, 0xFFFF])]))
        calls.append(("POKE:0000", [ds, 0x1796, rng.choice([0xFFFF, 0xFFFF, 0, 1])]))
        hi = e.read(ds, 0x1781, 1)[0]
        calls.append(("POKE:0000", [ds, 0x1780, rng.choice([0, 0x0A, 0x0A, 3]) | hi << 8]))
        for off in (0x1ECA, 0x1ECC, 0x2D6C):
            calls.append(("POKE:0000", [ds, off, rng.choice([0, 1, 2, 3, 5])]))
        for item in rng.sample([1, 0x25, 0x28, 9, 10], rng.randrange(0, 3)):
            calls.append((rng.choice(["1751:090E", "1751:099D"]), [item], 0xFFFF))
        for _ in range(rng.randrange(1, 5)):
            op = rng.random()
            if op < 0.35:
                calls.append(("25EB:" + rng.choice(ACTS), [0], 0xFFFF))
            elif op < 0.7:
                t = rng.randrange(12)
                a = rng.choice([0, 1, 2, 0x0A, 0x0B, 0x1F, 0x21, 0x32, 0x5A, 0x5E, 0xFFFF, rng.randrange(0x70)])
                calls.append(("19B6:186C", [t, a, rng.choice([0, 0, 1])], 0))
            else:
                calls.append(("19B6:1A75", [ptrs["s"] & 0xFFFF, ptrs["s"] >> 16, rng.choice([100, 100, 1, 0x10])], 0))
        d.check_seq(calls, "Fall %d" % k)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
