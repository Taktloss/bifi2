#!/usr/bin/env python3
"""Ressourcen zur Kontrolle als PNG exportieren (nur lokale Analyse, Ausgabe nie ins Repo).

Aufruf: tools/extract/export_png.py SPIELVERZEICHNIS AUSGABEVERZEICHNIS
Exportiert: Raumhintergründe (alle Kachelebenen), Bilder aus CMBMOU/PANELS/PLAYER,
INTROS-Bilder. Paletten: Teilpaletten aus den Daten, Rest grau.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rib  # noqa: E402
import sprite  # noqa: E402
from fgroup import FGroup  # noqa: E402
from room import mem_group  # noqa: E402

from PIL import Image


def apply_pal(pal, data, off=0):
    start, count = data[off], data[off + 1]
    count = count or 256
    for i in range(count):
        if start + i > 255:
            break
        r, g, b = data[off + 2 + 3 * i:off + 5 + 3 * i]
        pal[start + i] = tuple((v << 2) | (v >> 4) for v in (r, g, b))


def grey():
    return [(i, i, i) for i in range(256)]


def save_sprite(d, off, pal, path):
    w, h, t, rows = sprite.decode(d, off)
    sprite.to_image(rows, w, h, pal).save(path)


def entries(d):
    out = []
    n = 0
    while struct.unpack_from("<I", d, 4 * n)[0]:
        n += 1
    offs = struct.unpack_from("<%dI" % n, d, 0)
    sizes = struct.unpack_from("<%dI" % n, d, 4 * (n + 1))
    return list(zip(offs, sizes))


def export_rdo(d, pal, path):
    h = d[-0x24:]
    W, H, tw, th, cols, rows_ = struct.unpack("<6H", h[:12])
    nlay = struct.unpack("<H", h[12:14])[0]
    ntab = struct.unpack("<H", h[0x12:0x14])[0]
    offs = struct.unpack("<4I", h[0x14:0x24])
    tab = struct.unpack("<%dI" % ntab, d[offs[2]:offs[2] + 4 * ntab])
    apply_pal(pal, d, tab[0])
    canvas = Image.new("RGBA", (W, H), (0, 0, 0, 255))
    for li in range(nlay):
        typ, _, mp, it = struct.unpack_from("<HHII", d, offs[1] + li * 0x14)
        if typ != 1:
            continue
        for y in range(rows_):
            for x in range(cols):
                idx = d[mp + y * cols + x]
                if idx:
                    io = struct.unpack_from("<I", d, it + 4 * (idx - 1))[0]
                    w, hh, t, rr = sprite.decode(d, io)
                    canvas.alpha_composite(sprite.to_image(rr, w, hh, pal), (x * tw, y * th))
    canvas.save(path)


def main():
    game, out = sys.argv[1], sys.argv[2]
    res = os.path.join(game, "RESOURCE")
    os.makedirs(out, exist_ok=True)
    fg = FGroup(open(os.path.join(res, "BFROOM.DAT"), "rb").read())
    for i in range(1, len(fg)):
        parts = mem_group(fg.get(i))
        if parts[5]:
            export_rdo(parts[5], grey(), os.path.join(out, "room%02d.png" % i))
    for name in ("CMBMOU", "PANELS", "PLAYER"):
        d = rib.unpack_file(open(os.path.join(res, name + ".DAT"), "rb").read())
        pal = grey()
        for k, (o, s) in enumerate(entries(d)):
            if s == 98:
                apply_pal(pal, d, o)
        for k, (o, s) in enumerate(entries(d)):
            if s == 98:
                continue
            try:
                save_sprite(d, o, pal, os.path.join(out, "%s_%02d.png" % (name.lower(), k)))
            except Exception:
                pass
    print("fertig:", out)


if __name__ == "__main__":
    main()
