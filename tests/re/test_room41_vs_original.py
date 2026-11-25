#!/usr/bin/env python3
"""Differenztest XP01 2776 (Zelle 41, docs/modules/rooms/room41.md): Aktionen und Dialogereignisse
über 186C; Rahmen roomtest.py. Aufruf: test_room41_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def main():
    run(0x29, "2776", ["0002", "0012"],
        ptrs=[(0x2FA2, "show", 0xF4), (0x2F9E, "object", 0xFE)],
        words={0x2F9C: [0, 1, 2, 3]},
        dlg_values=list(range(0x0A, 0x0F)) + [2, 3, 6], ani_values=[1])


if __name__ == "__main__":
    main()
