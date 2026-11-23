#!/usr/bin/env python3
"""Differenztest XP01 245B (Raum 15, docs/modules/rooms/room15.md): Aktionen, Dialogereignisse
über 186C; Rahmen roomtest.py. Aufruf: test_room15_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def main():
    run(0x0F, "245B", ["000D", "006E", "00C0", "00D1"], ptrs=[(0x2EE8, "show", 0x91)],
        bytevars={0x2BB6: [0, 1, 2, 3, 4, 5, 6], 0x2BBA: [0, 1]},
        words={0x2EE2: [0, 2, 0xFFFF], 0x2EE4: [0, 2, 3], 0x2EE6: [0, 2, 2], 0x2EEC: [0, 3]},
        items=[0x16, 0x20, 0x16, 0x20, 3, 5], dlg_values=[0x0A, 0x10, 0x11, 0x13])


if __name__ == "__main__":
    main()
