#!/usr/bin/env python3
"""Differenztest XP01 2379 (Raum 11, docs/modules/rooms/room11.md): Aktion, Dialogereignisse über
186C und ANI-Ereignisse −1/−2; Rahmen roomtest.py. Aufruf: test_room11_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def main():
    run(0x0B, "2379", ["0005"],
        ptrs=[(0x2E96, "sprite", 0xF2), (0x2E9A, "sprite", 0xF0), (0x2E9E, "sprite", 0xF4),
              (0x2EA2, "sprite", 0xF6), (0x2EA6, "sprite", 0xF8), (None, "sprite", 0xF9)],
        words={0x18AA: [0, 1, 2, 3, 4], 0x2E8E: [0, 1, 2, 3, 4, 5], 0x2E92: [0, 1, 2],
               0x2E70: [0, 1], 0x2E72: [0, 1, 2], 0x2E7A: [0, 3, 4], 0x2E7C: [0, 1, 2], 0x2E7E: [0, 2, 7],
               0x2E80: [0, 1], 0x2E82: [0, 1], 0x2E84: [0, 3, 4], 0x2E86: [0, 1], 0x2E8C: [0, 1]},
        items=[0x11], dlg_values=list(range(0x0A, 0x19)) + [1, 2, 3, 4, 0x0D],
        ani_values=[0xFFFF, 0xFFFE, 1])


if __name__ == "__main__":
    main()
