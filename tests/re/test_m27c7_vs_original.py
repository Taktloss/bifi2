#!/usr/bin/env python3
"""Differenztest XP01 27C7 (sprite_scale, scale_block) auf dem ganzen Speicher, einschließlich
der Arbeitswerte im Codesegment: Zufallsbilder, Faktoren −3…+3 in allen Bereichen
(1:1, vergrößern, verkleinern < 2:1 und ≥ 2:1, gespiegelt). Mit --xp00 nur scale_block gegen
XP00 1840:0430 (Modul bis 046Fh byte-gleich, sprite_scale gibt es dort nicht)."""
import random
import struct
import sys

from xp01diff import Xp01Diff


def factor(rng):
    return rng.choice([256, -256, rng.randrange(1, 256), -rng.randrange(1, 256), rng.randrange(257, 800),
                       -rng.randrange(257, 800), rng.randrange(64, 128), rng.randrange(1, 64), 0, 128, 512])


def main():
    xp00 = "--xp00" in sys.argv
    if xp00:
        sys.argv.remove("--xp00")
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 400
    rng = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 21)
    if xp00:
        from xp00diff import Xp00Diff
        d = Xp00Diff()
    else:
        d = Xp01Diff()
    block = "1840:0430" if xp00 else "27C7:0430"
    e = d.emu
    src, dst = e.alloc(0x2000), e.alloc(0x10000)
    for k in range(n):
        w, h = rng.randrange(1, 70), rng.randrange(1, 70)
        img = struct.pack("<HHBBBB", w, h, rng.choice([0, 2]), 0, 0, 0) + bytes(rng.randrange(256) for _ in range(w * h))
        e.write(src, 0, img)
        if rng.random() < 0.8 and not xp00:
            sx, sy = factor(rng), factor(rng)
            mx = rng.choice([0xFFFF, 0x8000, 200])
            d.check("27C7:0470", [0, src, 0, dst, mx, sx & 0xFFFF, sy & 0xFFFF], "%dx%d %d %d" % (w, h, sx, sy))
        else:
            dw, dh = rng.randrange(-120, 120), rng.randrange(-120, 120)
            if dw == 0 or dh == 0:
                dw, dh = 3, 3
            d.check(block, [8, src, 0x4000, dst, w, h, w, dw & 0xFFFF, dh & 0xFFFF, 200], "block %d %d" % (dw, dh), 0)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
