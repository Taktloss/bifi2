#!/usr/bin/env python3
"""Differenztest XP01 1FE3 (globale Standard-Aktionen, docs/modules/actions.md): Raum betreten
wie im room_setup-Test, dann je Fall zufällige Objekt-/Gruppennummer (DS:2D3C/2D3E), Zone
(DS:2D5E: 0 oder Hilfsrecord mit Texten/Nullzeigern), Inventar, Merker 1F3A/1796/2B9B/2BA2/
2BAC/2D3A/2D46/2D4A und Aufruf eines Handlers mit Rückgabewert. Ganzer Speicher.
Aufruf: test_glob_actions_vs_original.py [RÄUME…]"""
import random
import struct
import sys

import xp01diff
from xp01diff import Xp01Diff
from test_m1060_opts_vs_original import set_args
from test_room_load_vs_original import room_types
from test_panel_vs_original import setup
from test_room_setup_vs_original import layer_ids

HEAP_END = 0x7780
xp01diff.NEAR |= {"19B6:0042"}

HANDLERS = ["0112", "013E", "014E", "0172", "0180", "0190", "01AC", "01BC", "01D7", "01F3", "020F",
            "0233", "0257", "02B1", "02E6", "030A", "0318", "0326", "0334", "037D", "03BB", "0404",
            "04AE", "0518", "05F6", "063F", "068F", "06FD", "0718", "0733", "07D2", "083A"]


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
    zone = e.alloc(0x40)
    texts = e.alloc(0x100)
    e.write(texts, 0, b"Das ist ein Test.\0Noch ein Satz, etwas laenger als der erste.\0")
    snap = e.snapshot()
    free = e.next_free
    types = room_types(e)
    rooms = [int(a) for a in sys.argv[1:]] or [1, 4, 5, 8, 12, 18, 20, 30, 36, 41, 60]
    for r in rooms:
        if types[r] == 0:
            continue
        e.restore(snap)
        e.next_free = free
        d.heap.init(0x3060, HEAP_END)
        setup(d, rng)
        e.write(e.seg(0x303D), 2, struct.pack("<I", rng.getrandbits(32)))
        e.write(clip, 0, bytes(rng.randrange(256) for _ in range(16)))
        ok = d.check_seq([("2819:0C80", [], 0xFFFF), ("1060:02CF", [], 0), ("173C:0007", [], 0),
                          ("1751:000D", [], 0), ("POKE:0000", [ds, 0x200E, 0], 0), ("POKE:0000", [ds, 0x200C, r], 0),
                          ("19B6:0004", [], 0), ("POKE:0000", [ds, 0x200E, r], 0), ("180C:0EAB", [1], 0),
                          ("POKE:0000", [ds, 0x19E4, 0]), ("POKE:0000", [ds, 0x19E6, clip]),
                          ("POKE:0000", [ds, 0x02C4, 0]), ("POKE:0000", [ds, 0x02C6, 0xA000]),
                          ("POKE:0000", [ds, 0x1ED8, 1]), ("19B6:0212", [r, 0xFFFF], 0)],
                         "Raum %d laden (Art %d)" % (r, types[r]))
        if not (ok and ok[0]):
            continue
        # Raum-eigene Dialoghandler (z. B. 20BC:030C) sind nicht Gegenstand dieses Tests:
        # Standard-Handler 19B6:1BD2 (retf) einsetzen.
        d.check_seq([("POKE:0000", [ds, 0x1ECE, 0x1BD2]), ("POKE:0000", [ds, 0x1ED0, e.seg(0x19B6)])], "Raum %d Handler" % r)
        lids, oids = layer_ids(e, ds)
        exits = [e.read(e.seg(0x3181), r * 0x44 + 9 + i, 1)[0] for i in range(16)]
        exits = [x for x in exits if x] or [0x6E]
        objs = lids + oids + exits * 2 + [0, 0x7FFF, rng.randrange(0x30, 0x100)]
        for k in range(100):
            o = rng.choice(objs) if rng.random() < 0.7 else rng.randrange(1, 0x30)
            calls = []
            for off, v in ((0x2D3C, o), (0x2D3E, rng.choice([0, 1, 2, 5, 7, rng.randrange(10)])),
                           (0x1F3A, rng.choice([o, 0, rng.choice(objs)])), (0x1796, rng.choice([o, 0])),
                           (0x2D3A, rng.choice([0, 1, 4, 7, 8])), (0x2D46, rng.randrange(0x10000)),
                           (0x2D4A, rng.choice([0, o + 0x7D0, 0x7D0, 0x100, 0x800]) & 0xFFFF)):
                calls.append(("POKE:0000", [ds, off, v]))
            for off in (0x2B9B, 0x2BA2, 0x2BAC):  # Bytevariablen: Wortschreiben mit Nachbarbyte
                lo = rng.choice([0, 1, 2])
                hi = e.read(ds, off + 1, 1)[0]
                calls.append(("POKE:0000", [ds, off, lo | hi << 8]))
            if rng.random() < 0.6:
                calls.append(("POKE:0000", [ds, 0x2D5E, 0]))
                calls.append(("POKE:0000", [ds, 0x2D60, 0]))
            else:
                for f in range(0x1A, 0x2E, 4):
                    t = rng.choice([0, 0, 0x12])
                    calls.append(("POKE:0000", [zone, f, t]))
                    calls.append(("POKE:0000", [zone, f + 2, texts if t else 0]))
                calls.append(("POKE:0000", [zone, 4, rng.randrange(0x10000)]))
                calls.append(("POKE:0000", [ds, 0x2D5E, 0]))
                calls.append(("POKE:0000", [ds, 0x2D60, zone]))
            for item in rng.sample(range(1, 0x30), rng.randrange(0, 4)):
                calls.append((rng.choice(["1751:090E", "1751:099D"]), [item], 0xFFFF))
            if rng.random() < 0.3:  # Gegenstand im Besitz (Zweige „besitzt“)
                calls.append(("1751:090E", [o], 0xFFFF))
            h = rng.choice(HANDLERS + ["000E", "0848", "088A"] + ["0404", "04AE", "0518", "0733", "000E"] * 3)
            arg = rng.choice([0, 0, 1, o])
            calls.append(("1FE3:" + h, [arg], 0 if h == "088A" else 0xFFFF))  # 088A: void
            d.check_seq(calls, "Raum %d Fall %d 1FE3:%s(o=%X)" % (r, k, h, o))
    sys.exit(d.report())


if __name__ == "__main__":
    main()
