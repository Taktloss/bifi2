#!/usr/bin/env python3
"""Differenztest XP01 2117 (Raum 5, docs/modules/rooms/room05.md) samt 19B6:164D dlg_say_next_obj
und 19B6:16C4 verb_set_target: Raum 5 laden wie im room_setup-Test, Sprites/Objekt wie
room05_main (DS:2DA0 / DS:2D9C / DS:2D98), dann je Fall zufällige Spielvariablen 2B9C…2BA2,
Raumzustand 2D94…2DA8, Inventar, Objekt 2 (2D40/2D42) und eine Folge von Aktionshandlern,
Dialogereignissen (über 186C), ANI-Ereignissen (über 1A75, Werte −1/100) und 164D/16C4.
Ganzer Speicher. Aufruf: test_room05_vs_original.py [SEED] [ANZAHL]"""
import random
import struct
import sys

import xp01diff
from xp01diff import Xp01Diff
from test_m1060_opts_vs_original import set_args
from test_panel_vs_original import setup

HEAP_END = 0x7780
xp01diff.NEAR |= {"19B6:0042"}
ACTS = ["0001", "0029", "007B", "009D", "00B3", "00CD", "00FD", "0131", "017B", "01A5", "01C7",
        "01E9", "0212", "024B", "025B", "026B", "027B", "028B"]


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
                      ("1751:000D", [], 0), ("POKE:0000", [ds, 0x200E, 0], 0), ("POKE:0000", [ds, 0x200C, 5], 0),
                      ("19B6:0004", [], 0), ("POKE:0000", [ds, 0x200E, 5], 0), ("180C:0EAB", [1], 0),
                      ("POKE:0000", [ds, 0x19E4, 0]), ("POKE:0000", [ds, 0x19E6, clip]),
                      ("POKE:0000", [ds, 0x02C4, 0]), ("POKE:0000", [ds, 0x02C6, 0xA000]),
                      ("POKE:0000", [ds, 0x1ED8, 1]), ("19B6:0212", [5, 0xFFFF], 0)], "Raum 5 laden")
    if not (ok and ok[0]):
        sys.exit(d.report())
    # wie room05_main: C = Sprite 85h (DS:2DA0), Objekt 85h (DS:2D9C), Gerät = Sprite 83h (DS:2D98)
    fake = e.alloc(0x40)
    ptrs = {}
    for name, fn, arg in (("c", "16E3:047E", 0x85), ("o", "16E3:04EF", 0x85), ("g", "16E3:047E", 0x83)):
        r = d.check_seq([(fn, [arg], 0xFFFFFFFF)], name)
        ptrs[name] = r[1][0] if r and r[0] else 0
    pokes = []
    for name, off in (("c", 0x2DA0), ("o", 0x2D9C), ("g", 0x2D98)):
        pokes += [("POKE:0000", [ds, off, ptrs[name] & 0xFFFF]), ("POKE:0000", [ds, off + 2, ptrs[name] >> 16])]
    d.check_seq(pokes, "Zeiger setzen")
    for k in range(count):
        calls = []
        for off, vals in ((0x2B9C, [0, 1]), (0x2B9D, [0, 1, 2, 3, 4]), (0x2B9E, [0, 1]),
                          (0x2B9F, [0, 1, 2, 3]), (0x2BA0, [0, 1, 2, 5, 6, 7]), (0x2BA1, [0, 1]),
                          (0x2BA2, [0, 1])):
            hi = e.read(ds, off + 1, 1)[0]
            calls.append(("POKE:0000", [ds, off, rng.choice(vals) | hi << 8]))
        for off in (0x2D94, 0x2D96, 0x2DA4, 0x2DA6, 0x2DA8):
            calls.append(("POKE:0000", [ds, off, rng.choice([0, 0, 1, 2, 6])]))
        calls.append(("POKE:0000", [ds, 0x1CF6, rng.choice([0, 5, 10, 11, 50])]))
        calls.append(("POKE:0000", [ds, 0x2D46, rng.randrange(0x10000)]))
        calls.append(("POKE:0000", [ds, 0x1796, rng.choice([0xFFFF, 0xFFFF, 0, 1])]))
        hi = e.read(ds, 0x1781, 1)[0]
        calls.append(("POKE:0000", [ds, 0x1780, rng.choice([0, 0x0A, 0x0A, 3]) | hi << 8]))
        for off in (0x1ECA, 0x1ECC, 0x2D6C):
            calls.append(("POKE:0000", [ds, off, rng.choice([0, 1, 2, 3, 5])]))
        for item in rng.sample([1, 6, 0x0B, 0x0D, 0x0E, 0x0F, 0x10, 9, 10], rng.randrange(0, 4)):
            calls.append((rng.choice(["1751:090E", "1751:099D"]), [item], 0xFFFF))
        calls.append(("POKE:0000", [ds, 0x2D3C, rng.choice([0x0E, 0x0F, 0x10, 0x85, 1, rng.randrange(0x30)])]))
        calls.append(("POKE:0000", [ds, 0x2D40, rng.choice([0x0E, 0x0F, 1, 0x82, rng.randrange(0x90)])]))
        calls.append(("POKE:0000", [ds, 0x2D42, rng.choice([6, 6, 0, 1, 0x0E])]))
        for _ in range(rng.randrange(1, 5)):
            op = rng.random()
            if op < 0.35:
                calls.append(("2117:" + rng.choice(ACTS), [0], 0xFFFF))
            elif op < 0.7:
                t = rng.randrange(12)
                a = rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 0x0A, 0x0B, 0x1F, 0x32, 0x5A, 0x5E,
                                0xFFFF, rng.randrange(0x70)])
                calls.append(("19B6:186C", [t, a, rng.choice([0, 0, 1])], 0))
            elif op < 0.8:
                v = rng.choice([0xFFFF, 0xFFFF, 100, 1, 0x10])
                calls.append(("19B6:1A75", [ptrs["c"] & 0xFFFF, ptrs["c"] >> 16, v], 0))
            elif op < 0.9:
                obj = rng.choice([0x85, 0x83, 0x84, 0x86, 0x82, 0x30, 0x7F, 1, 0x0E, 0x2F, 0, 0xFFFF, 0x100, 0x3E8])
                calls.append(("19B6:16C4", [obj, rng.choice([0xFFFF, 0, 1, 3]), rng.randrange(0x33)], 0xFFFF))
            else:
                n = rng.randrange(1, 6)
                trees = [rng.randrange(0x33) for _ in range(n)]
                obj = rng.choice([0x85, 0x83, 0x86, 0x0E, 0xFFFF])
                calls.append(("19B6:164D", [obj, rng.choice([0xFFFF, 1]), 0x2BA0, ds] + trees + [0xFFFF], 0xFFFF))
        d.check_seq(calls, "Fall %d" % k)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
