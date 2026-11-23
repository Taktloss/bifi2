#!/usr/bin/env python3
"""Differenztest XP01 2624 (Raum 25, docs/modules/rooms/room25.md): Aktionen, Dialogereignisse
über 186C, ANI-Ereignisse −1…−3; Rahmen roomtest.py. Aufruf: test_room25_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def main():
    run(0x19, "2624", ["0007", "004C", "0072", "0098", "00C7", "00FB", "0121", "013C"],
        ptrs=[(0x2F68, "sprite", 0x9E), (0x2F64, "show", 0xF1)],
        bytevars={0x2BC9: [0, 0, 1], 0x2BCA: [0, 1, 3, 4], 0x2BD8: [0, 2, 4]},
        words={0x2F5C: [0xFFFF, 0, 1, 2], 0x2F5E: [0xFFFF, 0, 1], 0x2F60: [0, 1, 2, 3, 4], 0x2F62: [0, 0x1F]},
        items=[4, 0x0D, 0x1C], dlg_values=[0x0A, 0x0B, 0x0C, 0x0D, 0x1E, 0x1F, 0x20, 1, 2, 4, 6],
        ani_values=[0xFFFF, 0xFFFE, 0xFFFD, 1])


if __name__ == "__main__":
    main()
