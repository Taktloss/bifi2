#!/usr/bin/env python3
"""Differenztest XP01 26A0 (Raum 27, docs/modules/rooms/room27.md): Aktionen, Dialogereignisse
über 186C, ANI-Ereignis 100; Rahmen roomtest.py. Tür 7Bh zufällig offen/zu (Bit 1 von +2). Aufruf: test_room27_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def door(rng, ds, calls, got):
    p = got[("sprite", 0x7B)]
    if p and rng.random() < 0.5:
        calls.append(("POKE:0000", [p >> 16, (p & 0xFFFF) + 2, rng.choice([0, 2, 0x82, 0x80])]))


def main():
    run(0x1B, "26A0", ["000C", "0027", "0042", "0084", "0092", "00C9"],
        ptrs=[(0x2F78, "show", 0xA1), (None, "sprite", 0x7B)], extra=door,
        bytevars={0x2BCC: [0, 1, 2, 3, 4], 0x2BD3: [0, 1, 2], 0x2BB8: [0, 1]},
        words={0x2F72: [0xFFFF, 1, 3, 4], 0x2F74: [1, 2, 3], 0x2F76: [0, 2, 2]},
        items=[0x26], dlg_values=[0x0A, 0x0B, 0x0C, 0x25], ani_values=[100, 1])


if __name__ == "__main__":
    main()
