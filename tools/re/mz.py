#!/usr/bin/env python3
"""Minimal MZ (DOS EXE) inspection helper for the Bi-Fi 2 reverse-engineering work.

Usage:
  mz.py info   FILE                       header, relocations, segment list
  mz.py dis    FILE SEG:OFF [COUNT]       disassemble COUNT instructions (16 bit)
  mz.py find   FILE HEX|"text"            find byte pattern, print as image-relative SEG:OFF
  mz.py xref   FILE SEG:OFF               find near references (imm16 == OFF) in segment SEG

Addresses are image-relative (load segment 0), i.e. what Ghidra shows when the
image base is 0000:0000. Only the Python standard library and capstone are used.
"""
import struct
import sys


class MZ:
    def __init__(self, path):
        self.raw = open(path, "rb").read()
        h = struct.unpack_from("<2s13H", self.raw, 0)
        (self.sig, self.last_page, self.pages, self.nreloc, self.hdr_paras,
         self.min_alloc, self.max_alloc, self.ss, self.sp, self.csum,
         self.ip, self.cs, self.reloc_off, self.ovl) = h
        if self.sig not in (b"MZ", b"ZM"):
            raise ValueError("not an MZ executable")
        size = self.pages * 512 - ((512 - self.last_page) if self.last_page else 0)
        self.file_image_end = size
        self.image_start = self.hdr_paras * 16
        self.image = bytearray(self.raw[self.image_start:size])
        # relocation entries are stored as (offset, segment); keep them as (segment, offset)
        self.relocs = []
        for i in range(self.nreloc):
            off, seg = struct.unpack_from("<HH", self.raw, self.reloc_off + 4 * i)
            self.relocs.append((seg, off))

    def segments(self):
        """Segment values referenced by relocation targets (plus CS/SS)."""
        segs = {self.cs, self.ss}
        for seg, off in self.relocs:
            lin = seg * 16 + off
            if lin + 2 <= len(self.image):
                segs.add(struct.unpack_from("<H", self.image, lin)[0])
        return sorted(segs)

    def lin(self, seg, off):
        return seg * 16 + off


def parse_addr(s):
    seg, off = s.split(":")
    return int(seg, 16), int(off, 16)


def cmd_info(m):
    print(f"header paras {m.hdr_paras} -> image at file 0x{m.image_start:X}, "
          f"image size 0x{len(m.image):X}")
    print(f"overlay data after image: {len(m.raw) - m.file_image_end} bytes")
    print(f"CS:IP {m.cs:04X}:{m.ip:04X}  SS:SP {m.ss:04X}:{m.sp:04X}")
    print(f"min/max alloc paras {m.min_alloc}/{m.max_alloc}, relocations {m.nreloc}")
    segs = m.segments()
    print("segments referenced:", " ".join(f"{s:04X}" for s in segs))


def cmd_dis(m, addr, count=40):
    import capstone
    seg, off = parse_addr(addr)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_16)
    base = seg * 16
    code = bytes(m.image[base + off:base + off + count * 8])
    for n, ins in enumerate(md.disasm(code, off)):
        if n >= count:
            break
        print(f"{seg:04X}:{ins.address:04X}  {ins.bytes.hex():<14} {ins.mnemonic} {ins.op_str}")


def cmd_find(m, pat):
    if pat.startswith('"'):
        needle = pat.strip('"').encode("latin1")
    else:
        needle = bytes.fromhex(pat)
    segs = m.segments()
    i = m.image.find(needle)
    while i >= 0:
        seg = max([s for s in segs if s * 16 <= i] or [0])
        print(f"{seg:04X}:{i - seg * 16:04X}  (lin 0x{i:05X})")
        i = m.image.find(needle, i + 1)


def cmd_xref(m, addr):
    seg, off = parse_addr(addr)
    segs = m.segments()
    nxt = min([s for s in segs if s > seg] or [len(m.image) // 16])
    data = m.image[seg * 16:nxt * 16]
    needle = struct.pack("<H", off)
    i = data.find(needle)
    while i >= 0:
        print(f"{seg:04X}:{i:04X}  ctx {data[max(0, i - 3):i + 2].hex()}")
        i = data.find(needle, i + 1)


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 1
    m = MZ(argv[2])
    if argv[1] == "info":
        cmd_info(m)
    elif argv[1] == "dis":
        cmd_dis(m, argv[3], int(argv[4]) if len(argv) > 4 else 40)
    elif argv[1] == "find":
        cmd_find(m, argv[3])
    elif argv[1] == "xref":
        cmd_xref(m, argv[3])
    else:
        print(__doc__)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
