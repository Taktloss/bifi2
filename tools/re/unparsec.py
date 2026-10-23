#!/usr/bin/env python3
"""Strip the "PARSEC" protection envelope from the Bi-Fi 2 executables.

Structure (see docs/BINARY.md, section "Schutzhülle PARSEC"):

  MZ header (0x20 bytes, 0 relocations, "PRSC" at 0x1C)
  image:
    [0 .. lzseg*16)          LZEXE 0.91 compressed program
    [lzseg*16 ..)            LZEXE 0.91 decompressor (header block intact)
    [parsec*16 ..)           PARSEC stub = MZ entry point, IP 01D0
  109 bytes trailer text ("A PARSEC Production ...")

PARSEC stub, layer 1 (stub offset 01D0):
  decrypts stub[000C..01CE) word by word:
     plain = cipher ^ bp ^ word(stub[bx]);  bp += plain
  bx runs 01D0..0218 (73 byte-steps, i.e. the stub code itself is the key)
  and restarts every 73 words. The last plain word must be 'NS' (534E).
  Then jumps to the near address stored in stub[01CA].
PARSEC stub, layer 2 (stub offset 0187):
  decrypts stub[0000..000A) (5 words) with
     plain = cipher ^ bx;  bx = rcr(bx + plain)   (rcr through the add carry)
  starting with bx = 1234h; word 4 must be 'NS'.
  Words 0..3 are the entry CS:IP / SS:SP of the wrapped program (relative).

The wrapped program is a normal LZEXE 0.91 file whose MZ header was
replaced. This tool rebuilds that header (signature "LZ91" at 0x1C) so
standard tools (deark -m lzexe, UNLZEXE) can decompress it.

usage: unparsec.py IN.EXE OUT_LZ91.EXE
"""
import struct
import sys

sys.path.insert(0, __import__("os").path.dirname(__file__))
from mz import MZ  # noqa: E402

STUB_IP = 0x01D0
NS = 0x534E


def word(buf, off):
    return struct.unpack_from("<H", buf, off)[0]


def decrypt_layer1(stub):
    si, cx, bp = 0x000C, 0x1C2 // 2, 0
    ax = 0
    while cx:
        dx, bx = 0x49, 0x01D0
        while True:
            ax = word(stub, si) ^ bp ^ word(stub, bx)
            bp = (bp + ax) & 0xFFFF
            struct.pack_into("<H", stub, si, ax)
            si += 2
            bx += 1
            dx -= 1
            cx -= 1
            if cx == 0 or dx == 0:  # loopne: ZF comes from "dec dx"
                break
    if ax != NS:
        raise ValueError("PARSEC layer 1 check failed (%04X)" % ax)


def decrypt_layer2(stub):
    bx = 0x1234
    out = []
    for i in range(5):
        ax = word(stub, 2 * i) ^ bx
        out.append(ax)
        s = bx + ax
        bx = ((s & 0xFFFF) >> 1) | ((s >> 16) << 15)
    if out[4] != NS:
        raise ValueError("PARSEC layer 2 check failed (%04X)" % out[4])
    ip, cs, sp, ss = out[:4]
    return ip, cs, sp, ss


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 1
    m = MZ(argv[1])
    if m.raw[0x1C:0x20] != b"PRSC" or m.ip != STUB_IP or m.nreloc != 0:
        raise SystemExit("not a PARSEC-wrapped executable")
    stub = bytearray(m.image[m.cs * 16:])
    decrypt_layer1(stub)
    ip, cs, sp, ss = decrypt_layer2(stub)

    lz = m.image[cs * 16:]
    lz_hdr = struct.unpack_from("<7H", lz, 0)  # IP CS SP SS cpara inc dlen
    if lz[0xF7:0xFC] != b"*FAB*" or ip != 0x000E:
        raise SystemExit("wrapped program is not LZEXE 0.91")
    image = bytes(m.image[:m.cs * 16])  # drop the PARSEC stub segment
    hdr_paras = 2
    total = hdr_paras * 16 + len(image)
    hdr = struct.pack("<2s13H4s", b"MZ", total % 512, (total + 511) // 512, 0, hdr_paras,
                      m.min_alloc, m.max_alloc, ss, sp, 0, ip, cs, 0x1C, 0, b"LZ91")
    open(argv[2], "wb").write(hdr + image)
    print(f"PARSEC: entry {cs:04X}:{ip:04X} stack {ss:04X}:{sp:04X}")
    print("LZEXE header: orig IP {:04X} CS {:04X} SP {:04X} SS {:04X} "
          "cpara {:04X} inc {:04X} dlen {:04X}".format(*lz_hdr))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
