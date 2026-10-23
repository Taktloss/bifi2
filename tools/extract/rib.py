#!/usr/bin/env python3
"""RIB-Kompression (Bi-Fi 2) entpacken – Nachbildung von XP01 2E84:0000.

Datei:  "RIB\\0" + uint32 LE entpackte Größe + gepackte Daten (Dateigröße − 8).
Das Original entpackt rückwärts an Ort und Stelle: die gepackten Daten liegen am Anfang
eines Puffers der Größe `unpacked`; gelesen wird vom letzten gepackten Byte abwärts,
geschrieben vom letzten Zielbyte abwärts. Ende, sobald der Lesezeiger den Schreibzeiger
erreicht (Rest steht bereits an Ort und Stelle) bzw. der Schreibzeiger den Anfang
unterschreitet. Doku: docs/formats/rib.md

Aufruf: tools/extract/rib.py EINGABE AUSGABE
"""
import struct
import sys

MAGIC = b"RIB\0"


def unpack_inplace(packed: bytes, unpacked_size: int) -> bytes:
    """Exakte Nachbildung der Puffer-Semantik (rückwärts, in einem gemeinsamen Puffer)."""
    if len(packed) == unpacked_size:
        return bytes(packed)
    buf = bytearray(max(unpacked_size, len(packed)))
    buf[:len(packed)] = packed
    si = len(packed) - 1        # nächstes zu lesendes Byte (rückwärts)
    di = unpacked_size - 1      # nächstes zu schreibendes Byte (rückwärts)

    def rd():
        nonlocal si
        b = buf[si]
        si -= 1
        return b

    while di >= 0 and si < di:
        c = rd()
        hi = c >> 4
        if hi >= 6:                         # 60h..FFh: Kopie, Länge (c>>4)-2, Distanz 12 Bit + 2
            count = hi - 2
            dist = ((c & 0x0F) << 8 | rd()) + 2
        elif hi == 5:                       # 5Xh: Kopie, Länge Byte+14, Distanz 12 Bit + 2
            lo = rd()
            count = rd() + 0x0E
            dist = ((c & 0x0F) << 8 | lo) + 2
        elif hi == 4:
            if c == 0x40:                   # Literal, Länge = Wort
                # dec si; lodsw: Wort aus den Bytes [si-1], [si] (LE), danach si -= 2 (+1 zurück)
                count = buf[si - 1] | buf[si] << 8
                si -= 2
                for _ in range(count):
                    buf[di] = rd()
                    di -= 1
                continue
            if c == 0x41:                   # Kopie, Distanz = Wort, Länge = Wort
                dist = buf[si - 1] | buf[si] << 8
                si -= 2
                count = buf[si - 1] | buf[si] << 8
                si -= 2
            elif c == 0x42:                 # Kopie, Distanz = Wort, Länge = Byte+17
                dist = buf[si - 1] | buf[si] << 8
                si -= 2
                count = rd() + 0x11
            else:                           # 43h..4Fh: Kopie, Länge (c&F)+1, Distanz = 2 Byte (hi zuerst)
                count = (c & 0x0F) + 1
                dist = rd() << 8
                dist |= rd()
        elif hi == 3:                       # Literal, Länge ((c&F)<<8|Byte)+17
            count = ((c & 0x0F) << 8 | rd()) + 0x11
            for _ in range(count):
                buf[di] = rd()
                di -= 1
            continue
        elif hi == 2:                       # Literal, Länge (c&F)+1
            count = (c & 0x0F) + 1
            for _ in range(count):
                buf[di] = rd()
                di -= 1
            continue
        elif hi == 1:                       # Füllen, Länge ((c&F)<<8|Byte)+20, Wert Byte
            count = ((c & 0x0F) << 8 | rd()) + 0x14
            v = rd()
            for _ in range(count):
                buf[di] = v
                di -= 1
            continue
        else:                               # 0Xh: Füllen, Länge c+4, Wert Byte
            count = c + 4
            v = rd()
            for _ in range(count):
                buf[di] = v
                di -= 1
            continue
        src = di + dist
        for _ in range(count):
            buf[di] = buf[src]
            di -= 1
            src -= 1
    return bytes(buf[:unpacked_size])


def unpack_file(data: bytes) -> bytes:
    if data[:4] != MAGIC:
        return data
    size = struct.unpack_from("<I", data, 4)[0]
    return unpack_inplace(data[8:], size)


def main():
    data = open(sys.argv[1], "rb").read()
    out = unpack_file(data)
    open(sys.argv[2], "wb").write(out)
    print("%s: %d -> %d Byte" % (sys.argv[1], len(data), len(out)))


if __name__ == "__main__":
    main()
