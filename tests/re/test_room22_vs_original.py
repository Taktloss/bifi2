#!/usr/bin/env python3
"""Differenztest XP01 256B (Raum 22, docs/modules/rooms/room22.md): Aktionen und Dialogereignisse
über 186C; Rahmen roomtest.py. Aufruf: test_room22_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def main():
    run(0x16, "256B", ["000A", "0052", "00CA", "011B", "013B", "0165", "018C", "01AC", "01D4",
                       "0202", "0254", "026F", "0289"],
        ptrs=[(0x2F20, "show", 0x8D)],
        bytevars={0x2BBF: [0, 1, 2, 3, 4, 5], 0x2BC6: [0, 1], 0x2BD5: [0, 2, 4], 0x2BDB: [0, 3, 4],
                  0x2BC4: [0, 4, 5], 0x2BD4: [0, 1], 0x2BA6: [0, 3, 3], 0x2BA4: [0, 1], 0x2BA8: [0, 2]},
        words={0x2D48: [0], 0x2D38: [0]},
        items=[4, 9, 0x17, 0x17], dlg_values=[0x19, 0x18, 1],
        ani_values=[1])


if __name__ == "__main__":
    main()
