#!/usr/bin/env python3
"""Differenztest XP01 23CD (Raum 12, docs/modules/rooms/room12.md): Dialogereignisse über 186C und
ANI-Ereignisse 64h/65h; Rahmen roomtest.py. Aufruf: test_room12_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def main():
    run(0x0C, "23CD", [],
        ptrs=[(0x2EB8, "show", 0x8D), (0x2EB4, "show", 0xF0), (0x2EB0, "show", 0x8E)],
        words={0x2EAA: [0xFFFF, 0, 1, 4], 0x2EAC: [0xFFFF, 0, 1], 0x2EAE: [0xFFFF, 0xFFFE, 0, 4],
               0x2EBC: [0, 0xFA0]},
        items=[0x27], dlg_values=list(range(0x0A, 0x0F)) + [1, 2, 3, 4, 6, 0xFFFE],
        ani_values=[0x64, 0x64, 0x65, 1], extra=lambda rng, ds, calls, got: calls.append(
            ("POKE:0000", [ds, 0x1796, rng.choice([0xFA0, 0xFA1, 0])])) if rng.random() < 0.4 else None)


if __name__ == "__main__":
    main()
