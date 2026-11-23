#!/usr/bin/env python3
"""Differenztest XP01 2523 (Raum 20, docs/modules/rooms/room20.md): Aktionen 0053/00AF, Rückruf
0009 (Argument 0), Dialogereignisse über 186C; Rahmen roomtest.py.
Aufruf: test_room20_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run

def main():
    run(0x14, "2523", ["0009", "0053", "00AF"], ptrs=[(0x2F16, "show", 0x96)],
        bytevars={0x2BC0: [0, 1, 2, 3, 4, 5], 0x2BC1: [0, 1, 3, 4], 0x2BB4: [0, 1]},
        words={0x2F10: [0, 1, 2, 0xFFFF], 0x2F12: [0, 1, 2], 0x2F14: [0, 2, 2]},
        items=[0x11, 0x20], dlg_values=[0x0A, 0x15, 0x16, 0x17, 0x1E, 0x1F])


if __name__ == "__main__":
    main()
