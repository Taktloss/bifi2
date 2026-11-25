#!/usr/bin/env python3
"""Differenztest XP01 20A7 (Raum 3, docs/modules/rooms/room02.md): ANI-Ereignisse 64h–67h;
Rahmen roomtest.py. Aufruf: test_room03_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def main():
    run(0x03, "20A7", [], ptrs=[(None, "sprite", 0xF0)],
        ani_values=[0x64, 0x65, 0x66, 0x67, 0x68, 0x63, 1])


if __name__ == "__main__":
    main()
