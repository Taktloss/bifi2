#!/usr/bin/env python3
"""Differenztest XP01 2B72 (Zeichenfläche) auf dem ganzen Speicher: Zustand im Codesegment
(CS:02EE/02F2/02F4), Ziel Puffer im Speicher oder Bildschirm A000. Mit --xp00 gegen XP00 19D4."""
import random
import sys

from xp01diff import Xp01Diff


def main():
    xp00 = "--xp00" in sys.argv  # gegen XP00 19D4 (nur 0008/0048/0082/010A/0224 vorhanden)
    if xp00:
        sys.argv.remove("--xp00")
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 200
    rng = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 5)
    if xp00:
        from xp00diff import Xp00Diff
        d = Xp00Diff()
    else:
        d = Xp01Diff()
    e = d.emu
    buf = e.alloc(0x10000)
    img = e.alloc(0x3000)
    out = e.alloc(0x3000)
    desc = e.alloc(16)
    iw, ih = 97, 61
    e.write(img, 0, bytes([iw, 0, ih, 0]) + bytes(rng.randrange(256) for _ in range(iw * ih)))
    e.write(buf, 0, bytes(rng.randrange(256) for _ in range(0x10000)))
    for k in range(n):
        calls = []
        sw, sh = rng.choice([(320, 200), (320, 128), (256, 100), (160, 90)])
        tgt = rng.random() < 0.3
        if tgt:
            calls.append(("2B72:0224", [0, 0], 0))
            sw, sh = 320, 200
        else:
            e.write(desc, 0, bytes([sw & 255, sw >> 8, sh, 0, 8, 0]) + bytes([buf & 255, buf >> 8]))
            calls.append(("2B72:0224", [0, desc], 0))
        for _ in range(rng.randrange(1, 5)):
            w = rng.randrange(1, 60)
            h = rng.randrange(1, 50)
            x = rng.randrange(0, sw - w)
            y = rng.randrange(0, sh - h)
            c = rng.randrange(256)
            op = rng.choice(["0008", "0048", "0082", "010A"] if xp00 else
                            ["0008", "0048", "0082", "00D2", "010A", "0140", "0170", "019A", "01BA", "026A"])
            if op == "0008":
                a = [x, y, w, h, 0, out]
            elif op == "0048":
                a = [x, y, 0, img] if x + iw <= sw and y + ih <= sh else [x, y, w, h, c]
                op = op if len(a) == 4 else "00D2"
                if xp00 and len(a) != 4:
                    continue
            elif op == "0082":
                sx, sy = rng.randrange(0, iw - 1), rng.randrange(0, ih - 1)
                a = [x, y, 0, img, sx, sy, min(w, iw - sx), min(h, ih - sy)]
            elif op in ("00D2", "026A"):
                if op == "026A":
                    w, h = max(w, 3), max(h, 3)
                a = [x, y, w, h, c]
            elif op == "010A":
                a = [c]
            elif op in ("0140", "0170"):
                a = [x, y, w if op == "0140" else h, c]
            elif op == "019A":
                a = [0, out]
            else:
                a = [x, y, w, h, rng.randrange(0, 320 - w), rng.randrange(0, 200 - h)]
            calls.append(("2B72:" + op, a, 0))
        d.check_seq(calls, "%d" % k)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
