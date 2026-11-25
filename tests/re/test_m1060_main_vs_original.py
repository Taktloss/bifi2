#!/usr/bin/env python3
"""Differenztest XP01 1060:04BF/054A/05A3 (Raumauswahl der Hauptschleife, docs/modules/mainloop.md),
300F:0026 parse_uint, 302C:000E/0036 utoa/itoa_static, 2FF3:0150 dos_write_line."""
import random
import struct
import sys

import xp01diff
from xp01diff import Xp01Diff

FULL = 0xFFFFFFFF
xp01diff.NEAR |= {"1060:054A", "1060:05A3"}


def main():
    rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 7)
    d = Xp01Diff()
    e = d.emu
    ds = e.seg(0x350A)
    s = e.alloc(0x100)
    rooms = list(range(-4, 0x60))
    for k in range(300):
        c, o = rng.choice(rooms), rng.choice(rooms + [-1] * 10)
        calls = [("POKE:0000", [ds, 0x200C, c & 0xFFFF]), ("POKE:0000", [ds, 0x200E, o & 0xFFFF]),
                 ("POKE:0000", [ds, 0x200A, rng.choice([0, 1, 5, 0x40, 0x6E, 2001, 2050, 0x7FFF])])]
        f = rng.choice(["1060:04BF", "1060:05A3", "1060:054A"])
        if f == "1060:054A":  # mit DS:200A <= 0 zählt das CX des Aufrufers (nicht nachgebildet)
            exits = [e.read(e.seg(0x3181), (o * 0x44 + 9 + i) & 0xFFFF, 1)[0] for i in range(15)]
            v = rng.choice([x for x in exits if x] + [rng.randrange(1, 300)])
            calls[2] = ("POKE:0000", [ds, 0x200A, v + (2000 if rng.random() < 0.3 else 0)])
            calls.append((f, [0xFFFF], 0))
        else:
            calls.append((f, [], 0))
        d.check_seq(calls, "%s 200C=%d 200E=%d 200A=%d" % (f, c, o, calls[2][1][2]))
    for k in range(200):
        txt = "".join(rng.choice("0123456789") for _ in range(rng.randrange(0, 8)))
        txt += rng.choice(["", "x", " 12", "\0"])
        e.write(s, 0, txt.encode() + b"\0")
        d.check("300F:0026", [0, s], "parse_uint %r" % txt, 0xFFFF)
        v = rng.choice([0, 1, 9, 10, 32767, 32768, 65535, rng.randrange(0x10000)])
        d.check("302C:000E", [v], "utoa %d" % v, FULL)
        d.check("302C:0036", [v], "itoa %d" % v, FULL)
    name = e.alloc(16)
    e.write(name, 0, b"STAT.TXT\0")
    for k in range(20):
        txt = "".join(rng.choice("abc 123") for _ in range(rng.randrange(0, 12)))
        e.write(s, 0, txt.encode() + b"\0")
        p = rng.choice([s, s, 0])
        d.check_seq([("2FF3:003A", [0, name, 0x20], FULL), ("2FF3:0150", [5, 0, p], 0xFFFF),
                     ("2FF3:0150", [5, 0, p], 0xFFFF), ("2FF3:0071", [5], 0xFFFF)], "write_line %r" % txt)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
