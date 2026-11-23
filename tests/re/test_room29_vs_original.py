#!/usr/bin/env python3
"""Differenztest XP01 26EB (Raum 29, docs/modules/rooms/room29.md): Aktionen, Dialogereignisse
über 186C (Pause/Fortsetzen), ANI-Ereignisse 100/101; Rahmen roomtest.py.
Aufruf: test_room29_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def main():
    run(0x1D, "26EB", ["000D", "0028", "003D"],
        ptrs=[(0x2F80, "show", 0xF2), (0x2F84, "show", 0xF1), (0x2F88, "show", 0xF0)],
        bytevars={0x2BDA: [0, 1]},
        words={0x2F7C: [0xFFFF, 1, 2, 3, 4], 0x2F7E: [0, 0xFFFF, 0xFFFE, 0xFA0]},
        items=[0x26, 0x0E], dlg_values=[1, 2, 3, 4, 0x0A, 0x0B, 0x0C, 0x0D, 0x27],
        ani_values=[100, 101, 1])


if __name__ == "__main__":
    main()
