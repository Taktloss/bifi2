#!/usr/bin/env python3
"""Prüft (Grundlage aller Differenztests), dass Port-Heap (core/heap.cpp) und der Python-Nachbau im Prüfstand identisch arbeiten:
zufällige Folgen von mem_alloc/mem_alloc_fill/mem_alloc_huge_fill/mem_free, im Emulator über die
eingehängten 307D-Einstiege, im Port über die portierten Einstiege."""
import random
import sys

from xp01diff import Xp01Diff


def main():
    rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 2)
    d = Xp01Diff()
    live = []
    for _ in range(300):
        k = rng.random()
        if live and k < 0.35:
            off, seg = live.pop(rng.randrange(len(live)))
            d.check("307D:0720", [off, seg])
        elif k < 0.45:
            n = rng.randrange(0, 0x30000)
            r = d.check("307D:07D0", [n & 0xFFFF, n >> 16], mask=0xFFFFFFFF)
            if r and r[1] >> 16:
                live.append((r[1] & 0xFFFF, r[1] >> 16))
        else:
            n = rng.randrange(0, 0x9000)
            addr = rng.choice(["307D:0750", "307D:0790"])
            r = d.check(addr, [n], mask=0xFFFFFFFF)
            if r and r[1] >> 16:
                live.append((r[1] & 0xFFFF, r[1] >> 16))
    d.check("307D:0720", [5, 0x4000])  # invalid pointer
    sys.exit(d.report())


if __name__ == "__main__":
    main()
