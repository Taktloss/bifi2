#!/usr/bin/env python3
"""Differenztest XP01 22C1 (Raum 9, docs/modules/rooms/room09.md): Aktionen und Dialogereignisse
über 186C; Rahmen roomtest.py. Aufruf: test_room09_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def main():
    run(0x09, "22C1", ["0007", "003F", "0077", "00AF", "00E7", "011F", "0134", "0152"],
        ptrs=[(0x2E2A, "show", 0x88), (0x2E2E, "show", 0x89), (0x2E32, "show", 0x8A),
              (0x2E36, "show", 0x8B), (0x2E3A, "show", 0x8C), (0x2E3E, "show", 0xF5)],
        bytevars={0x2BAF: [0, 1], 0x2BB0: [0, 1], 0x2BB1: [0, 1], 0x2BB2: [0, 1], 0x2BB3: [0, 1],
                  0x2BAD: [0, 1, 2]},
        words={0x2E10: [0, 0x3F, 0x7F, 0x15, 0xFFFF], 0x2E1E: [0xFFFF, 0, 1], 0x2E20: [0xFFFF, 2],
               0x2E22: [0, 1], 0x2E24: [0xFFFF, 3], 0x2E26: [0, 1], 0x2E28: [0xFFFF, 3],
               0x2E12: [0xFFFF, 0, 1], 0x2E14: [0xFFFF, 2], 0x2E1C: [0xFFFF, 0],
               0x2E0A: [0, 1], 0x2E0C: [0, 1], 0x2E0E: [0, 5]},
        items=[0x13, 0x14], dlg_values=[0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 3, 4, 5, 6, 0x47],
        ani_values=[1])


if __name__ == "__main__":
    main()
