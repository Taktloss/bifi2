#!/usr/bin/env python3
"""Differenztest XP01 2258 (Raum 8, docs/modules/rooms/room08.md): Dialogereignisse über 186C und
ANI-Ereignisse 64h–66h; Rahmen roomtest.py. Aufruf: test_room08_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run

TABLES = [0x0360, 0x0366, 0x036C, 0x0372, 0x0378, 0x037E]


def extra(rng, ds, calls, got):
    seg = ds - 0x350A + 0x3446
    for i in range(4):  # Sequenztabellen 2DFA + 4i: null oder eine der Tabellen in 3446:03xx
        off = rng.choice([0] + TABLES)
        calls.append(("POKE:0000", [ds, 0x2DFA + 4 * i, off]))
        calls.append(("POKE:0000", [ds, 0x2DFC + 4 * i, seg if off else 0]))
    if rng.random() < 0.3:
        calls.append(("POKE:0000", [ds, 0x1796, 0xF0]))


def main():
    run(0x08, "2258", [],
        ptrs=[(0x2DEA, "show", 0xF1), (0x2DEE, "show", 0xF2), (0x2DF2, "show", 0xF3), (0x2DF6, "show", 0xF4),
              (None, "show", 0xF5)],
        words={0x2DD4: [0, 0, 1], 0x2DD6: [0, 1, 7, 0xFFFF], 0x2DD8: [0xFFFF, 0, 6], 0x2DDA: [0, 1],
               0x2DE0: [0xFFFF, 0, 2], 0x2DE2: [0, 1], 0x2DE8: [0, 0xF0]},
        items=[0x1D], dlg_values=list(range(0x0A, 0x18)) + [2, 4, 0x1C, 0x1E, 3],
        ani_values=[0x64, 0x65, 0x65, 0x66, 0x66, 1], extra=extra)


if __name__ == "__main__":
    main()
