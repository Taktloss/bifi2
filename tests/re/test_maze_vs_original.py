#!/usr/bin/env python3
"""Differenztest XP01 2746 (Labyrinth, docs/modules/rooms/maze.md): Aktionen 0006/0016/006E,
Dialogereignis Raum 79 und die near-Funktionen des Wegweisers (00A4, 00F6, 0188, 01FE) auf
zufällig vorbelegter Tabelle 3446:0B48; Rahmen roomtest.py.
Aufruf: test_maze_vs_original.py [SEED] [ANZAHL]

maze_compute_dirs kopiert ein nie beschriebenes Stackbyte nach 3446:0BA3 (Original); der Test
setzt es danach in beiden Speichern auf 0."""
from roomtest import run

T = 0x0B48


def extra(rng, ds, calls, got):
    seg = ds - 0x350A + 0x3446
    if rng.random() < 0.5:
        calls.append(("POKE:0000", [ds, 0x200E, rng.choice([0x28, 0x29, 0x2A, 0x30, 0x4F, 0x5A, 0x10])]))
        for _ in range(rng.randrange(1, 6)):
            r = rng.randrange(0x28, 0x5B)
            calls.append(("POKE:0000", [seg, T + r, rng.choice([0, 1, 2, 3, 4, 5, 0xFE]) | rng.choice([0, 3, 0xFE]) << 8]))
    op = rng.random()
    if op < 0.15:
        calls.append(("POKE:0000", [seg, T + 0x28, 0x58 | rng.choice([0, 1]) << 8]))
        calls.append(("2746:01FE", [], 0))
    elif op < 0.3:
        calls.append(("2746:0188", [], 0))
    elif op < 0.45:
        calls.append(("2746:00F6", [rng.randrange(0x28, 0x5B)], 0))
    elif op < 0.6:
        calls.append(("2746:00A4", [rng.randrange(0x28, 0x5B), rng.randrange(4), rng.randrange(0, 8)], 0xFFFF))
    if rng.random() < 0.2:  # Dialogereignis von Raum 79 direkt
        calls.append(("2746:02DE", [rng.choice([4, 4, 7, 0]), rng.choice([0x12, 0x11, 0]), 0], 0))
    calls.append(("POKE:0000", [seg, 0x0BA3, 0]))


def main():
    run(0x2A, "2746", ["0006", "0016", "006E"],
        bytevars={0x2BCE: [0, 2, 3, 4], 0x2BCF: [0, 0, 1]},  # 2BCE zuerst: Wortzugriff überschreibt 2BCF
        words={0x2D46: [0, 1, 0x13]},
        dlg_values=[0x12, 0x11], ani_values=[1], extra=extra)


if __name__ == "__main__":
    main()
