#!/usr/bin/env python3
"""Decrypt the installer archive BIFI.PAK into a plain PKZIP file.

BIFI.PAK is a PKZIP 1.x archive XORed with a 32-byte key that repeats from
file offset 0 (see docs/formats/pak.md). The key is the word table used by
the installer's read routine (INSTALL.EXE, unpacked, 1213:0253).

usage: unpak.py BIFI.PAK OUT.ZIP
"""
import struct
import sys

# orig: INSTALL.EXE 1213:0253 – XOR words applied to every 32-byte block of the read buffer
KEY_WORDS = (0x4172, 0x7449, 0x6E73, 0x7461, 0x6C6C, 0x2028, 0x4329, 0x2031,
             0x3939, 0x3320, 0x5065, 0x7465, 0x7220, 0x5361, 0x6261, 0x7468)
KEY = struct.pack("<16H", *KEY_WORDS)


def decrypt(data):
    return bytes(b ^ KEY[i & 31] for i, b in enumerate(data))


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 1
    out = decrypt(open(argv[1], "rb").read())
    if out[:4] != b"PK\x03\x04":
        raise SystemExit("decrypted data does not start with a PKZIP local header")
    open(argv[2], "wb").write(out)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
