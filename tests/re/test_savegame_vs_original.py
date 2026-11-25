#!/usr/bin/env python3
"""Differenztest XP01 1EE6 (Spielstand und Optionsdatei, docs/formats/savegame.md): speichern
(SAVEGAME.SAV/CFG über den Datei-Overlay des Prüfstands), Zustand verändern, wieder laden;
verfälschter Spielstand (fatal_exit DS:17E6), Mausgeschwindigkeit, Prüfsumme (near).
Aufruf: test_savegame_vs_original.py [SEED] [ANZAHL]"""
import random
import struct
import sys

import xp01diff
from xp01diff import Xp01Diff

xp01diff.NEAR |= {"1EE6:000E", "1EE6:023F"}


def main():
    rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 7)
    count = int(sys.argv[2]) if len(sys.argv) > 2 else 200
    d = Xp01Diff()
    e = d.emu
    ds = e.seg(0x350A)
    sav = e.seg(0x3374)
    rec = e.alloc(0x40)
    argv = e.alloc(64)  # Programmpfad für path_make ("*"-Präfix)
    e.write(argv, 16, b"C:\\BIFI2\\XP01.EXE\0")
    e.write(argv, 0, struct.pack("<HH", 16, argv))
    e.write(ds, 0x61, struct.pack("<HH", 0, argv))
    d.heap.init(0x3060, 0x6800)

    def rbytes(n):
        return bytes(rng.randrange(256) for _ in range(n))

    def randomize():
        e.write(ds, 0x2B98, rbytes(0x4E))
        e.write(ds, 0x2018, rbytes(0xB80))
        e.write(ds, 0x176E, rbytes(0x30))
        e.write(ds, 0x1662, rbytes(0xFA))
        e.write(ds, 0x175C, rbytes(8))
        n = rng.randrange(0, 3)
        e.write(ds, 0x2010, struct.pack("<4H", n, *[rng.randrange(0x5C) for _ in range(3)]))
        e.write(ds, 0x200E, struct.pack("<H", rng.choice([0xFFFF, rng.randrange(0x5C)])))
        e.write(ds, 0x17E4, struct.pack("<H", rng.choice([0x100, rng.randrange(0x10000)])))
        e.write(ds, 0x17CE, struct.pack("<H", rng.choice([0, 1, 2, 3, 4, 5, 0xFFFF])))
        for off in (0x180E, 0x1810, 0x1F2E):
            e.write(ds, off, struct.pack("<H", rng.choice([0, 1])))
        e.write(0, 0x046C, struct.pack("<I", rng.getrandbits(24)))
        e.write(sav, 0, rbytes(0xD20))  # inkl. der 9 Byte hinter dem Puffer (Prüfsumme liest sie mit)

    for k in range(count):
        randomize()
        op = rng.random()
        if op < 0.6:  # speichern, verändern, laden
            calls = [("1EE6:0444", [], 0)]
            if rng.random() < 0.7:
                calls.append(("1EE6:0371", [], 0))
            for _ in range(rng.randrange(0, 6)):
                off = rng.choice([0x2B98, 0x2018, 0x176E, 0x1662, 0x175C, 0x2010]) + 2 * rng.randrange(4)
                calls.append(("POKE:0000", [ds, off, rng.randrange(0x10000)]))
            calls.append(("POKE:0000", [ds, 0x200C, rng.randrange(0x5C)]))
            if rng.random() < 0.15:  # Speicher hinter dem Puffer geändert -> Prüfsumme falsch
                calls.append(("POKE:0000", [sav, 0x0D16 + rng.randrange(6), rng.randrange(0x10000)]))
            calls += [("1EE6:0079", [], 0), ("1EE6:050F", [], 0)]
            d.check_seq(calls, "Fall %d speichern/laden" % k)
        elif op < 0.75:
            d.check_seq([("1EE6:0079", [], 0)], "Fall %d laden ohne Dateien" % k)
        elif op < 0.8:  # savegame_write direkt (near), DS:180E zufällig
            d.check_seq([("1EE6:023F", [], 0), ("1EE6:0079", [], 0)], "Fall %d schreiben" % k)
        elif op < 0.88:
            d.check_seq([("1EE6:05D3", [], 0), ("1EE6:050F", [], 0), ("1EE6:0523", [], 0)],
                        "Fall %d Maus/Restore" % k)
        else:
            e.write(rec, 0, rbytes(0x20))
            d.check_seq([("1EE6:000E", [0, rec], 0xFFFFFFFF)], "Fall %d Prüfsumme" % k)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
