#!/usr/bin/env python3
"""FGROUP-Container (Bi-Fi 2) lesen – Nachbildung von XP01 1104:11A9 (fgroup_open).

Aufbau: uint32 offset[n]; uint32 0; uint32 size[n]; Daten. n = Anzahl der Offsets ≠ 0 vor dem
Abschluss (muss in den ersten 0x1400 Byte liegen). Eintrag:
  size < 8                -> leer
  Daten beginnen "NULLPTR" (4 Byte verglichen) -> Null-Eintrag (offset = size = 0)
  Daten beginnen "RIB\\0"  -> gepackt (siehe rib.py): offset += 8, size -= 8, entpackt = Kopf
  sonst                   -> ungepackt
Doku: docs/formats/fgroup.md

Aufruf: tools/extract/fgroup.py DATEI AUSGABEVERZEICHNIS   (schreibt NNN.bin je Eintrag)
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rib  # noqa: E402

NULLPTR = b"NULL"


class FGroup:
    def __init__(self, data: bytes):
        head = data[:0x1400]
        if head[:4] == rib.MAGIC:
            raise ValueError("gepackte FGROUP wird vom Original abgelehnt")
        nmax = len(head) // 4
        n = 0
        while n < nmax and struct.unpack_from("<I", head, 4 * n)[0] != 0:
            n += 1
        if n == 0 or n == nmax:
            raise ValueError("keine FGROUP")
        self.data = data
        self.offsets = list(struct.unpack_from("<%dI" % n, data, 0))
        self.sizes = list(struct.unpack_from("<%dI" % n, data, 4 * (n + 1)))
        self.unpacked = [0] * n
        for i in range(n):
            if self.sizes[i] < 8:
                self.unpacked[i] = 0
                continue
            h = data[self.offsets[i]:self.offsets[i] + 8]
            if h[:4] == NULLPTR:
                self.offsets[i] = self.sizes[i] = self.unpacked[i] = 0
            elif h[:4] == rib.MAGIC:
                self.offsets[i] += 8
                self.sizes[i] -= 8
                self.unpacked[i] = struct.unpack_from("<I", h, 4)[0]

    def __len__(self):
        return len(self.offsets)

    def raw(self, i):
        return self.data[self.offsets[i]:self.offsets[i] + self.sizes[i]]

    def get(self, i):
        """Eintrag entpackt (bzw. roh, wenn nicht gepackt)."""
        r = self.raw(i)
        if self.unpacked[i]:
            return rib.unpack_inplace(r, self.unpacked[i])
        return r


def main():
    fg = FGroup(open(sys.argv[1], "rb").read())
    os.makedirs(sys.argv[2], exist_ok=True)
    for i in range(len(fg)):
        d = fg.get(i)
        open(os.path.join(sys.argv[2], "%03d.bin" % i), "wb").write(d)
        print("%3d off=%06x size=%6d unpacked=%6d -> %6d %s" % (
            i, fg.offsets[i], fg.sizes[i], fg.unpacked[i], len(d), d[:8].hex()))


if __name__ == "__main__":
    main()
