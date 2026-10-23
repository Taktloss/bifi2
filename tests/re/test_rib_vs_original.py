#!/usr/bin/env python3
"""Differenztest: tools/extract/rib.py gegen den Originalentpacker XP01 2E84:0000 (Unicorn).

Benötigt die lokal entpackten Originaldateien (re/private/, nicht im Repo).
Aufruf: python3 tests/re/test_rib_vs_original.py [DATEI.DAT ...]
"""
import glob
import os
import struct
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
sys.path.insert(0, os.path.join(ROOT, "tools", "re"))
sys.path.insert(0, os.path.join(ROOT, "tools", "extract"))
from emu import Emu  # noqa: E402
import rib  # noqa: E402


def original_unpack(emu, packed, size):
    seg = emu.alloc(size + 16)
    emu.write(seg, 0, packed)
    emu.call_far(0x2E84, 0x0000, [0, seg, len(packed) & 0xFFFF, len(packed) >> 16,
                                  size & 0xFFFF, size >> 16])
    return emu.read(seg, 0, size)


def main():
    files = sys.argv[1:] or sorted(glob.glob(os.path.join(ROOT, "re/private/game/RESOURCE/*.DAT")))
    emu = Emu(os.path.join(ROOT, "re/private/unpacked/xp01.unp.exe"), dgroup=0x350A)
    bad = 0
    for f in files:
        data = open(f, "rb").read()
        if data[:4] != rib.MAGIC:
            continue
        size = struct.unpack_from("<I", data, 4)[0]
        if size > 0x60000:
            print("übersprungen (zu groß für Testpuffer):", f)
            continue
        ref = original_unpack(emu, data[8:], size)
        mine = rib.unpack_file(data)
        ok = ref == mine
        bad += not ok
        print("%-12s %6d -> %6d  %s" % (os.path.basename(f), len(data), size, "OK" if ok else "ABWEICHUNG"))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
