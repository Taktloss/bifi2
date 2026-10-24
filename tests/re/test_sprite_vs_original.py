#!/usr/bin/env python3
"""Differenztest: Port-Sprite-Zeichner (gfx/sprite.cpp) gegen XP01 2EA0:0E5F (Unicorn).

Nimmt Bilder aus den Raumdaten (Kacheln aller RDO-Ebenen und Ressourcentabellen), zeichnet sie
an zufälligen, auch teilweise außerhalb liegenden Positionen mit zufälligen Cliprechtecken –
einmal im emulierten Original, einmal über build/bifi_probe – und vergleicht die Bildpuffer
(CRC-32) und die Rückgabewerte. Benötigt die lokal entpackten Originaldateien (re/private/).

Aufruf: python3 tests/re/test_sprite_vs_original.py [ANZAHL] [SEED]
"""
import os
import random
import struct
import subprocess
import sys
import tempfile
import zlib

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
sys.path.insert(0, os.path.join(ROOT, "tools", "re"))
sys.path.insert(0, os.path.join(ROOT, "tools", "extract"))
from emu import Emu  # noqa: E402
from fgroup import FGroup  # noqa: E402
from room import mem_group  # noqa: E402

GAME = os.path.join(ROOT, "re/private/run/c/RESOURCE")
PROBE = os.path.join(ROOT, "build/bifi_probe")


def room_sprites():
    """Alle Bilder der Ressourcentabellen der Räume (ab Eintrag 1; 0 = Palette)."""
    out = []
    fg = FGroup(open(os.path.join(GAME, "BFROOM.DAT"), "rb").read())
    for i in range(1, len(fg)):
        parts = mem_group(fg.get(i))
        rdo = parts[5] if len(parts) > 5 else None
        if not rdo:
            continue
        h = rdo[-0x24:]
        ntab = struct.unpack_from("<H", h, 0x12)[0]
        tab = struct.unpack_from("<I", h, 0x1C)[0]
        offs = struct.unpack_from("<%dI" % ntab, rdo, tab)
        ends = sorted(set(offs) | {tab})
        for o in offs[1:]:
            nxt = min(e for e in ends if e > o) if any(e > o for e in ends) else len(rdo)
            out.append(bytes(rdo[o:nxt]))
    return out


def main():
    count = int(sys.argv[1]) if len(sys.argv) > 1 else 3000
    rng = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 1)
    sprites = [s for s in room_sprites() if len(s) >= 8]
    emu = Emu(os.path.join(ROOT, "re/private/unpacked/xp01.unp.exe"), dgroup=0x350A)
    screen = emu.alloc(320 * 200)
    sprseg = emu.alloc(0x10000)
    cases, expected = [], []
    for n in range(count):
        s = rng.choice(sprites)
        w, h = struct.unpack_from("<HH", s, 0)
        x0, y0 = rng.randrange(0, 200), rng.randrange(0, 120)
        cw, ch = rng.randrange(1, 321 - x0), rng.randrange(1, 201 - y0)
        x = rng.randrange(x0 - w - 8, x0 + cw + 8)
        y = rng.randrange(y0 - h - 8, y0 + ch + 8)
        emu.write(screen, 0, bytes((i * 7 + n) & 0xFF for i in range(320 * 200)))
        emu.write(sprseg, 0, s)
        # sprite_set_target(clip_x, clip_y, clip_w, clip_h, pitch, ?, far ziel)
        emu.call_far(0x2EA0, 0x0E24, [x0, y0, cw, ch, 320, 0, 0, screen])
        ax, _ = emu.call_far(0x2EA0, 0x0E5F, [x & 0xFFFF, y & 0xFFFF, 0, sprseg])
        expected.append("%08x %d" % (zlib.crc32(emu.read(screen, 0, 320 * 200)) & 0xFFFFFFFF,
                                     ax if ax < 0x8000 else ax - 0x10000))
        cases.append(struct.pack("<6hI", x0, y0, cw, ch, x, y, len(s)) + s)
    with tempfile.NamedTemporaryFile(delete=False) as f:
        f.write(b"".join(cases))
        path = f.name
    try:
        got = subprocess.run([PROBE, "sprite", path], capture_output=True, text=True,
                             check=True).stdout.split("\n")
    finally:
        os.unlink(path)
    bad = [i for i in range(count) if got[i] != expected[i]]
    for i in bad[:10]:
        print("Fall %d: Original %s, Port %s" % (i, expected[i], got[i]))
    print("%d Fälle, %d Abweichungen" % (count, len(bad)))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
