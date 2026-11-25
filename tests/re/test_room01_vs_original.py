#!/usr/bin/env python3
"""Differenztest XP01 207A (Raum 1, docs/modules/rooms/room01.md): Lauf-Rückruf 0008 und
Dialogereignisse über 186C; Rahmen roomtest.py. Aufruf: test_room01_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def extra(rng, ds, calls, got):
    if rng.random() < 0.3:
        calls.append(("207A:0008", [rng.choice([0, 0, 1, 0x7F])], 0xFFFF))


def main():
    run(0x01, "207A", [],
        ptrs=[(0x2D72, "sprite", 0xF2), (0x2D76, "sprite", 0xEA), (0x2D7A, "sprite", 0xEE),
              (0x2D7E, "sprite", 0xE6)],
        words={0x2D70: [0xFFFF, 0, 1, 2]},
        dlg_values=[0, 1, 2, 3, 4], ani_values=[1], extra=extra)


if __name__ == "__main__":
    main()
