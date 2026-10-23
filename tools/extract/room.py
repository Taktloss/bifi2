#!/usr/bin/env python3
"""BFROOM.DAT in Räume und Raumteile zerlegen (NOD/ANI/OMP/DLG/MBX/RDO).

Jeder FGROUP-Eintrag ist eine Speicher-Gruppe (uint32 offset[6]; 0; uint32 size[6]; Daten),
Teile, die mit "NULLPTR" beginnen, fehlen. Beleg: XP01 12D5:01AA, Endungen DS:04E3.
Aufruf: tools/extract/room.py BFROOM.DAT AUSGABEVERZEICHNIS
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fgroup import FGroup  # noqa: E402

PARTS = ["NOD", "ANI", "OMP", "DLG", "MBX", "RDO"]


def mem_group(data):
    n = 0
    while struct.unpack_from("<I", data, 4 * n)[0] != 0:
        n += 1
    offs = struct.unpack_from("<%dI" % n, data, 0)
    sizes = struct.unpack_from("<%dI" % n, data, 4 * (n + 1))
    out = []
    for o, s in zip(offs, sizes):
        d = data[o:o + s]
        out.append(None if d[:7] == b"NULLPTR" else d)
    return out


def main():
    fg = FGroup(open(sys.argv[1], "rb").read())
    os.makedirs(sys.argv[2], exist_ok=True)
    for i in range(1, len(fg)):
        parts = mem_group(fg.get(i))
        info = []
        for name, d in zip(PARTS, parts):
            if d is None:
                continue
            open(os.path.join(sys.argv[2], "R%02d.%s" % (i, name)), "wb").write(d)
            info.append("%s=%d" % (name, len(d)))
        print("Raum %2d: %s" % (i, " ".join(info)))


if __name__ == "__main__":
    main()
