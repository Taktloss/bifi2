#!/usr/bin/env python3
"""Differenztest XP01 2EA0 (Sprite-Ziel im Codesegment, sprite_draw_clip/_tr, sprite_draw) auf
dem ganzen Speicher: Bilder aus den Raumdaten, Ziele mit verschiedenen Zeilenlängen und
Offsets (auch mit Umlauf am Segmentende). Danach synthetische Rohbilder (Typ 0/≥2) mit
großen Maßen (Breite/Zeilen über 255, Bytezähler des Originals), Quelle nahe am Segmentende
und weit beschnittenen Positionen. Mit --xp00 gegen XP00 14EB."""
import random
import sys

from xp01diff import Xp01Diff
from test_sprite_vs_original import room_sprites


def main():
    xp00 = "--xp00" in sys.argv  # gegen XP00 14EB (= 2EA0 − 2, vom Prüfstand umgesetzt)
    if xp00:
        sys.argv.remove("--xp00")
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 300
    rng = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 7)
    sprites = [s for s in room_sprites() if len(s) >= 8 and len(s) < 0x8000]
    if xp00:
        from xp00diff import Xp00Diff
        d = Xp00Diff()
    else:
        d = Xp01Diff()
    e = d.emu
    target = e.alloc(0x10000)
    spr = e.alloc(0x10000)
    d.check("2EA0:0E1E", [], "state", 0xFFFFFFFF)
    for k in range(n):
        s = rng.choice(sprites)
        e.write(spr, 0, s)
        w = s[0] | s[1] << 8
        h = s[2] | s[3] << 8
        pitch = rng.choice([320, 320, 100, 400])
        base = rng.choice([0, 0, 0x8000, 0xF000])
        x0, y0 = rng.randrange(0, 200), rng.randrange(0, 120)
        cw, ch = rng.randrange(1, 321 - x0), rng.randrange(1, 201 - y0)
        x = rng.randrange(x0 - w - 8, x0 + cw + 8)
        y = rng.randrange(y0 - h - 8, y0 + ch + 8)
        fn = rng.choice(["2EA0:0E5F", "2EA0:0E5F", "2EA0:0EC3", "2EA0:0F16"])
        if fn == "2EA0:0F16":  # no clipping: stay near the target
            x, y = rng.randrange(-20, 300), rng.randrange(-20, 190)
        calls = [("2EA0:0E24", [x0, y0, cw, ch, pitch, k, base, target], 0),
                 (fn, [x & 0xFFFF, y & 0xFFFF, 0, spr], 0 if fn == "2EA0:0F16" else 0xFFFF)]
        d.check_seq(calls, "%d typ %d" % (k, s[4]))
    for k in range(n // 2):
        w = rng.choice([rng.randrange(1, 40), rng.randrange(200, 700), rng.randrange(1, 2000), 1, 256, 257])
        h = rng.choice([rng.randrange(1, 40), rng.randrange(200, 300), rng.randrange(1, 2000), 1, 256])
        typ = rng.choice([0, 0, 2, 6, 0x80])
        off = rng.choice([0, 0x10, 0x7000, 0xFFF0, rng.randrange(0x10000)]) & 0xFFFE
        e.write(spr, 0, bytes(rng.choice([0, 0, rng.randrange(256)]) for _ in range(0x8000)))
        e.write(spr + 0x800, 0, bytes(rng.choice([0, rng.randrange(256)]) for _ in range(0x8000)))
        hdr = bytes([w & 0xFF, w >> 8, h & 0xFF, h >> 8, typ, rng.randrange(256), rng.randrange(256), rng.randrange(256)])
        for i, bt in enumerate(hdr):
            e.write(spr, (off + i) & 0xFFFF, bytes([bt]))
        pitch = rng.choice([320, 320, 100])
        base = rng.choice([0, 0x8000, 0xF000])
        x0, y0 = rng.randrange(0, 200), rng.randrange(0, 120)
        cw, ch = rng.randrange(1, 321 - x0), rng.randrange(1, 201 - y0)
        x = rng.choice([rng.randrange(-w - 8, 330), rng.randrange(-3000, 3000)])
        y = rng.choice([rng.randrange(-h - 8, 210), rng.randrange(-3000, 3000)])
        fn = rng.choice(["2EA0:0E5F", "2EA0:0E5F", "2EA0:0EC3", "2EA0:0F16"])
        if fn != "2EA0:0E5F" and typ != 0:
            continue  # gepackt (Müll-Opcodes springen im Original ins Leere)
        if fn == "2EA0:0F16":
            x, y = rng.randrange(-20, 300), rng.randrange(-20, 190)
        calls = [("2EA0:0E24", [x0, y0, cw, ch, pitch, k, base, target], 0),
                 (fn, [x & 0xFFFF, y & 0xFFFF, off, spr], 0 if fn == "2EA0:0F16" else 0xFFFF)]
        d.check_seq(calls, "synth %d typ %d %dx%d bei %d,%d" % (k, typ, w, h, x, y))
    sys.exit(d.report())


if __name__ == "__main__":
    main()
