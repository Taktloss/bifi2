#!/usr/bin/env python3
"""Differenztest XP01 19B6 room_show (00BB), verb_state_reset (0042), frame_present (0202):
Raum betreten (game_init_resources, room_enter, Leiste, dlg_init), dann room_show mit
Übergang und Musik, danach Bildfolgen mit dialog_draw/screen_present. Ganzer Speicher inkl.
Bildschirm A000 und DAC. Räume decken alle Zweige ab (Raum 1, Raum 24h, Arten 2/4/7, sonst).
Aufruf: test_room_show_vs_original.py [RÄUME…]"""
import random
import struct
import sys

import xp01diff
from xp01diff import Xp01Diff
from test_m1060_opts_vs_original import set_args
from test_room_load_vs_original import room_types
from test_panel_vs_original import setup

HEAP_END = 0x7780  # test buffers (back buffer 64000 bytes) behind the room heap
xp01diff.NEAR |= {"19B6:0042"}


def main():
    rng = random.Random(11)
    d = Xp01Diff()
    e = d.emu
    e.next_free = HEAP_END
    ds = e.seg(0x350A)
    area = e.alloc(0x400)
    set_args(e, ds, area, [])
    e.write(ds, 0x02AC, struct.pack("<H", 1))
    e.write(ds, 0x02B0, struct.pack("<H", 1))
    clip = e.alloc(16)
    snap = e.snapshot()
    free = e.next_free
    types = room_types(e)
    if len(sys.argv) > 1:
        rooms = [int(a) for a in sys.argv[1:]]
    else:
        rooms = [1, 0x24]
        for k in sorted(set(types[r] for r in range(2, 0x5C))):
            rooms += [r for r in range(2, 0x5C) if types[r] == k and r != 0x24][:3]
    for r in rooms:
        e.restore(snap)
        e.next_free = free
        d.heap.init(0x3060, HEAP_END)
        setup(d, rng)
        e.write(e.seg(0x303D), 2, struct.pack("<I", rng.getrandbits(32)))
        e.write(0xA000, 0, bytes(rng.randrange(256) for _ in range(64000)))
        e.write(clip, 0, bytes(rng.randrange(256) for _ in range(16)))
        d.check_seq([("2819:0C80", [], 0xFFFF), ("1060:02CF", [], 0), ("173C:0007", [], 0), ("1751:000D", [], 0),
                     ("POKE:0000", [ds, 0x200E, 0], 0), ("POKE:0000", [ds, 0x200C, r], 0), ("19B6:0004", [], 0),
                     ("180C:0EAB", [1], 0),
                     ("POKE:0000", [ds, 0x19E4, 0]), ("POKE:0000", [ds, 0x19E6, clip]),
                     ("POKE:0000", [ds, 0x02C4, 0]), ("POKE:0000", [ds, 0x02C6, 0xA000])],
                    "Raum %d laden (Art %d)" % (r, types[r]))
        # room_kind needs a previous room of the same kind (transition inside an area)
        same = [q for q in range(1, 0x5C) if types[q] == types[r] and q != r]
        prev = rng.choice(same) if same and rng.random() < 0.75 else 0
        calls = [("POKE:0000", [ds, 0x200E, prev]),
                 ("POKE:0000", [ds, 0x2D46, rng.choice([0, 2, 0xFFFF, 0x1F1])]),
                 ("POKE:0000", [ds, 0x1ED6, rng.choice([0, 1])]),
                 ("POKE:0000", [ds, 0x1EDC, rng.choice([0, 100, 0xFFFF])]),
                 ("POKE:0000", [ds, 0x1CEA, rng.randrange(50)])]
        if rng.random() < 0.5:
            calls.append(("19B6:0042", [], 0))
        calls.append(("19B6:00BB", [], 0))
        d.check_seq(calls, "Raum %d room_show" % r)
        for k in range(4):
            calls = []
            if k == 1:
                calls.append(("180C:17D9", [0x1768, ds], 0xFFFF))  # player says a string from DS
            calls += [("180C:1109", [rng.choice([1, 5, 30])], 0xFFFF), ("16E3:01E1", [], 0),
                      ("1751:0067", [], 0), ("19B6:0202", [], 0)]
            d.check_seq(calls, "Raum %d Bild %d" % (r, k))
    sys.exit(d.report())


if __name__ == "__main__":
    main()
