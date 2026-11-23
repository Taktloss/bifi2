#!/usr/bin/env python3
"""Differenztest XP01 19B6 Verbsteuerung: verb_cancel_running (064B), walk_to_object (068A),
verb_check_second (0768), verb_start_walk (07EF), verb_apply_result (085E), verb_on_arrival
(08A7), verb_poll (098D), object_hover (0A2F), object_select (0C7A), room_exit_index (0DB0),
zone_find_by_id (0DE4), zone_next_nonexit (0E40), cursor_next_zone (0E8E), input_process
(0FB3), seq_pending_reset (13D6), panel_lock/unlock (17D4/17E2), action_escape (0465).
Raum laden und Spielfigur platzieren wie im world_update-Test. Aktionstabellen synthetisch;
Handler sind Testrümpfe "mov ax, imm; retf" (Probe: Xp01::test_stubs) mit allen
Ergebniswerten, die die Verbsteuerung unterscheidet. Zufällige Verbzustände, Zonen und
Eingabeereignisse, dazwischen world_update.
Aufruf: test_verbs_vs_original.py [RÄUME…]"""
import random
import struct
import sys

import xp01diff
from xp01diff import Xp01Diff
from test_m1060_opts_vs_original import set_args
from test_panel_vs_original import setup
from test_walk_vs_original import graphs, HEAP_END, PLAYER

NEARS = ["064B", "068A", "0768", "07EF", "085E", "08A7", "098D", "0A2F", "0C7A", "0DB0", "0DE4", "0E40", "0E8E"]
xp01diff.NEAR |= {"19B6:" + a for a in NEARS}

RESULTS = [0, 0, 1, 2, 2, 5, 6, 7, 8, 9, 10, 11, 12, 13]  # FFFF: Suche startet endlos neu
EVENTS = [1, 2, 4, 8, 0x10, 0x20, 0x80, 0x1004, 0x1020, 0x1080, 0x2030, 0xFFFF]
KEYS = [0x100, 0x105, 0x30A, 0x402, 0x303, 0x41, 0x100]


def zones(e, ds):
    ho, hs = struct.unpack("<HH", e.read(ds, 0x2D04, 4))
    if not (ho | hs):
        return []
    n, = struct.unpack("<H", e.read(hs, ho + 6, 2))
    zo, zs = struct.unpack("<HH", e.read(hs, ho, 4))
    out = []
    for k in range(n):
        o = (zo + 0x2E * k) & 0xFFFF
        w10, = struct.unpack("<H", e.read(zs, o + 0x10, 2))
        out.append((o, zs, w10 & 0xFF))
    return out


def main():
    rng = random.Random(51)
    d = Xp01Diff()
    e = d.emu
    e.next_free = HEAP_END
    ds = e.seg(0x350A)
    area = e.alloc(0x400)
    set_args(e, ds, area, [])
    e.write(ds, 0x02AC, struct.pack("<H", 1))
    e.write(ds, 0x02B0, struct.pack("<H", 1))
    stubs = e.alloc(0x100)
    for k, v in enumerate(RESULTS):
        e.write(stubs, 4 * k, bytes([0xB8, v & 0xFF, v >> 8, 0xCB]))
    handlers = [(4 * k, stubs) for k in range(len(RESULTS))]
    tabs = e.alloc(0x2000)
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
                          ("1751:0067", [], 0), ("180C:0EAB", [1], 0), ("180C:1A5B", [0x082B, e.seg(0x1F48)], 0),
                          ("POKE:0000", [ds, 0x200E, r], 0)],
                         "Raum %d laden" % r)
        if not (ok and ok[0]):
            continue
        gs = graphs(e, ds)
        ids = []
        if gs:
            g = rng.randrange(len(gs))
            ids = gs[g][1]
            d.check_seq([("15DC:0DB4", [PLAYER, ds, g, rng.choice(ids), 2], 0)], "Raum %d platzieren" % r)
        zs = zones(e, ds)
        zids = sorted({z[2] for z in zs})
        objs = zids + [1, 2, 3, 0x2F, 0x30, 0x7FFF, 0] + ids[:4]
        for k in range(60):
            def table(n):
                ents = []
                for _ in range(n):
                    o1 = rng.choice(objs + [0xFFFF, 0xFFFF, 0])
                    o2 = rng.choice(objs + [0xFFFF, 0])
                    ho, hs = rng.choice(handlers)
                    ents.append(struct.pack("<7H", 0, rng.choice([0, 0, 1, 4, 5, 9, 14]), rng.choice(EVENTS),
                                            o1, o2, ho, hs))
                return b"".join(ents) + bytes(14)
            calls = []
            if k % 6 == 0:
                for fn, base in (("1E40:0031", 0), ("1E40:000C", 0x1000)):
                    e.write(tabs, base, table(rng.randrange(0, 20)))
                    calls.append((fn, [base, tabs], 0))
            pk = lambda off, v: calls.append(("POKE:0000", [ds, off, v]))
            for _ in range(rng.randrange(1, 6)):
                op = rng.random()
                z = rng.choice(zs) if zs and rng.random() < 0.8 else (0, 0, rng.choice(objs))
                if op < 0.25:
                    pk(0x2D3A, rng.choice([0, 0, 1, 2, 2, 3, 3, 4, 5, 6, 7, 8, 9]))
                    pk(0x2D44, rng.choice([0, 1, 2, 3, 4, 5]))
                    pk(0x2D38, rng.choice([0, 1, 2, 4, 5, 9, 13]))
                    pk(0x2D48, rng.choice([0, 1, 4, 9]))
                    for off in (0x2D3C, 0x2D40):
                        pk(off, rng.choice(objs))
                    pk(0x2D46, rng.choice([0, 0, 0x10, 0x20, 0x40, 0x80, 0x100, 0x1F0, 8, 2]))
                    pk(0x2D6A, rng.choice([0, 5]))
                    pk(0x2D6C, rng.choice([0, 1]))
                    pk(0x2D4A, rng.choice([0, 0] + ids[:3] + [0x7D0 + i for i in ids[:2]]))
                    cb = rng.choice([(0, 0), (0, 0), handlers[0], handlers[2], (0x0465, e.seg(0x19B6))])
                    pk(0x2D66, cb[0])
                    pk(0x2D68, cb[1])
                    pk(0x1F38, rng.choice([0, 0, 1, 5]))
                    pk(0x1F3A, rng.choice([0, 0, 0] + objs[:3]))
                    if rng.random() < 0.2:
                        pk(0x2D3A, rng.choice([9, 0xFFFF]))
                elif op < 0.3:
                    # Cursor über Leiste/Inventar/Raum (panel_hit, inv_hit), Inventar füllen
                    pk(0x0486, rng.randrange(320))
                    pk(0x0488, rng.choice([rng.randrange(200), rng.randrange(150, 200)]))
                    if rng.random() < 0.3:
                        calls.append(("1751:090E", [rng.randrange(1, 0x30)], 0xFFFF))
                    pk(0x19A6, rng.choice([0xFFFF, 0xFFFF, 6]))
                    pk(0x19AA, rng.choice([0x303, 0x41, 0x100]))
                    pk(0x2D46, rng.choice([0, 0, 2]))
                    calls.append(("19B6:0FB3", [], 0xFFFF))
                elif op < 0.33 and zs:
                    # Zonenwort der Art 4000h (Knoten) bzw. ohne Bit 15
                    o, s, _ = rng.choice(zs)
                    calls.append(("POKE:0000", [s, (o + 0x10) & 0xFFFF, rng.choice([0x4000 | rng.choice(ids or [1]), 0x4000, 0x0012])]))
                elif op < 0.4:
                    calls.append((rng.choice(["19B6:0A2F", "19B6:0C7A", "19B6:0C7A"]), [z[2], z[0], z[1]], 0))
                elif op < 0.5:
                    fn = rng.choice(["19B6:0768", "19B6:07EF", "19B6:08A7"])
                    calls.append((fn, [], 0xFFFF if fn == "19B6:0768" else 0))
                elif op < 0.55:
                    calls.append(("19B6:068A", [z[2], z[0], z[1]], 0xFFFF))
                    calls.append(("19B6:085E", [rng.choice(RESULTS)], 0))
                elif op < 0.65:
                    calls.append(("19B6:098D", [rng.choice([0, 0, 1, 0xFFFF])], 0))
                elif op < 0.7:
                    calls.append(("19B6:064B", [rng.choice([0, 1, 2])], 0xFFFF))
                    calls.append(("19B6:0DB0", [rng.choice(objs)], 0xFFFF))
                    calls.append(("19B6:0DE4", [rng.choice(objs)], 0xFFFFFFFF))
                    calls.append(("19B6:0E40", [z[0], z[1]], 0xFFFFFFFF))
                elif op < 0.75:
                    pk(0x19B8, z[0])
                    pk(0x19BA, z[1])
                    calls.append(("19B6:0E8E", [], 0))
                elif op < 0.9:
                    pk(0x19A6, rng.choice([0xFFFF, 0xFFFF, 0, 1, 5, 6, 7, 8]))
                    pk(0x19AA, rng.choice(KEYS))
                    pk(0x19B8, z[0])
                    pk(0x19BA, z[1])
                    calls.append(("19B6:0FB3", [], 0xFFFF))
                else:
                    calls.append(("19B6:1588", [rng.choice([1, 2, 8, 30])], 0xFFFF))
            d.check_seq(calls, "Raum %d Schritt %d" % (r, k))
    sys.exit(d.report())


if __name__ == "__main__":
    main()
