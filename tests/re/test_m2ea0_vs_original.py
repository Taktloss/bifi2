#!/usr/bin/env python3
"""Differenztest XP01 2EA0 (Sprite-Ziel im Codesegment, sprite_draw_clip/_tr, sprite_draw) auf
dem ganzen Speicher: Bilder aus den Raumdaten, Ziele mit verschiedenen Zeilenlängen und
Offsets (auch mit Umlauf am Segmentende)."""
import random
import sys

from xp01diff import Xp01Diff
from test_sprite_vs_original import room_sprites


def main():
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 300
    rng = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 7)
    sprites = [s for s in room_sprites() if len(s) >= 8 and len(s) < 0x8000]
    d = Xp01Diff()
    e = d.emu
    target = e.alloc(0x10000)
    spr = e.alloc(0x8000)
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
    sys.exit(d.report())


if __name__ == "__main__":
    main()
