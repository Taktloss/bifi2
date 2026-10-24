#!/usr/bin/env python3
"""Differenztest XP01 16E3:01E1 room_redraw (mit sprite_draw_entry, Skalierer, Dirty-Blöcken,
Sprite-Zeichner): Start, Raum laden, Ziel = Rückpuffer, alles schmutzig, Raum zeichnen;
danach Teilbereiche schmutzig und erneut zeichnen. Ganzer Speicher wird verglichen."""
import struct
import sys

from xp01diff import Xp01Diff
from test_m1060_opts_vs_original import set_args
from test_room_load_vs_original import HEAP_END, room_types


def main():
    d = Xp01Diff()
    e = d.emu
    e.next_free = HEAP_END
    ds = e.seg(0x350A)
    area = e.alloc(0x400)
    back = 0xA000  # draw straight into video memory (plain memory in both)
    set_args(e, ds, area, [])
    e.write(ds, 0x02AC, struct.pack("<H", 1))
    e.write(ds, 0x02B0, struct.pack("<H", 1))
    snap = e.snapshot()
    types = room_types(e)
    rooms = [int(a) for a in sys.argv[1:]] or [r for r in range(1, 91) if types[r] != 4 or r in (40, 55, 90)]
    for r in rooms:
        e.restore(snap)
        d.heap.init(0x3060, HEAP_END)
        calls = [("1060:02CF", [], 0), ("POKE:0000", [ds, 0x200E, 0], 0), ("POKE:0000", [ds, 0x200C, r], 0),
                 ("12D5:010A", [], 0),
                 ("2EA0:0E24", [0, 0, 320, 200, 320, 0, 0, back], 0),
                 ("2C3C:1FC4", [], 0), ("16E3:01E1", [], 0),
                 ("2C3C:1FA4", [], 0), ("2C3C:2036", [37, 20, 90, 60], 0), ("16E3:01E1", [], 0)]
        d.check_seq(calls, "Raum %d" % r)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
