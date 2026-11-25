#!/usr/bin/env python3
"""Differenztest XP01 1DE4 (Bildeffekte) auf dem ganzen Speicher: Graustufen, Mosaik,
verschränkte Bänder, Rechteck-Hilfen, Interpolation. Mit --xp00 nur die in XP00 vorhandenen
1215:004C (Interpolation) und 1215:009E (Spannenbild) = XP01 1DE4:004E/00A0."""
import random
import sys

from xp01diff import Xp01Diff


def main():
    xp00 = "--xp00" in sys.argv
    if xp00:
        sys.argv.remove("--xp00")
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 150
    rng = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 9)
    if xp00:
        from xp00diff import Xp00Diff
        d = Xp00Diff()
    else:
        d = Xp01Diff()
    e = d.emu
    a, b = e.alloc(0x10000), e.alloc(0x10000)
    pal = e.alloc(0x300)
    desc = e.alloc(16)
    r = e.alloc(0x20)
    for k in range(n):
        iw, ih = rng.choice([(320, 128), (320, 200), (rng.randrange(1, 200), rng.randrange(1, 150))])
        e.write(a, 0, bytes([iw & 255, iw >> 8, ih & 255, ih >> 8]) +
                bytes(rng.randrange(256) for _ in range(min(iw * ih, 0xFFF0))))
        e.write(pal, 0, bytes(rng.randrange(64) if rng.random() < 0.95 else rng.randrange(256)
                              for _ in range(0x300)))
        e.write(desc, 0, bytes([iw & 255, iw >> 8, ih & 255, ih >> 8, 4, 0, a & 255, a >> 8]))
        op = rng.choice(["004E", "00A0"] if xp00 else ["004E", "00A0", "00D7", "0123", "0158", "01B7", "0258", "0289", "02EA"])
        w = rng.randrange(1, min(iw, 60) + 1)
        h = rng.randrange(1, min(ih, 50) + 1)
        x, y = rng.randrange(0, iw - w + 1), rng.randrange(0, ih - h + 1)
        if op == "004E":
            e.write(r, 0, b"".join(rng.randrange(0, 400).to_bytes(2, "little") for _ in range(8)))
            calls = [("1DE4:004E", [0, r, rng.choice([0, 1, 0x80, 0xFF, 0x100, 0x300, rng.randrange(0x400)])])]
        elif op == "00A0":
            spans = []
            for _ in range(rng.randrange(0, 20)):
                ln = rng.randrange(0, 30)
                spans.append(bytes([rng.randrange(0, 40), ln]) + bytes(rng.randrange(256) for _ in range(ln)))
            e.write(b, 0, bytes(4) + rng.randrange(0, 2000).to_bytes(2, "little") +
                    len(spans).to_bytes(2, "little") + b"".join(spans))
            calls = [("1DE4:00A0", [0, b, 0, desc], 0)]
        elif op in ("00D7", "0123"):
            calls = [("1DE4:" + op, [x, y, w, h, 0, desc], 0)]
        elif op == "0158":
            calls = [("1DE4:0158", [0, pal, rng.choice([0x50, 0, 0xF0]), 0, a, 0, b], 0)]
        elif op == "01B7":
            calls = [("1DE4:01B7", [0, a, 0, b, rng.randrange(1, 9), rng.randrange(1, 9)], 0)]
        elif op == "0258":
            calls = [("1DE4:0258", [0, a, x, y, w, h, rng.randrange(256)], 0)]
        elif op == "0289":
            calls = [("1DE4:0289", [rng.randrange(0, 600), a, rng.randrange(0, 600), b, rng.randrange(1, 320)], 0)]
        else:
            calls = [("1DE4:02EA", [rng.randrange(0, 600), b, rng.randrange(1, 320)], 0)]
        d.check_seq(calls, "%s %d" % (op, k))
    sys.exit(d.report())


if __name__ == "__main__":
    main()
