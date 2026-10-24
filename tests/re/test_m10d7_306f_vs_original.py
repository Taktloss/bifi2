#!/usr/bin/env python3
"""Differenztest XP01 10D7 (Zeiger-Relokation, große Kopien) und 306F (Speicherblöcke)."""
import random
import struct
import sys

from xp01diff import Xp01Diff


def main():
    rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 3)
    d = Xp01Diff()
    e = d.emu
    buf = e.alloc(0x30000)
    e.write(buf, 0, bytes(rng.randrange(256) for _ in range(0x30000)))

    def ret_check(addr, args, mask=0xFFFFFFFF, label=""):
        r = d.check(addr, args, label)
        if r and r is not False and r[0] and (r[1] & mask) != (r[2] & mask):
            d.failures += 1
            print("%s %s: Rückgabe Original %08X, Port %08X" % (addr, label, r[1], r[2]))

    for _ in range(40):  # reloc tables
        off = rng.randrange(0, 0x8000)
        n = rng.randrange(0, 12)
        tab = [rng.choice([0, rng.randrange(1, 0x20000)]) for _ in range(n)]
        e.write(buf, off, b"".join(struct.pack("<I", v) for v in tab) + b"\0\0\0\0")
        base = (rng.randrange(0, 0x40), buf + rng.randrange(0, 0x100))
        d.check("10D7:01C9", [base[0], base[1], off, buf, n])
        e.write(buf, off, b"".join(struct.pack("<I", v) for v in tab) + b"\0\0\0\0")
        d.check("10D7:018C", [base[0], base[1], off, buf, n])
        e.write(buf, off, b"".join(struct.pack("<I", v or 1) for v in tab) + b"\0\0\0\0")
        ret_check("10D7:0147", [off, buf], 0xFFFF)
    for _ in range(40):
        p = (rng.randrange(0x10000), rng.randrange(0x10000))
        ret_check("10D7:020D", list(p))
        ret_check("10D7:0220", [p[0], p[1], rng.randrange(0x10000), rng.randrange(0, 4)])
    for _ in range(25):
        n = rng.choice([rng.randrange(0, 300), rng.randrange(0x7F00, 0x8100), rng.randrange(0x10000, 0x18000)])
        s_off, t_off = rng.randrange(0, 0x400), rng.randrange(0, 0x400)
        d.check("10D7:0243", [s_off, buf, t_off, buf + rng.choice([0, 1, 0x1000, 0x1800]), n & 0xFFFF, n >> 16])
    for _ in range(40):
        a, b = rng.randrange(0, 0xFF00), rng.randrange(0, 0xFF00)
        n = rng.randrange(0, 0x200)
        d.check("306F:0000", [a, buf, rng.randrange(256), n])
        d.check("306F:001E", [a, buf, b, buf + rng.choice([0, 1, 0x10]), n])
        e.write(buf + 0x1000, 0, bytes(range(256)) * 2)
        e.write(buf + 0x1100, 0, bytes(range(256)) * 2)
        k = rng.randrange(0, 300)
        if rng.random() < 0.5:
            e.write(buf + 0x1100, k, b"\xAA")
        ret_check("306F:0042", [0, buf + 0x1000, 0, buf + 0x1100, rng.choice([k + 5, 0, 1, 512])], 0xFFFF)
        ret_check("306F:0042", [0x1FF, buf + 0x1000, 0x1FF, buf + 0x1100, (-rng.randrange(1, 300)) & 0xFFFF], 0xFFFF)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
