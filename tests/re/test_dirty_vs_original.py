#!/usr/bin/env python3
"""Differenztest: Dirty-Blöcke (gfx/dirty.cpp) gegen XP01 2C3C (Unicorn).

Zufällige Folgen aller 15 Operationen (markieren, prüfen, altern, kopieren, Spannenliste,
Kachelkarte); nach jeder Operation werden Flagfeld, Rückgabe, Zielbild und Kachelkarte
(CRC-32) verglichen. Aufruf: python3 tests/re/test_dirty_vs_original.py [ANZAHL] [SEED]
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

SEG = 0x2C3C
FUNCS = {3: 0x2036, 4: 0x2063, 5: 0x2094, 6: 0x20C1, 7: 0x20F2, 8: 0x2134}


def main():
    count = int(sys.argv[1]) if len(sys.argv) > 1 else 4000
    rng = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 5)
    emu = Emu(os.path.join(ROOT, "re/private/unpacked/xp01.unp.exe"), dgroup=0x350A)
    src, dst = emu.alloc(64000), emu.alloc(64000)
    tmap = emu.alloc(20 * 50)
    emu.write(src, 0, bytes((i * 13 + 5) & 0xFF for i in range(64000)))
    emu.write(dst, 0, bytes(64000))
    emu.write(tmap, 0, bytes(1000))
    emu.write(SEG, 0, bytes(4000))            # flags
    emu.write(SEG, 0xFA0, bytes(0x1000))      # spans
    ops, ref = [], []
    last = None
    for _ in range(count):
        code = rng.choices(range(15), weights=[1, 2, 1, 6, 4, 4, 3, 2, 2, 2, 2, 2, 2, 2, 3])[0]
        if code == 11 and last != 10:
            code = 10  # copy_spans only directly after build_spans
        x = rng.randrange(-40, 340); y = rng.randrange(-40, 230)
        w = rng.randrange(-8, 200); h = rng.randrange(-8, 140)
        th = rng.choice((4, 8, 12, 16, 16, 16, 20, 32)); rows = rng.randrange(1, 200 // th + 1)
        args = [x, y, w, h, th, rows]
        r = 0
        if code == 0:
            emu.call_far(SEG, 0x1FA4, [])
        elif code == 1:
            emu.call_far(SEG, 0x1FB5, [])
        elif code == 2:
            emu.call_far(SEG, 0x1FC4, [])
        elif code in FUNCS:
            ax, _ = emu.call_far(SEG, FUNCS[code], [x & 0xFFFF, y & 0xFFFF, w & 0xFFFF, h & 0xFFFF])
            # dirty_test returns a row count, the spread variants 0/1 (exact AX compared)
            r = (ax if ax < 0x8000 else ax - 0x10000) if code >= 6 else 0
        elif code == 9:
            emu.call_far(SEG, 0x217A, [0, src, 0, dst])
        elif code == 10:
            emu.call_far(SEG, 0x21EA, [])
        elif code == 11:
            emu.call_far(SEG, 0x226E, [0, src, 0, dst])
        elif code == 12:
            emu.call_far(SEG, 0x22B6, [0, src, 0, dst])
        elif code == 13:
            emu.call_far(SEG, 0x2326, [0, src, 0, dst, x & 0xFFFF, y & 0xFFFF, w & 0xFFFF, h & 0xFFFF])
        elif code == 14:
            ax, _ = emu.call_far(SEG, 0x23C0, [0, tmap, 16, th, 20, rows])
            r = ax if ax < 0x8000 else ax - 0x10000
        last = code
        crc = lambda seg, off, n: zlib.crc32(emu.read(seg, off, n)) & 0xFFFFFFFF
        ref.append("%08x %d %08x %08x" % (crc(SEG, 0, 4000), r, crc(dst, 0, 64000), crc(tmap, 0, 1000)))
        ops.append(struct.pack("<B6h", code, *args))
    with tempfile.NamedTemporaryFile(delete=False) as f:
        f.write(b"".join(ops))
        path = f.name
    try:
        got = subprocess.run([os.path.join(ROOT, "build/bifi_probe"), "dirty", path], capture_output=True,
                             text=True, check=True).stdout.split("\n")
    finally:
        os.unlink(path)
    bad = [i for i in range(count) if got[i] != ref[i]]
    for i in bad[:8]:
        print("Op %d (%s): Original %s, Port %s" % (i, struct.unpack("<B6h", ops[i]), ref[i], got[i]))
    print("%d Operationen, %d Abweichungen" % (count, len(bad)))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
