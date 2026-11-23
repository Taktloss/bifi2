#!/usr/bin/env python3
"""Differenztest XP01 24DE (Raum 17, docs/modules/rooms/room17.md): Aktionen, Dialogereignisse
über 186C; Rahmen roomtest.py. Aufruf: test_room17_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def main():
    run(0x11, "24DE", ["0000", "001B", "0027"], ptrs=[(0x2F0A, "show", 0x94)],
        bytevars={0x2BBE: [0, 1, 2, 3, 4], 0x2BA6: [1, 2, 3], 0x2BA7: [0, 1]},
        words={0x2F06: [0, 1, 0xFFFF], 0x2F08: [0, 2, 2]}, dlg_values=[3, 4, 5])


if __name__ == "__main__":
    main()
