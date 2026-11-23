#!/usr/bin/env python3
"""Differenztest XP01 1E40:009C actions_dispatch / 1E40:0141 actions_match: synthetische Raum-
und Globaltabellen (Verb, Maske, Objekt 1 als Objekt/Gruppe/0/−1, Objekt 2), Handler aus
portierten Funktionen ohne Seiteneffekt: 0 (kein Handler), 1F48:082B room_kind (liefert 0 →
weitersuchen), 1F48:074B layer_is_open (liefert 1, leere Raumbeschreibung). Zufällige
Zustände DS:2D38…2D42 und Ereignisbits.
Aufruf: test_actions_dispatch_vs_original.py [SEED] [ANZAHL]"""
import random
import struct
import sys

from xp01diff import Xp01Diff

EVENTS = [1, 2, 4, 8, 0x10, 0x20, 0x80, 0x1080, 0x1004, 0x1020, 0x2030, 0x3004, 0x24, 0x31]


def main():
    rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 4)
    count = int(sys.argv[2]) if len(sys.argv) > 2 else 400
    d = Xp01Diff()
    e = d.emu
    ds = e.seg(0x350A)
    rdo = e.alloc(0x40)  # leere Raumbeschreibung: keine Ebenen, keine Objekte
    e.write(ds, 0x2CFC, struct.pack("<HH", 0, rdo))
    e.write(ds, 0x200C, struct.pack("<HH", 3, 3))  # room_kind: vorheriger = aktueller → 0
    handlers = [(0, 0), (0x082B, e.seg(0x1F48)), (0x074B, e.seg(0x1F48))]
    tabs = e.alloc(0x2000)
    objs = [1, 2, 3, 0x30, 0x31, 0x45]
    groups = [1, 2, 5]
    for k in range(count):
        def table(n):
            ents = []
            for _ in range(n):
                o1 = rng.choice(objs + [(~g) & 0xFFFF for g in groups] + [0, 0, 0xFFFF])
                o2 = rng.choice(objs + [(~g) & 0xFFFF for g in groups] + [0, 0xFFFF])
                mask = rng.choice(EVENTS + [0xFFFF, rng.randrange(1, 0x10000)])
                ho, hs = rng.choice(handlers)
                ents.append(struct.pack("<7H", 0, rng.choice([0, 0, 1, 4, 5, 9, rng.randrange(15)]), mask, o1, o2, ho, hs))
            return b"".join(ents) + struct.pack("<7H", 0, 0, 0, 0, 0, 0, 0)
        calls = []
        for which, fn, base in (("room", "1E40:0031", 0), ("glob", "1E40:000C", 0x1000)):
            if rng.random() < 0.15:
                calls.append((fn, [0, 0], 0))
            else:
                e.write(tabs, base, table(rng.randrange(0, 25)))
                calls.append((fn, [base, tabs], 0))
        for off, vals in ((0x2D38, [0, 1, 4, 5, 9, rng.randrange(15)]), (0x2D3C, objs + [0x7FFF]),
                          (0x2D3E, [0, 0] + groups), (0x2D40, objs + [0]), (0x2D42, [0, 0] + groups)):
            calls.append(("POKE:0000", [ds, off, rng.choice(vals)]))
        for _ in range(rng.randrange(1, 5)):
            calls.append(("1E40:009C", [rng.choice(EVENTS)], 0xFFFF))
        d.check_seq(calls, "Fall %d" % k)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
