#!/usr/bin/env python3
"""Differenztest XP01 2340 (Raum 10, docs/modules/rooms/room10.md): Aktion und Dialogereignisse
über 186C; Rahmen roomtest.py. Aufruf: test_room10_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def main():
    run(0x0A, "2340", ["0008"],
        ptrs=[(0x2E60, "sprite", 0xF4), (0x2E64, "sprite", 0xF0), (0x2E68, "sprite", 0xF2),
              (0x2E6C, "sprite", 0xF6)],
        words={0x18A8: [0, 1, 2, 3, 4, 5], 0x2E5A: [0, 1, 2, 3, 4], 0x2E5C: [0, 1, 2, 3, 4],
               0x2E42: [0, 1], 0x2E44: [0, 1], 0x2E46: [0, 1], 0x2E4A: [0, 1, 3], 0x2E4C: [0, 2],
               0x2E4E: [0, 1, 4]},
        dlg_values=list(range(0x0A, 0x12)) + [1, 2, 3, 4],
        ani_values=[1])


if __name__ == "__main__":
    main()
