#!/usr/bin/env python3
"""Bilder des Durchspieltests vergleichen: Port (gen.py --shots, wNNN.bmp) gegen Original
(replay.py --png, wNNN.png). Zählt je Haltepunkt die Pixel mit RGB-Abstand > 8 und gibt die
größten Abweichungen aus; mit --montage DIR zusätzlich Port | Original | Differenz als PNG.
Aufruf: tools/dbx/compare_shots.py PORT_DIR ORIG_DIR [--top N] [--montage DIR]"""
import argparse
import glob
import os
import statistics

from PIL import Image, ImageChops


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port")
    ap.add_argument("orig")
    ap.add_argument("--top", type=int, default=10)
    ap.add_argument("--montage")
    a = ap.parse_args()
    res = []
    for f in sorted(glob.glob(os.path.join(a.port, "w[0-9][0-9][0-9].bmp"))):
        k = os.path.basename(f)[:4]
        g = os.path.join(a.orig, k + ".png")
        if not os.path.exists(g):
            continue
        p, o = Image.open(f).convert("RGB"), Image.open(g).convert("RGB")
        d = ImageChops.difference(p, o).convert("L").point(lambda v: 255 if v > 8 else 0)
        n = d.histogram()[255]
        res.append((n, k))
        if a.montage and n:
            os.makedirs(a.montage, exist_ok=True)
            m = Image.new("RGB", (960, 200))
            m.paste(p, (0, 0))
            m.paste(o, (320, 0))
            m.paste(d.convert("RGB"), (640, 0))
            m.save(os.path.join(a.montage, k + ".png"))
    if not res:
        raise SystemExit("keine Bildpaare")
    print("%d Bildpaare, %d pixelgleich, Median %d, Maximum %d Pixel von 64000"
          % (len(res), sum(1 for n, _ in res if n == 0), statistics.median(n for n, _ in res),
             max(n for n, _ in res)))
    for n, k in sorted(res, reverse=True)[:a.top]:
        print("  %s %6d" % (k, n))


if __name__ == "__main__":
    main()
