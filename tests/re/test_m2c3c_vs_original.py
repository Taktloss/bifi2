#!/usr/bin/env python3
"""Differenztest XP01 2C3C (Dirty-Blöcke) auf dem ganzen Speicher: Zustand im Codesegment,
Bildschirmpuffer über far Zeiger, Kachel-Dirtykarte."""
import random
import sys

from xp01diff import Xp01Diff


def rect(rng):
    return [rng.randrange(-40, 340) & 0xFFFF, rng.randrange(-40, 220) & 0xFFFF,
            rng.randrange(-8, 120) & 0xFFFF, rng.randrange(-8, 90) & 0xFFFF]


def main():
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 150
    rng = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 11)
    d = Xp01Diff()
    e = d.emu
    a, b = e.alloc(64000), e.alloc(64000)
    m = e.alloc(0x200)
    e.write(a, 0, bytes(rng.randrange(256) for _ in range(64000)))
    e.write(b, 0, bytes(rng.randrange(256) for _ in range(64000)))
    ops = ["2036", "2063", "2094", "20C1", "20F2", "2134"]
    d.check("2C3C:1FA4", [], "clear", 0)
    for k in range(n):
        calls = []
        for _ in range(rng.randrange(1, 6)):
            op = rng.choice(ops)
            calls.append(("2C3C:" + op, rect(rng), 0 if op in ("2036", "2063", "2094") else 0xFFFF))
        tail = rng.choice(["217A", "21EA+226E", "22B6", "2326", "23C0", "1FB5", "1FC4", "1FA4"])
        if tail == "21EA+226E":
            calls += [("2C3C:21EA", [], 0), ("2C3C:226E", [0, a, 0, b], 0)]
        elif tail in ("217A", "22B6"):
            calls.append(("2C3C:" + tail, [0, a, 0, b], 0))
        elif tail == "2326":
            calls.append(("2C3C:2326", [0, a, 0, b] + rect(rng), 0))
        elif tail == "23C0":
            calls.append(("2C3C:23C0", [0, m, 16, 16, 20, rng.choice([8, 12, 13])], 0xFFFF))
        else:
            calls.append(("2C3C:" + tail, [], 0))
        d.check_seq(calls, "%d" % k)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
