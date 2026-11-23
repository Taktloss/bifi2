#!/usr/bin/env python3
"""Differenztest XP01 26D7 (Raum 28, docs/modules/rooms/room28.md): Aktionen, Dialogereignisse
über 186C; Rahmen roomtest.py. Aufruf: test_room28_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def main():
    run(0x1C, "26D7", ["0009", "0033", "0059", "0074", "0082"],
        bytevars={0x2BCC: [0, 1, 2, 3], 0x2BD2: [0, 1]}, items=[5, 0x0D], dlg_values=[0x1E])


if __name__ == "__main__":
    main()
