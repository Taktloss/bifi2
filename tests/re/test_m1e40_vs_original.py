#!/usr/bin/env python3
"""Differenztest XP01 1E40:000C/0031 (Aktionstabellen registrieren und verketten): die echte
globale Tabelle (3336:0130) und Zufallstabellen mit wiederholten Objekten und 0FFFFh."""
import random
import struct
import sys

from xp01diff import Xp01Diff


def main():
    rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 3)
    d = Xp01Diff()
    e = d.emu
    d.check("1E40:000C", [0x0130, e.seg(0x3336)], "global echt", 0)
    tab = e.alloc(0x1000)
    for k in range(200):
        n = rng.randrange(0, 40)
        objs = [rng.choice([0xFFFF, 1, 2, 3, rng.randrange(0x10000)]) for _ in range(n)]
        data = b"".join(struct.pack("<7H", rng.randrange(0x10000), rng.randrange(0x10000),
                                    rng.randrange(1, 0x10000), o, *(rng.randrange(0x10000) for _ in range(3)))
                        for o in objs)
        data += struct.pack("<7H", 0x1234, 5, 0, 7, 8, 9, 10)
        off = rng.choice([0, 0x20, 0x101])
        e.write(tab, off, data)
        fn = rng.choice(["1E40:000C", "1E40:0031"])
        d.check(fn, [off, tab], "%d n=%d" % (k, n), 0)
    d.check("1E40:0031", [0, 0], "NULL", 0)
    d.check("1E40:000C", [0, 0], "NULL", 0)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
