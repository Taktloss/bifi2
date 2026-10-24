#!/usr/bin/env python3
"""Differenztest der Palettenroutinen auf dem Speicherabbild samt DAC: 10D7:0008/002B,
1104:08D1/090E, 12AF:01A0/01EF (Rampen in CS:00A0, Schattenpalette DS:19E8)."""
import random
import sys

from xp01diff import Xp01Diff


def main():
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 150
    rng = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 3)
    d = Xp01Diff()
    e = d.emu
    src, dst = e.alloc(0x400), e.alloc(0x400)
    for k in range(n):
        e.write(src, 0, bytes(rng.randrange(64) if rng.random() < 0.9 else rng.randrange(256)
                              for _ in range(0x400)))
        calls = [("12AF:01A0", [r, rng.randrange(0, 70), rng.randrange(0, 70)], 0)
                 for r in range(rng.randrange(0, 5))]
        for _ in range(rng.randrange(1, 4)):
            op = rng.choice(["0008", "002B", "08D1", "090E", "01EF"])
            start, cnt = rng.randrange(256), rng.randrange(1, 120)
            if op == "0008":
                calls.append(("10D7:0008", [0, src, start, cnt], 0))
            elif op == "002B":
                calls.append(("10D7:002B", [0, src, 0, dst, cnt, rng.choice([0, 1, 0x80, 0xFC, 0x100, 0x3FF, rng.randrange(0x2000)])], 0))
            elif op == "08D1":
                calls.append(("1104:08D1", [0, src, start, min(cnt, 256 - start)], 0))
            elif op == "090E":
                s0 = rng.choice([0, 0x10, 0x60, 0x7F, rng.randrange(256)])
                c0 = rng.choice([0x20, 0x10, 1, rng.randrange(1, 256 - s0 + 1) % 256])
                e.write(src, 0, bytes([s0, c0]))
                calls.append(("1104:090E", [0, src], 0))
            else:
                calls.append(("12AF:01EF", [0, src, 0, dst, cnt], 0))
        d.check_seq(calls, "%d" % k)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
