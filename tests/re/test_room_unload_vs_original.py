#!/usr/bin/env python3
"""Differenztest XP01 12D5:0D62 room_unload und 1F48:0611 ani_save_state: Raum laden, betreten
(room_setup, room_show), einige Bilder, Zustand der Animationen sichern, Folgeraum wählen
(gleiche Art 2/4/7 → geteilte Teile bleiben, sonst alles frei), room_leave, room_unload und
den Folgeraum mit room_enter laden (prüft, dass die geteilten Teile weiter benutzt werden).
Mit und ohne Entwicklermodus (DS:1F38 Bit 15 nur für das Freigeben).
Aufruf: test_room_unload_vs_original.py [RÄUME…]"""
import random
import struct
import sys

from xp01diff import Xp01Diff
from test_m1060_opts_vs_original import set_args
from test_room_load_vs_original import room_types
from test_panel_vs_original import setup

HEAP_END = 0x8000


def main():
    rng = random.Random(23)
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
    rooms = [int(a, 0) for a in sys.argv[1:]] or [q for q in range(1, 0x5C) if types[q] != 0]
    for r in rooms:
        same = [q for q in range(1, 0x5C) if types[q] == types[r] and q != r]
        other = [q for q in range(1, 0x5C) if types[q] not in (0, types[r])]
        for nxt in ([rng.choice(same)] if same else []) + [rng.choice(other)]:
            e.restore(snap)
            e.next_free = free
            d.heap.init(0x3060, HEAP_END)
            setup(d, rng)
            e.write(e.seg(0x303D), 2, struct.pack("<I", rng.getrandbits(32)))
            e.write(clip, 0, bytes(rng.randrange(256) for _ in range(16)))
            calls = [("2819:0C80", [], 0xFFFF), ("1060:02CF", [], 0), ("173C:0007", [], 0),
                     ("1751:000D", [], 0), ("POKE:0000", [ds, 0x200E, 0], 0),
                     ("POKE:0000", [ds, 0x200C, r], 0), ("19B6:0004", [], 0), ("180C:0EAB", [1], 0),
                     ("POKE:0000", [ds, 0x19E4, 0]), ("POKE:0000", [ds, 0x19E6, clip]),
                     ("POKE:0000", [ds, 0x02C4, 0]), ("POKE:0000", [ds, 0x02C6, 0xA000]),
                     ("POKE:0000", [ds, 0x200E, r]),
                     ("19B6:0212", [r, rng.choice([0, 0xFFFF])], 0), ("19B6:00BB", [], 0)]  # eine Folge: der Prüfstand leert die Handle-Tabelle je check_seq
            for _ in range(rng.randrange(0, 4)):
                calls.append(("POKE:0000", [ds, 0x1CEA, rng.choice([1, 2, 8])]))
                calls.append(("19B6:01E9", [], 0))
            calls += [("1F48:0611", [(r << 5) + 0x2018, ds], 0xFFFF),
                      ("POKE:0000", [ds, 0x200C, nxt]),
                      ("19B6:018E", [], 0),
                      ("POKE:0000", [ds, 0x1F38, rng.choice([0, 0, 0x8000])]),
                      ("12D5:0D62", [], 0),
                      ("POKE:0000", [ds, 0x1F38, 0]),
                      ("19B6:0004", [], 0)]  # DS:200E bleibt der alte Raum (room_kind)
            d.check_seq(calls, "Raum %d (Art %d) -> %d (Art %d)" % (r, types[r], nxt, types[nxt]))
    sys.exit(d.report())


if __name__ == "__main__":
    main()
