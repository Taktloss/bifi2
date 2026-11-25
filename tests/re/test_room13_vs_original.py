#!/usr/bin/env python3
"""Differenztest XP01 23FA (Raum 13, docs/modules/rooms/room06.md): ANI-Ereignisse; Rahmen roomtest.py.
Aufruf: test_room13_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def main():
    run(13, "23FA", [], ptrs=[(None, "sprite", 0xF0)],
        words={0x2EBE: [0, 1, 3, 4], 0x02B0: [0, 1]},
        ani_values=list([0x64, 0x65, 0x66, 0x66, 0x67, 1]))


if __name__ == "__main__":
    main()
