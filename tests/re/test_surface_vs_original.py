#!/usr/bin/env python3
"""Differenztest: Zeichenflächen-Grundfunktionen (gfx/surface.cpp) gegen XP01 2B72 (Unicorn).

Ziel ist der VGA-Bildschirm (surf_set(NULL)); zufällige Rechtecke, Linien, Rahmen, Bilder
(auch teilweise außerhalb, mit Zeilenumbruch über den Rand) und Bildausschnitte.
Aufruf: python3 tests/re/test_surface_vs_original.py [ANZAHL] [SEED]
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
from emu import Emu  # noqa: E402

SEG = 0x2B72


def main():
    count = int(sys.argv[1]) if len(sys.argv) > 1 else 2000
    rng = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 11)
    emu = Emu(os.path.join(ROOT, "re/private/unpacked/xp01.unp.exe"), dgroup=0x350A)
    emu.write(0xA000, 0, bytes((i * 3 + 1) & 0xFF for i in range(64000)))
    emu.call_far(SEG, 0x0224, [0, 0])  # surf_set(NULL)
    imgseg, outseg = emu.alloc(0x10000), emu.alloc(0x10000)
    ops, ref = [], []
    for _ in range(count):
        code = rng.choices(range(8), weights=[4, 3, 3, 3, 3, 3, 2, 1])[0]
        x, y = rng.randrange(0, 330), rng.randrange(0, 205)
        w, h = rng.randrange(1, 90), rng.randrange(1, 60)
        col = rng.randrange(256)
        img = b""
        sx = sy = 0
        if code in (4, 5):
            iw, ih = rng.randrange(1, 100), rng.randrange(1, 60)
            img = struct.pack("<HH", iw, ih) + bytes(rng.randrange(256) for _ in range(iw * ih))
            if code == 5:
                sx, sy = rng.randrange(0, iw), rng.randrange(0, ih)
                w, h = rng.randrange(1, iw - sx + 1), rng.randrange(1, ih - sy + 1)
            emu.write(imgseg, 0, img)
        extra = 0
        if code == 0:
            emu.call_far(SEG, 0x00D2, [x, y, w, h, col])
        elif code == 1:
            emu.call_far(SEG, 0x0140, [x, y, w, col])
        elif code == 2:
            emu.call_far(SEG, 0x0170, [x, y, h, col])
        elif code == 3:
            w, h = max(w, 2), max(h, 3)
            emu.call_far(SEG, 0x026A, [x, y, w, h, col])
        elif code == 4:
            emu.call_far(SEG, 0x0048, [x, y, 0, imgseg])
        elif code == 5:
            emu.call_far(SEG, 0x0082, [x, y, 0, imgseg, sx, sy, w, h])
        elif code == 6:
            emu.write(outseg, 0, bytes(0x10000))
            emu.call_far(SEG, 0x0008, [x, y, w, h, 0, outseg])
            extra = zlib.crc32(emu.read(outseg, 0, 4 + w * h)) & 0xFFFFFFFF
        elif code == 7:
            emu.call_far(SEG, 0x010A, [col])
        if code == 2:
            args = [x, y, h, 0, col, 0, 0]
        else:
            args = [x, y, w, h, col, sx, sy]
        ref.append("%08x %08x" % (zlib.crc32(emu.read(0xA000, 0, 64000)) & 0xFFFFFFFF, extra))
        ops.append(struct.pack("<B7hI", code, *args, len(img)) + img)
    with tempfile.NamedTemporaryFile(delete=False) as f:
        f.write(b"".join(ops))
        path = f.name
    try:
        got = subprocess.run([os.path.join(ROOT, "build/bifi_probe"), "surface", path], capture_output=True,
                             text=True, check=True).stdout.split("\n")
    finally:
        os.unlink(path)
    bad = [i for i in range(count) if got[i] != ref[i]]
    if os.environ.get("BIFI_DEBUG_OP"):
        k = int(os.environ["BIFI_DEBUG_OP"])
        print("Op", k, struct.unpack_from("<B7h", ops[k]), ref[k], got[k])
    for i in bad[:8]:
        print("Op %d (%s): Original %s, Port %s" % (i, struct.unpack_from("<B7h", ops[i]), ref[i], got[i]))
    print("%d Operationen, %d Abweichungen" % (count, len(bad)))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
