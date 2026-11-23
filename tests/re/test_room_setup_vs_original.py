#!/usr/bin/env python3
"""Differenztest XP01 19B6 room_setup (0212), game_frame (01E9), room_leave (018E) sowie
16E3:047E/04EF (Suche nach Ebenen-Sprites/Objekten) und 1F48:074B/0784/08AA/096E (Ebenen
zeigen/verstecken/Bild setzen): Raum betreten wie im room_show-Test, room_setup mit
verschiedenen Einstiegen (Knoten, Türen 6Eh…7Bh, −1, 0) und mit/ohne Spielfigur (DS:1ED8),
dann Bildfolgen über game_frame mit dt aus DS:1CEA, Ebenenaufrufe, am Ende room_leave.
Ganzer Speicher inkl. Bildschirm A000 und DAC.
Aufruf: test_room_setup_vs_original.py [RÄUME…]"""
import random
import struct
import sys

import xp01diff
from xp01diff import Xp01Diff
from test_m1060_opts_vs_original import set_args
from test_room_load_vs_original import room_types
from test_panel_vs_original import setup
from test_walk_vs_original import graphs

HEAP_END = 0x7780
xp01diff.NEAR |= {"19B6:0042"}


def layer_ids(e, ds):
    """+13 ids of the static layer sprites and the room objects."""
    ho, hs = struct.unpack("<HH", e.read(ds, 0x2CFC, 4))
    nl, = struct.unpack("<H", e.read(hs, ho + 0x0C, 2))
    lo, ls = struct.unpack("<HH", e.read(hs, ho + 0x18, 4))
    ids = set()
    for i in range(nl):
        eo, es = struct.unpack("<HH", e.read(ls, lo + 0x14 * i + 0x0C, 4))
        n, = struct.unpack("<H", e.read(ls, lo + 0x14 * i + 2, 2))
        for k in range(n):
            ids.add(e.read(es, eo + 0x20 * k + 0x13, 1)[0])
    oo, os_ = struct.unpack("<HH", e.read(hs, ho + 0x14, 4))
    no, = struct.unpack("<H", e.read(hs, ho + 0x0E, 2))
    objs = {e.read(os_, oo + 0x30 * k + 0x13, 1)[0] for k in range(no)}
    return sorted(ids - {0}), sorted(objs - {0})


def main():
    rng = random.Random(17)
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
    rooms = [int(a) for a in sys.argv[1:]] or [q for q in range(1, 0x5C) if types[q] != 0]
    for ri, r in enumerate(rooms):
        e.restore(snap)
        e.next_free = free
        d.heap.init(0x3060, HEAP_END)
        setup(d, rng)
        e.write(e.seg(0x303D), 2, struct.pack("<I", rng.getrandbits(32)))
        e.write(0xA000, 0, bytes(rng.randrange(256) for _ in range(64000)))
        e.write(clip, 0, bytes(rng.randrange(256) for _ in range(16)))
        player = rng.choice([1, 1, 0])
        ok = d.check_seq([("2819:0C80", [], 0xFFFF), ("1060:02CF", [], 0), ("173C:0007", [], 0),
                          ("1751:000D", [], 0), ("POKE:0000", [ds, 0x200E, 0], 0), ("POKE:0000", [ds, 0x200C, r], 0),
                          ("19B6:0004", [], 0), ("180C:0EAB", [1], 0),
                          ("POKE:0000", [ds, 0x19E4, 0]), ("POKE:0000", [ds, 0x19E6, clip]),
                          ("POKE:0000", [ds, 0x02C4, 0]), ("POKE:0000", [ds, 0x02C6, 0xA000])],
                         "Raum %d laden (Art %d)" % (r, types[r]))
        if not (ok and ok[0]):
            continue
        lids, oids = layer_ids(e, ds)
        nodes = [i for _, ids in graphs(e, ds) for i in ids]
        arg = rng.choice([0xFFFF, 0, 0xFFFE] + [rng.choice(nodes) for _ in range(2) if nodes] +
                         [i for i in lids if 0x6E <= i <= 0x7B] * 2 + [rng.choice([0x6E, 0x72, 0x78, 0x79, 0x7A, 0x7B])])
        g = rng.randrange(len(graphs(e, ds))) if graphs(e, ds) else None
        calls = [("POKE:0000", [ds, 0x1ED8, player])]
        if g is not None and player:
            calls.append(("15DC:0DB4", [0x176E, ds, g, rng.choice(nodes), 2], 0xFFFF))
        calls.append(("19B6:0212", [r, arg], 0))
        d.check_seq(calls, "Raum %d room_setup(%d, %d)" % (r, r, arg if arg < 0x8000 else arg - 0x10000))
        d.check_seq([("POKE:0000", [ds, 0x200E, rng.choice([0, r])]), ("19B6:00BB", [], 0)], "Raum %d room_show" % r)
        ids = lids + oids + [rng.randrange(256)]
        for k in range(8):
            calls = []
            for _ in range(rng.randrange(1, 4)):
                op = rng.random()
                if op < 0.25:
                    calls.append((rng.choice(["16E3:047E", "16E3:04EF"]), [rng.choice(ids)], 0xFFFFFFFF))
                elif op < 0.4:
                    calls.append(("1F48:074B", [rng.choice(ids)], 0xFFFF))
                elif op < 0.6:
                    calls.append((rng.choice(["1F48:0784", "1F48:08AA"]), [rng.choice((lids or ids) + [0xEE])], 0xFFFFFFFF))
                elif op < 0.75:
                    calls.append(("1F48:096E", [rng.choice(lids or ids), rng.choice([0, 1, 2, 0xFFFF])], 0xFFFFFFFF))
                else:
                    calls.append(("POKE:0000", [ds, 0x1CEA, rng.choice([0, 0, 1, 2, 8, 30])]))
                    calls.append(("19B6:01E9", [], 0))
            d.check_seq(calls, "Raum %d Bild %d" % (r, k))
        d.check_seq([("POKE:0000", [ds, 0x200C, rng.choice([r, (r % 0x5B) + 1])]), ("19B6:018E", [], 0)],
                    "Raum %d room_leave" % r)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
