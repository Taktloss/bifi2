#!/usr/bin/env python3
"""Differenztest: Spiel-RNG (core/rng.cpp) gegen XP01 303D:0024 rnd_range (Unicorn).

Zufällige (lo, hi)-Paare inkl. lo >= hi und Grenzwerte; Startzustand über rnd_seed.
Aufruf: python3 tests/re/test_rng_vs_original.py [ANZAHL] [SEED]
"""
import os
import random
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
sys.path.insert(0, os.path.join(ROOT, "tools", "re"))
from emu import Emu  # noqa: E402


def main():
    count = int(sys.argv[1]) if len(sys.argv) > 1 else 20000
    rng = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 3)
    seed = rng.getrandbits(32)
    pairs = []
    for _ in range(count):
        k = rng.random()
        if k < 0.1:
            lo = rng.randrange(0x10000); hi = rng.randrange(lo + 1)   # lo >= hi
        elif k < 0.2:
            lo = rng.randrange(0xFFFF); hi = 0xFFFF if lo else 0xFFFE
        else:
            lo = rng.randrange(0, 0x100); hi = lo + rng.randrange(1, 0x6000)
        pairs.append((lo, hi))
    emu = Emu(os.path.join(ROOT, "re/private/unpacked/xp01.unp.exe"), dgroup=0x350A)
    emu.call_far(0x303D, 0x0006, [seed & 0xFFFF, seed >> 16])
    ref = []
    for lo, hi in pairs:
        ax, _ = emu.call_far(0x303D, 0x0024, [lo, hi])
        st = struct.unpack("<I", emu.read(0x303D, 2, 4))[0]
        ref.append("%04x %08x" % (ax, st))
    with tempfile.NamedTemporaryFile(delete=False) as f:
        f.write(b"".join(struct.pack("<HH", lo, hi) for lo, hi in pairs))
        path = f.name
    try:
        got = subprocess.run([os.path.join(ROOT, "build/bifi_probe"), "rng", path, str(seed)],
                             capture_output=True, text=True, check=True).stdout.split("\n")
    finally:
        os.unlink(path)
    bad = [i for i in range(count) if got[i] != ref[i]]
    for i in bad[:5]:
        print("Fall %d %s: Original %s, Port %s" % (i, pairs[i], ref[i], got[i]))
    print("%d Aufrufe, %d Abweichungen" % (count, len(bad)))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
