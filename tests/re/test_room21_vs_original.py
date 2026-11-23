#!/usr/bin/env python3
"""Differenztest XP01 254F (Raum 21, docs/modules/rooms/room21.md): Aktionen 0005/0059 (mit
19B6:16C4/164D), Dialogereignisse über 186C; Rahmen roomtest.py.
Aufruf: test_room21_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run

def main():
    run(0x15, "254F", ["0005", "0059"], ptrs=[(0x2F1C, "sprite", 0x97)],
        bytevars={0x2BC2: [0, 1, 2, 3, 4, 5], 0x2BC3: [0, 1]},
        words={0x2F1A: [0, 2, 2]}, items=[8, 8, 0x0E],
        dlg_values=[3, 0x18, 0x0A], ani_values=[100, 1])


if __name__ == "__main__":
    main()
