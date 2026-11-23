#!/usr/bin/env python3
"""Differenztest XP01 2485 (Raum 16, docs/modules/rooms/room16.md): Aktionen, Dialogereignisse
über 186C (mit Anhalten/Fortsetzen des Dialogs), ANI-Ereignisse 100/101 über 1A75; Rahmen
roomtest.py. Aufruf: test_room16_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def main():
    run(0x10, "2485", ["000B", "0020", "0056", "00BF"],
        ptrs=[(0x2EFE, "show", 0x92), (0x2EFA, "sprite", 0x93)],
        bytevars={0x2BBB: [0, 1], 0x2BBD: [0, 1], 0x2BCE: [0, 1, 2, 3, 4, 5, 6, 7]},
        words={0x2EEE: [0, 4], 0x2EF0: [0, 2], 0x2EF2: [0, 1, 2, 4, 0xFFFF], 0x2EF4: [0, 2, 4, 0xFFFF],
               0x2F02: [0, 1, 0xFFFF], 0x2F04: [0, 1]},
        items=[0x12, 0x13, 0x1B, 0x29, 0x2B],
        dlg_values=[3, 4, 6, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x14, 0x15, 0x16, 0x17, 0x31,
                    0x32, 0x33, 0x50],
        ani_values=[100, 101, 101, 1])


if __name__ == "__main__":
    main()
