#!/usr/bin/env python3
"""Bi-Fi-2-Bilder (Sprites) dekodieren – Nachbildung von XP01 2EA0:0E5F (ohne Clipping).

Kopf: uint16 w, uint16 h, uint8 typ, 3 Byte (unbenutzt), danach Daten:
  typ 0   roh, deckend (w*h Byte)
  typ 1   zeilenweise gepackt, transparent über Lücken (siehe docs/formats/sprite.md)
  typ >=2 roh, Farbe 0 transparent
Ergebnis: Liste von Zeilen mit Werten 0..255 oder None (transparent).
"""
import struct


def decode(data, off=0):
    w, h, typ = struct.unpack_from("<HHB", data, off)
    p = off + 8
    rows = []
    if typ != 1:
        for y in range(h):
            row = list(data[p:p + w])
            p += w
            if typ >= 2:
                row = [None if v == 0 else v for v in row]
            rows.append(row)
        return w, h, typ, rows

    def word():
        nonlocal p
        lo, hi = data[p], data[p + 1]
        p += 2
        return lo, hi

    def lit(n):
        nonlocal p
        v = list(data[p:p + n])
        p += n
        return v

    while True:
        _rowlen, op = word()
        if op == 0x00:          # Bildende
            break
        row = []
        if op == 0x02:          # Zeile leer
            row = [None] * w
        elif op == 0x04:        # volle Zeile
            row = lit(w)
        elif op == 0x06:        # Pixel, dann Rest transparent
            skip, n = word()
            row = lit(n) + [None] * skip
        elif op == 0x08:        # Lücke, dann Pixel
            skip, n = word()
            row = [None] * skip + lit(n)
        elif op == 0x0A:        # Pixel, Lücke, Pixel
            skip, n = word()
            row = lit(n) + [None] * skip
            n2 = data[p]
            p += 1
            row += lit(n2)
        elif op == 0x0C:        # Lücke, Pixel, Lücke
            skip1 = data[p]
            p += 1
            skip2, n = word()
            row = [None] * skip1 + lit(n) + [None] * skip2
        elif op == 0x0E:        # Lücke, dann k Segmente (Pixel, Lücke)
            skip, k = word()
            row = [None] * skip
            for _ in range(k):
                s2, n = word()
                row += lit(n) + [None] * s2
        else:
            raise ValueError("unbekannter Zeilen-Opcode %02X bei %X" % (op, p - 2))
        if len(row) != w:
            # Original schreibt über die Zeile hinaus bzw. lässt Rest stehen; hier nur melden
            row = (row + [None] * w)[:w]
        rows.append(row)
    return w, h, typ, rows


def to_image(rows, w, h, palette, bg=None):
    from PIL import Image
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    px = img.load()
    for y, row in enumerate(rows[:h]):
        for x, v in enumerate(row[:w]):
            if v is not None:
                r, g, b = palette[v]
                px[x, y] = (r, g, b, 255)
    return img
