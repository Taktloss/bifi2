#!/usr/bin/env python3
"""Differenztest XP01 27A9 (Zelle 46, docs/modules/rooms/room41.md): Aktionen und Dialogereignisse
über 186C; Rahmen roomtest.py. Aufruf: test_room46_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def main():
    run(0x2E, "27A9", ["0005", "004A"],
        bytevars={0x2BD6: [0, 1, 2]},
        words={0x2FA6: [0, 3]},
        items=[0x1B, 0x1B], dlg_values=[0x1E, 0x1F, 0x1D], ani_values=[1])


if __name__ == "__main__":
    main()
