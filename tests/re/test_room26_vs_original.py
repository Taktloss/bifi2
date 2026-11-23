#!/usr/bin/env python3
"""Differenztest XP01 267B (Raum 26, docs/modules/rooms/room26.md) samt Rolltext 1284
(docs/modules/textroll.md): roll_build einmal, dann je Fall Aktionen, Dialogereignisse über 186C,
Rückruf 267B:015B (Phase 0/1) und roll_seek/roll_draw; Rahmen roomtest.py.
Aufruf: test_room26_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def roll(rng, ds, calls, got):
    for _ in range(rng.randrange(0, 6)):
        r = rng.random()
        if r < 0.6:
            calls.append(("267B:015B", [0, 0, rng.choice([0, 0, 0, 1])], 0))
        elif r < 0.8:
            calls.append(("1284:0001", [rng.choice([0, 1, 0x40, 0x100, rng.randrange(0x800)])], 0xFFFF))
        else:
            calls.append(("1284:0079", [], 0))


def main():
    run(0x1A, "267B", ["0003", "0029", "004F", "006A"],
        bytevars={0x2BAD: [0, 1, 2], 0x2BCB: [0, 1]},
        words={0x2F6C: [0, 0, 1, 2, 5], 0x2F70: [0, 1, 2, 0x20, 0x1FF, 0x200, 0x300]},
        items=[0x1F], dlg_values=[0x24, 0x1E], extra=roll,
        prepare=[("1284:015E", [], 0xFFFF), ("POKE:0000", ["DS", 0x2F6E, 0x200], 0)])


if __name__ == "__main__":
    main()
