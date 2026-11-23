#!/usr/bin/env python3
"""Differenztest XP01 15DC (Wegesystem) und 12AF:0035 walk_advance mit echten NOD-Graphen:
Raum betreten, Spielfigur (DS:176E) per actor_place_on_graph auf einen Graphen setzen, dann
zufällige walk_start-Ziele, viele walk_update/sprites_update-Schritte, dazwischen walk_stop,
actor_halt, walk_to, nod_block/nod_unblock, actor_relink/detach, walk_to_node, room_redraw
und die near-Funktionen direkt. Ganzer Speicher inkl. Rückpuffer.
Aufruf: test_walk_vs_original.py [RÄUME…]"""
import random
import struct
import sys

import xp01diff
from xp01diff import Xp01Diff
from test_m1060_opts_vs_original import set_args
from test_panel_vs_original import setup

HEAP_END = 0x7780
xp01diff.NEAR |= {"15DC:000E", "15DC:0039", "15DC:0164", "15DC:01C3", "15DC:025E", "15DC:02C6", "15DC:0300",
                  "15DC:03D1", "15DC:0EAF"}
PLAYER = 0x176E


def graphs(e, ds):
    """[(graph far ptr, [node ids])] of the room's NOD."""
    o, s = struct.unpack("<HH", e.read(ds, 0x2D10, 4))
    if not (o or s):
        return []
    n, = struct.unpack("<H", e.read(s, o, 2))
    out = []
    for i in range(n):
        g = o + 4 + 0x2E * i
        cnt, = struct.unpack("<H", e.read(s, g, 2))
        no, ns = struct.unpack("<HH", e.read(s, g + 4, 4))
        ids = [struct.unpack("<H", e.read(ns, no + 16 * k + 8, 2))[0] for k in range(cnt)]
        out.append(((s, g), ids))
    return out


def main():
    rng = random.Random(21)
    d = Xp01Diff()
    e = d.emu
    e.next_free = HEAP_END
    ds = e.seg(0x350A)
    area = e.alloc(0x400)
    set_args(e, ds, area, [])
    e.write(ds, 0x02AC, struct.pack("<H", 1))
    e.write(ds, 0x02B0, struct.pack("<H", 1))
    snap = e.snapshot()
    free = e.next_free
    rooms = [int(a) for a in sys.argv[1:]] or list(range(1, 0x5C))
    for r in rooms:
        e.restore(snap)
        e.next_free = free
        d.heap.init(0x3060, HEAP_END)
        setup(d, rng)
        e.write(e.seg(0x303D), 2, struct.pack("<I", rng.getrandbits(32)))
        ok = d.check_seq([("2819:0C80", [], 0xFFFF), ("1060:02CF", [], 0), ("173C:0007", [], 0),
                          ("1751:000D", [], 0), ("POKE:0000", [ds, 0x200E, 0], 0), ("POKE:0000", [ds, 0x200C, r], 0),
                          ("19B6:0004", [], 0), ("16E3:01E1", [], 0)], "Raum %d laden" % r)
        gs = graphs(e, ds)
        if not gs or not (ok and ok[0]):
            continue
        g = rng.randrange(len(gs))
        ids = gs[g][1]
        d.check_seq([("15DC:0DB4", [PLAYER, ds, g, rng.choice(ids), rng.choice([0, 1, 2, 3, 0xFFFF, 0xFFFD])], 0)],
                    "Raum %d platzieren" % r)
        for k in range(40):
            calls = []
            for _ in range(rng.randrange(2, 8)):
                op = rng.random()
                if op < 0.2:
                    calls.append(("15DC:05C8", [PLAYER, ds, rng.choice(ids + [0x7FFF]), rng.choice([0, 1, 2, 3, 0xFFFF])], 0xFFFF))
                elif op < 0.55:
                    dt = rng.choice([1, 2, 4, 8, 16, 30, 60, 200])
                    calls.append(("15DC:0838", [dt], 0))
                    if rng.random() < 0.5:
                        calls.append(("13F7:02D0", [dt], 0))
                elif op < 0.6:
                    calls.append(("15DC:0B56", [PLAYER, ds, rng.choice([0, 1, 2, 3])], 0))
                elif op < 0.64:
                    calls.append(("15DC:0FB0", [PLAYER, ds], 0))
                elif op < 0.68:
                    calls.append(("15DC:0B92", [PLAYER, ds, rng.choice(ids + [0x7FFF]),
                                                rng.choice([0, 1, 2, 3, 0xFFFF, 0xFFFE, 0xFFFD, 0xFFF0])], 0xFFFF))
                elif op < 0.74:
                    fn = rng.choice(["15DC:0EFD", "15DC:0F57", "15DC:0F57"])
                    calls.append((fn, [PLAYER, ds, rng.choice(ids)], 0))
                elif op < 0.77:
                    calls.append((rng.choice(["15DC:0D6A", "15DC:0D6A", "15DC:0D95"]), [PLAYER, ds], 0))
                elif op < 0.80:
                    calls.append(("15DC:0FF2", [rng.choice([0, 1, 2, 3, 4])], 0xFFFF))
                elif op < 0.82:
                    calls.append(("15DC:105F", [], 0))
                elif op < 0.85:
                    gi = rng.randrange(len(gs) + 1)
                    calls.append(("15DC:0DB4", [PLAYER, ds, gi, rng.choice(gs[gi][1] if gi < len(gs) else ids),
                                                rng.choice([0, 1, 2, 3, 0xFFFF])], 0xFFFF))
                    if gi < len(gs):
                        ids = gs[gi][1]
                elif op < 0.88:
                    calls.append(("15DC:02C6", [PLAYER, ds, rng.choice([0, 1, 2, 3, 4, 5, 6, 7])], 0))
                    calls.append(("POKE:0000", [ds, PLAYER, rng.choice([3, 3, 6, 7, 1])]))
                elif op < 0.90:
                    calls.append((rng.choice(["15DC:01C3", "15DC:025E"]), [PLAYER, ds, rng.choice([0, 2, 3, 4, 5, 6, 9])], 0))
                elif op < 0.92:
                    calls.append(("15DC:000E", [rng.choice(ids + [0x7FFF])], 0xFFFF))
                elif op < 0.94:
                    calls.append(("12AF:0035", [PLAYER, ds, rng.choice([0, 1, 5, 0x7FFF, 0xFFFF])], 0xFFFF))
                elif op < 0.96:
                    calls.append(("1000:01E2", [rng.getrandbits(16), rng.getrandbits(16),
                                                rng.choice([1, 3, 0xFFFF, rng.getrandbits(16) | 1]),
                                                rng.choice([0, 0, 0xFFFF, rng.getrandbits(16)])], 0xFFFFFFFF))
                else:
                    calls.append(("16E3:01E1", [], 0))
                    calls.append(("2C3C:1FA4", [], 0))
            d.check_seq(calls, "Raum %d Schritt %d" % (r, k))
    sys.exit(d.report())


if __name__ == "__main__":
    main()
