#!/usr/bin/env python3
"""Differenztest XP01 19B6:13FA status_line_build und 19B6:1588 world_update: Raum laden wie im
Wegetest, Spielfigur auf einen Graphen setzen, dann zufällige Verb-/Modus-/Objektzustände
(DS:2D38, 2D3A, 2D44, Namen 2D56/2D5A), Debugbit DS:1F38 & 20h mit Raumnummern, Zähler
DS:2D6E/2D6A und Sperrbits DS:2D46; dazwischen walk_start und world_update mit verschiedenen dt.
Ganzer Speicher inkl. Rückpuffer.
Aufruf: test_world_update_vs_original.py [RÄUME…]"""
import random
import struct
import sys

import xp01diff
from xp01diff import Xp01Diff
from test_m1060_opts_vs_original import set_args
from test_panel_vs_original import setup
from test_walk_vs_original import graphs, HEAP_END, PLAYER

xp01diff.NEAR |= {"19B6:13FA"}


def main():
    rng = random.Random(33)
    d = Xp01Diff()
    e = d.emu
    e.next_free = HEAP_END
    ds = e.seg(0x350A)
    area = e.alloc(0x400)
    set_args(e, ds, area, [])
    e.write(ds, 0x02AC, struct.pack("<H", 1))
    e.write(ds, 0x02B0, struct.pack("<H", 1))
    names = e.alloc(0x200)
    for k, t in enumerate([b"Kiste", b"", b"WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", b"T\xfcr"]):
        e.write(names, 0x80 * k, t + b"\0")
    snap = e.snapshot()
    free = e.next_free
    rooms = [int(a) for a in sys.argv[1:]] or [1, 4, 5, 9, 14, 20, 23, 0x24, 0x28, 0x30, 0x40, 0x50]
    for r in rooms:
        e.restore(snap)
        e.next_free = free
        d.heap.init(0x3060, HEAP_END)
        setup(d, rng)
        e.write(e.seg(0x303D), 2, struct.pack("<I", rng.getrandbits(32)))
        ok = d.check_seq([("2819:0C80", [], 0xFFFF), ("1060:02CF", [], 0), ("173C:0007", [], 0),
                          ("1751:000D", [], 0), ("POKE:0000", [ds, 0x200E, 0], 0), ("POKE:0000", [ds, 0x200C, r], 0),
                          ("19B6:0004", [], 0), ("16E3:01E1", [], 0),
                          ("1751:0067", [], 0), ("180C:0EAB", [1], 0), ("180C:1A5B", [0x082B, e.seg(0x1F48)], 0)],
                         "Raum %d laden" % r)
        if not (ok and ok[0]):
            continue
        gs = graphs(e, ds)
        ids = []
        if gs:
            g = rng.randrange(len(gs))
            ids = gs[g][1]
            d.check_seq([("15DC:0DB4", [PLAYER, ds, g, rng.choice(ids), 2], 0)], "Raum %d platzieren" % r)
        for k in range(40):
            calls = []
            for _ in range(rng.randrange(1, 5)):
                op = rng.random()
                if op < 0.5:
                    pk = lambda off, v: calls.append(("POKE:0000", [ds, off, v]))
                    pk(0x2D38, rng.choice([0, 1, 2, 4, 5, 9, 12, 13, 14, rng.randrange(1, 15)]))
                    pk(0x2D3A, rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 0xFFFF]))
                    pk(0x2D44, rng.choice([0, 1, 2, 3, 4, 5, 5]))
                    for off in (0x2D56, 0x2D5A):
                        if rng.random() < 0.3:
                            pk(off, 0)
                            pk(off + 2, 0)
                        else:
                            pk(off, 0x80 * rng.randrange(4))
                            pk(off + 2, names)
                    pk(0x1F38, rng.choice([0, 0x20, 0x20, 0x21, 0xFFDF]))
                    rm = rng.choice([r, r, rng.randrange(0x5C)])
                    pk(0x200E, rm)
                    pk(0x200C, rng.choice([rm, rm, (rm + 1) % 0x5C]))
                    if rng.random() < 0.5:
                        calls.append(("19B6:13FA", [], 0))
                    else:
                        pk(0x2D6E, rng.choice([0, 1, 2, 3, 4, 0x7FFF, 0xFFFF]))
                        pk(0x2D46, rng.choice([0, 0, 1, 4, 5, 0x20, 0x22, 0x120]))
                        pk(0x2D6A, rng.choice([0, 1, 5, 100, 0x7FFF, 0x8000]))
                        calls.append(("19B6:1588", [rng.choice([0, 1, 2, 4, 16, 60, 0xFFFF])], 0xFFFF))
                    pk(0x200E, r)
                    pk(0x200C, r)
                elif op < 0.65 and ids:
                    calls.append(("15DC:05C8", [PLAYER, ds, rng.choice(ids), rng.choice([0, 1, 2, 3])], 0xFFFF))
                elif op < 0.9:
                    calls.append(("19B6:1588", [rng.choice([0, 1, 2, 4, 8, 16, 30, 60])], 0xFFFF))
                else:
                    calls.append(("16E3:01E1", [], 0))
                    calls.append(("1751:0067", [], 0))
            d.check_seq(calls, "Raum %d Schritt %d" % (r, k))
    sys.exit(d.report())


if __name__ == "__main__":
    main()
