#!/usr/bin/env python3
"""Differenztest XP01 20BC (Raum 4, docs/modules/rooms/room04.md) samt 19B6:15DB dlg_say_next,
19B6:186C room_dialog_event und 19B6:1A75 room_ani_event: Raum 4 laden wie im room_setup-Test,
Figuren-Sprites wie room04_main (DS:2D90 / DS:2D8C), dann je Fall zufällige Spielvariablen
2B98/2B99/2B9A/2BD1, Inventar, Dialogzustand 2D84…2D8A und eine Folge von Aktionshandlern,
Dialogereignissen (Typ 0…9 über 186C) und ANI-Ereignissen (über 1A75, Werte 1…9, 100).
Ganzer Speicher. Aufruf: test_room04_vs_original.py [SEED] [ANZAHL]"""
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
ACTS = ["000E", "009B", "00AB", "00C9", "0120", "0144", "0162", "0173"]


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
                      ("1751:000D", [], 0), ("POKE:0000", [ds, 0x200E, 0], 0), ("POKE:0000", [ds, 0x200C, 4], 0),
                      ("19B6:0004", [], 0), ("POKE:0000", [ds, 0x200E, 4], 0), ("180C:0EAB", [1], 0),
                      ("POKE:0000", [ds, 0x19E4, 0]), ("POKE:0000", [ds, 0x19E6, clip]),
                      ("POKE:0000", [ds, 0x02C4, 0]), ("POKE:0000", [ds, 0x02C6, 0xA000]),
                      ("POKE:0000", [ds, 0x1ED8, 1]), ("19B6:0212", [4, 0xFFFF], 0)], "Raum 4 laden")
    if not (ok and ok[0]):
        sys.exit(d.report())
    lids, oids = layer_ids(e, ds)
    # wie room04_main: A = Sprite 81h (DS:2D90), B = Gruppe A6h (DS:2D8C)
    sprites = []
    for i in lids + [0x81, 0xA6, 0x72, 0x73, 0x79, 0x7B]:
        r = d.check_seq([("16E3:047E", [i], 0xFFFFFFFF)], "Sprite %X suchen" % i)
        if r and r[0] and r[1][0]:
            sprites.append(r[1][0])
    fake = e.alloc(0x40)  # Hilfs-Sprite: room_ani_event liest nur die Kennung +13h
    r = d.check_seq([("16E3:047E", [0x81], 0xFFFFFFFF)], "A")
    pa = r[1][0] if r and r[0] else 0
    r = d.check_seq([("1F48:0784", [0xA6], 0xFFFFFFFF)], "B")
    pb = r[1][0] if r and r[0] else 0
    d.check_seq([("POKE:0000", [ds, 0x2D90, pa & 0xFFFF]), ("POKE:0000", [ds, 0x2D92, pa >> 16]),
                 ("POKE:0000", [ds, 0x2D8C, pb & 0xFFFF]), ("POKE:0000", [ds, 0x2D8E, pb >> 16])], "A/B setzen")
    for k in range(count):
        calls = []
        for off, vals in ((0x2B98, [0, 1]), (0x2B99, [0, 1, 2, 3]), (0x2B9A, [0, 1, 3, 5, 6, 7]),
                          (0x2BD1, list(range(11)))):
            hi = e.read(ds, off + 1, 1)[0]
            calls.append(("POKE:0000", [ds, off, rng.choice(vals) | hi << 8]))
        for off in (0x2D84, 0x2D86, 0x2D88, 0x2D8A):
            calls.append(("POKE:0000", [ds, off, rng.choice([0, 0, 1, 2, 4, 5, 0xFFFF])]))
        calls.append(("POKE:0000", [ds, 0x1796, rng.choice([0xFFFF, 0xFFFF, 0, 1])]))
        hi = e.read(ds, 0x1781, 1)[0]
        calls.append(("POKE:0000", [ds, 0x1780, rng.choice([0, 0x0A, 0x0A, 3]) | hi << 8]))
        for off in (0x1ECA, 0x1ECC, 0x2D6C):
            calls.append(("POKE:0000", [ds, off, rng.choice([0, 1, 2, 3, 5])]))
        for item in rng.sample([1, 2, 0x15, 0x16, 0x1E, 0x21, 0x29, 0x2A, 0x2B, 9, 10], rng.randrange(0, 4)):
            calls.append((rng.choice(["1751:090E", "1751:099D"]), [item], 0xFFFF))
        calls.append(("POKE:0000", [ds, 0x2D3C, rng.choice([0x15, 0x81, 0xA6, 1, 0x29, rng.randrange(0x30)])]))
        for _ in range(rng.randrange(1, 5)):
            op = rng.random()
            if op < 0.35:
                calls.append(("20BC:" + rng.choice(ACTS), [0], 0xFFFF))
            elif op < 0.7:
                t = rng.randrange(12)
                a = rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 0x0A, 0x0B, 0x0C, 0x2B, 0x2C, 0x2D, 0x2E,
                                0x32, 0x35, 0x3B, 0x5A, 0x5C, 0x5E, 0x62, 0xFFFF, rng.randrange(0x70)])
                calls.append(("19B6:186C", [t, a, rng.choice([0, 0, 1])], 0))
            elif op < 0.85 and sprites:
                if rng.random() < 0.5:
                    calls.append(("POKE:0000", [fake, 0x12, rng.choice([0x72, 0x73, 0x74, 0x79, 0x7B, 0x7C, 0x10]) << 8]))
                    so, ss = 0, fake
                else:
                    sp = rng.choice(sprites)
                    so, ss = sp & 0xFFFF, sp >> 16
                calls.append(("19B6:1A75", [so, ss, rng.choice([1, 2, 3, 4, 5, 6, 7, 8, 9, 100, 0x10])], 0))
            else:
                ctr = rng.choice([0x2BD1, 0x2B9A])
                n = rng.randrange(1, 6)
                trees = [rng.randrange(0x33) for _ in range(n)]
                calls.append(("19B6:15DB", [ctr, ds] + trees + [0xFFFF], 0xFFFF))
        d.check_seq(calls, "Fall %d" % k)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
