#!/usr/bin/env python3
"""Differenztest XP01 24F9 (Flure 18, 19, 30–35, docs/modules/rooms/corridor.md): Flur laden
wie im room_setup-Test, dann zufällige Folgen aus Aktionen von Raum 18, Aufzugs-ANI-Ereignis
(24F9:01E8 direkt und über 19B6:1A75) mit Zustand 2F0E/2F8C/2F8E und dem Tür-Rückruf 01B4.
Ganzer Speicher. Aufruf: test_corridor_vs_original.py [SEED] [FÄLLE JE RAUM]"""
import random
import struct
import sys

import xp01diff
from xp01diff import Xp01Diff
from test_m1060_opts_vs_original import set_args
from test_panel_vs_original import setup
from test_room_setup_vs_original import layer_ids

HEAP_END = 0x7780
xp01diff.NEAR |= {"19B6:0042"}
ACTS = ["0003", "0035", "007A", "0095", "00A5", "00B5", "00D0"]


def main():
    rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 41)
    count = int(sys.argv[2]) if len(sys.argv) > 2 else 60
    d = Xp01Diff()
    e = d.emu
    e.next_free = HEAP_END
    ds = e.seg(0x350A)
    area = e.alloc(0x400)
    set_args(e, ds, area, [])
    e.write(ds, 0x02AC, struct.pack("<H", 1))
    e.write(ds, 0x02B0, struct.pack("<H", 1))
    clip = e.alloc(16)
    fake = e.alloc(0x40)
    snap = e.snapshot()
    free = e.next_free
    for r in [18, 19, 30, 33, 35]:
        e.restore(snap)
        e.next_free = free
        d.heap.init(0x3060, HEAP_END)
        setup(d, rng)
        e.write(e.seg(0x303D), 2, struct.pack("<I", rng.getrandbits(32)))
        entry = e.read(e.seg(0x3181), r * 0x44 + 9, 1)[0]
        ok = d.check_seq([("2819:0C80", [], 0xFFFF), ("1060:02CF", [], 0), ("173C:0007", [], 0),
                          ("1751:000D", [], 0), ("POKE:0000", [ds, 0x200E, 0], 0), ("POKE:0000", [ds, 0x200C, r], 0),
                          ("19B6:0004", [], 0), ("POKE:0000", [ds, 0x200E, r], 0), ("180C:0EAB", [1], 0),
                          ("POKE:0000", [ds, 0x19E4, 0]), ("POKE:0000", [ds, 0x19E6, clip]),
                          ("POKE:0000", [ds, 0x02C4, 0]), ("POKE:0000", [ds, 0x02C6, 0xA000]),
                          ("POKE:0000", [ds, 0x1ED8, 1]), ("19B6:0212", [r, entry], 0)], "Raum %d laden" % r)
        if not (ok and ok[0]):
            continue
        lids, oids = layer_ids(e, ds)
        sprites = []
        for i in lids:
            res = d.check_seq([("16E3:047E", [i], 0xFFFFFFFF)], "Sprite %X" % i)
            if res and res[0] and res[1][0]:
                sprites.append(res[1][0])
        floor = e.read(e.seg(0x3181), r * 0x44 + 0x0A, 1)[0] - 0x64
        for k in range(count):
            calls = [("POKE:0000", [ds, 0x2F0E, rng.choice([0, 1, 2, 2, 3, 3, 4])]),
                     ("POKE:0000", [ds, 0x2F8C, rng.choice([floor, floor, rng.randrange(8)])]),
                     ("POKE:0000", [ds, 0x2F8E, rng.choice([floor, rng.randrange(8)])]),
                     ("POKE:0000", [ds, 0x2D46, rng.randrange(0x10000)]),
                     ("POKE:0000", [ds, 0x2D3A, rng.choice([0, 4, 7])])]
            hi = e.read(ds, 0x2BC0, 1)[0]
            calls.append(("POKE:0000", [ds, 0x2BBF, rng.choice([0, 1]) | hi << 8]))
            if rng.random() < 0.5:
                calls.append((rng.choice(["1751:090E", "1751:099D"]), [3], 0xFFFF))
            for _ in range(rng.randrange(1, 5)):
                op = rng.random()
                if op < 0.3:
                    calls.append(("24F9:" + rng.choice(ACTS), [0], 0xFFFF))
                elif op < 0.75:
                    if rng.random() < 0.5 or not sprites:
                        calls.append(("POKE:0000", [fake, 0x12, rng.choice([0xA4, 0xA4, 0xA5, 0x64]) << 8]))
                        so, ss = 0, fake
                    else:
                        sp = rng.choice(sprites)
                        so, ss = sp & 0xFFFF, sp >> 16
                    fn = rng.choice(["24F9:01E8", "19B6:1A75"])
                    calls.append((fn, [so, ss, rng.choice([1, 2, 2, 3, 100])], 0))
                else:
                    calls.append(("24F9:01B4", [rng.choice([0, 0, 1])], 0xFFFF))
            d.check_seq(calls, "Raum %d Fall %d" % (r, k))
    sys.exit(d.report())


if __name__ == "__main__":
    main()
