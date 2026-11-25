#!/usr/bin/env python3
"""Differenztest XP01 2187 (Raum 6, docs/modules/rooms/room06.md): ANI-Ereignisse; Rahmen roomtest.py.
Aufruf: test_room06_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def main():
    run(6, "2187", [], ptrs=[(0x2DAA, "sprite", 0xF0)],
        words={0x2DB2: [0, 1, 2, 3, 4], 0x2DB0: [0, 5, 0x1E], 0x2DAE: [0, 1, 2, 3], 0x183E: [0, 1], 0x02B0: [0, 1]},
        ani_values=list(range(0x63, 0x6F)))


if __name__ == "__main__":
    main()
