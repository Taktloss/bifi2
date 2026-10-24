#!/usr/bin/env python3
"""Differenztest XP01 2FF3/3017: DOS-Dateifunktionen (öffnen, lesen, positionieren, schließen,
Dateigröße, Fehlerfälle). Benötigt BIFI.PAK und das installierte Spiel in re/private/run/c."""
import random
import sys

from xp01diff import Xp01Diff


def main():
    rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 1)
    d = Xp01Diff()
    e = d.emu
    names = e.alloc(0x100)
    buf = e.alloc(0x10000)
    files = [b"RESOURCE\\PANELS.DAT", b"resource\\dialog.dat", b"RESOURCE\\PSMDRV.DAT",
             b"C:\\BIFI2\\RESOURCE\\PRGVER.DAT", b"RESOURCE\\GIBTSNICHT.DAT", b"XP01.EXE"]
    for f in files:
        e.write(names, 0, f + b"\0")
        d.check("3017:0015", [0, names], f.decode(), mask=0xFFFFFFFF)
        n1, pos, n2 = rng.randrange(0, 0x3000), rng.randrange(0, 0x9000), rng.randrange(0, 0x2000)
        # Handle is 5 in both (fresh tables); errors give negative values, then read/close fail too.
        d.check_seq([("2FF3:0005", [0, names, 0]), ("2FF3:009F", [5, 0, buf, n1]),
                     ("2FF3:01AA", [5, pos & 0xFFFF, pos >> 16], 0xFFFFFFFF), ("2FF3:009F", [5, 0x100, buf, n2]),
                     ("2FF3:0071", [5])], f.decode())
        # Two files open at once: handles 5 and 6, table at 2FF3:0108
        d.check_seq([("2FF3:0005", [0, names, 0]), ("2FF3:0005", [0, names, 0]),
                     ("2FF3:0071", [6]), ("2FF3:0071", [5]), ("2FF3:0071", [5])], f.decode())
    sys.exit(d.report())


if __name__ == "__main__":
    main()
