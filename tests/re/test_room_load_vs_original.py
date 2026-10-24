#!/usr/bin/env python3
"""Differenztest XP01 12D5:010A room_load (mit 12AF:0000, 1C59, 1F48:082B) auf dem ganzen
Speicher: Start wie im Spiel (game_init_resources), dann alle Räume einzeln sowie Wechsel
innerhalb gleicher Raumarten (Basisraum bleibt, OMP überschreibt)."""
import struct
import sys

from xp01diff import Xp01Diff
from test_m1060_opts_vs_original import set_args

HEAP_END = 0x8800


def room_types(e):
    t = e.seg(0x3181)
    return {r: struct.unpack("<H", e.read(t, r * 0x44 + 7, 2))[0] for r in range(0x5C)}


def main():
    d = Xp01Diff()
    e = d.emu
    e.next_free = HEAP_END
    ds = e.seg(0x350A)
    area = e.alloc(0x400)
    set_args(e, ds, area, [])
    e.write(ds, 0x02AC, struct.pack("<H", 1))
    e.write(ds, 0x02B0, struct.pack("<H", 1))
    snap = e.snapshot()
    types = room_types(e)
    print("Raumarten:", {k: sorted(r for r in types if types[r] == k and 0 < r < 91) for k in set(types.values())})

    def poke(off, v):
        return ("POKE:0000", [ds, off, v], 0)

    def run(rooms, label):
        e.restore(snap)
        d.heap.init(0x3060, HEAP_END)
        calls = [("1060:02CF", [], 0)]
        prev = 0
        for r in rooms:
            calls += [poke(0x200E, prev), poke(0x200C, r), ("12D5:010A", [], 0)]
            prev = r
        d.check_seq(calls, label)

    only = [int(a) for a in sys.argv[1:]]
    for r in only or range(1, 91):
        run([r], "Raum %d (Art %d)" % (r, types[r]))
    if not only:
        for k in (2, 4, 7):
            rs = [r for r in range(1, 91) if types[r] == k][:3]
            if len(rs) >= 2:
                run(rs, "Wechsel Art %d %s" % (k, rs))
    sys.exit(d.report())


if __name__ == "__main__":
    main()
