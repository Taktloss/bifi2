#!/usr/bin/env python3
"""Differenztest XP01 272B (Raum 39, docs/modules/rooms/room06.md): ANI-Ereignisse; Rahmen roomtest.py.
Aufruf: test_room39_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def main():
    run(39, "272B", [], ptrs=[(None, "sprite", 0xF0)],
        words={0x2F92: [0, 1], 0x2F94: [0, 1, 3], 0x2F90: [0, 0x50]},
        ani_values=list([0x64, 0x65, 0x66, 0x66, 0x67, 0x68, 1]))


if __name__ == "__main__":
    main()
