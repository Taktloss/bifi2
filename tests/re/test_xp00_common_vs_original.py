#!/usr/bin/env python3
"""Differenztest XP00: adressfreie Funktionen, die der Port mit XP01 teilt (engine/program.h):
11E8 (Zeiger-Relokation, große Kopien, Palette), 1D47 (Speicherblöcke), 1D22 (Zeichenketten),
1076:0907 ptrlist_append. Gleiche Fälle wie test_m10d7_306f_vs_original.py, dazu Zeichenketten."""
import random
import struct
import sys

from xp00diff import Xp00Diff


def main():
    rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 3)
    d = Xp00Diff()
    e = d.emu
    buf = e.alloc(0x1A000)
    e.write(buf, 0, bytes(rng.randrange(256) for _ in range(0x1A000)))

    def ret_check(addr, args, mask=0xFFFFFFFF, label=""):
        d.check(addr, args, label, mask)

    for _ in range(40):  # reloc tables
        off = rng.randrange(0, 0x8000)
        n = rng.randrange(0, 12)
        tab = [rng.choice([0, rng.randrange(1, 0x20000)]) for _ in range(n)]
        e.write(buf, off, b"".join(struct.pack("<I", v) for v in tab) + b"\0\0\0\0")
        base = (rng.randrange(0, 0x40), buf + rng.randrange(0, 0x100))
        d.check("11E8:01C5", [base[0], base[1], off, buf, n], mask=0)
        e.write(buf, off, b"".join(struct.pack("<I", v or 1) for v in tab) + b"\0\0\0\0")
        ret_check("11E8:0143", [off, buf], 0xFFFF)
    for _ in range(40):
        p = (rng.randrange(0x10000), rng.randrange(0x10000))
        ret_check("11E8:021C", [p[0], p[1], rng.randrange(0x10000), rng.randrange(0, 4)])
    for _ in range(25):
        n = rng.choice([rng.randrange(0, 300), rng.randrange(0x7F00, 0x8100), rng.randrange(0x10000, 0x11000)])
        s_off, t_off = rng.randrange(0, 0x400), rng.randrange(0, 0x400)
        d.check("11E8:023F", [s_off, buf, t_off, buf + rng.choice([0, 1, 0x400, 0x800]), n & 0xFFFF, n >> 16], mask=0)
    for _ in range(20):  # palette: DAC compared after memory
        d.check("11E8:0004", [rng.randrange(0, 0x400), buf, rng.randrange(256), rng.choice([0, 1, 16, 256, 300])], mask=0)
        d.check("11E8:0027", [rng.randrange(0, 0x400), buf, rng.randrange(0x400, 0x800), buf,
                              rng.choice([1, 16, 256]), rng.choice([0, 1, 128, 256, 300, 0xFFFF])], mask=0)
    for _ in range(40):
        a, b = rng.randrange(0, 0xFF00), rng.randrange(0, 0xFF00)
        n = rng.randrange(0, 0x200)
        d.check("1D47:000A", [a, buf, rng.randrange(256), n], mask=0)
        d.check("1D47:0028", [a, buf, b, buf + rng.choice([0, 1, 0x10]), n], mask=0)
        e.write(buf + 0x1000, 0, bytes(range(256)) * 2)
        e.write(buf + 0x1100, 0, bytes(range(256)) * 2)
        k = rng.randrange(0, 300)
        if rng.random() < 0.5:
            e.write(buf + 0x1100, k, b"\xAA")
        ret_check("1D47:004C", [0, buf + 0x1000, 0, buf + 0x1100, rng.choice([k + 5, 0, 1, 512])], 0xFFFF)
        ret_check("1D47:004C", [0x1FF, buf + 0x1000, 0x1FF, buf + 0x1100, (-rng.randrange(1, 300)) & 0xFFFF], 0xFFFF)
    sseg = buf + 0x1800
    for _ in range(60):  # strings
        def word():
            return bytes(rng.choice(b"ab\\.xyz") for _ in range(rng.randrange(0, 20)))
        s1, s2 = word(), word()
        if rng.random() < 0.3:
            s2 = s1[:rng.randrange(len(s1) + 1)]
        e.write(sseg, 0, s1 + b"\0")
        e.write(sseg, 0x100, s2 + b"\0")
        ret_check("1D22:0240", [0, sseg], 0xFFFF)
        ret_check("1D22:0030", [0, sseg, rng.choice(b"\\.a")])
        ret_check("1D22:00DE", [0, sseg, 0x100, sseg], 0xFFFF)
        d.check("1D22:00B8", [0, sseg, 0x200, sseg], mask=0)
        d.check("1D22:008A", [0, sseg, 0x300, sseg, rng.randrange(0, 24)], mask=0)
        dw = [rng.choice([0, 0, rng.randrange(0x10000)]) for _ in range(rng.randrange(0, 12))] + [0, 0]
        e.write(sseg, 0x400, struct.pack("<%dH" % len(dw), *dw))
        ret_check("1D22:000A", [0x400, sseg], 0xFFFF)
        lst = [rng.choice([0, rng.randrange(1, 1 << 32)]) for _ in range(rng.randrange(0, 6))] + [0]
        e.write(sseg, 0x500, struct.pack("<%dI" % len(lst), *lst))
        ret_check("1076:0907", [0x500, sseg, rng.randrange(0x10000), rng.randrange(0x10000)], 0xFFFF)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
