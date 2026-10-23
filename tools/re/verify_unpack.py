#!/usr/bin/env python3
"""Verify an unpacked EXE against the packed original by emulation.

The packed original is loaded like DOS would (PSP at LOAD_SEG-0x10, image at
LOAD_SEG) and its own decompression stubs (PARSEC + LZEXE) are executed in
Unicorn until the far jump to the original entry point. The resulting memory
is then compared with the unpacked EXE loaded at the same segment with its
relocation table applied.

usage: verify_unpack.py PACKED.EXE UNPACKED.EXE
exit status 0 = identical
"""
import struct
import sys
import os

from unicorn import Uc, UC_ARCH_X86, UC_MODE_16, UC_HOOK_CODE, UC_HOOK_INTR
from unicorn.x86_const import (UC_X86_REG_CS, UC_X86_REG_DS, UC_X86_REG_ES, UC_X86_REG_SS,
                               UC_X86_REG_SP, UC_X86_REG_IP, UC_X86_REG_AX)

sys.path.insert(0, os.path.dirname(__file__))
from mz import MZ  # noqa: E402

PSP_SEG = 0x0FF0
LOAD_SEG = PSP_SEG + 0x10
MEM = 0x100000


def run_packed(path):
    m = MZ(path)
    uc = Uc(UC_ARCH_X86, UC_MODE_16)
    uc.mem_map(0, MEM)
    base = LOAD_SEG * 16
    # minimal PSP: INT 20h at 0, top of memory segment at 2 (PKLITE checks it)
    uc.mem_write(PSP_SEG * 16, b"\xCD\x20" + struct.pack("<H", 0x9FFF))
    uc.mem_write(base, bytes(m.image))
    for seg, off in m.relocs:
        a = base + seg * 16 + off
        v = struct.unpack("<H", uc.mem_read(a, 2))[0]
        uc.mem_write(a, struct.pack("<H", (v + LOAD_SEG) & 0xFFFF))
    for reg, val in ((UC_X86_REG_DS, PSP_SEG), (UC_X86_REG_ES, PSP_SEG),
                     (UC_X86_REG_SS, LOAD_SEG + m.ss), (UC_X86_REG_SP, m.sp),
                     (UC_X86_REG_CS, LOAD_SEG + m.cs), (UC_X86_REG_IP, m.ip)):
        uc.reg_write(reg, val)
    result = {}

    def on_code(uc_, addr, size, _):
        cs = uc_.reg_read(UC_X86_REG_CS)
        ip = uc_.reg_read(UC_X86_REG_IP)
        # entry reached once execution leaves the stub segments into the low image
        if cs * 16 + ip < base + 0x10 * 0x100 and cs >= LOAD_SEG and "entry" not in result:
            result["entry"] = (cs - LOAD_SEG, ip)
            result["ss"] = uc_.reg_read(UC_X86_REG_SS) - LOAD_SEG
            result["sp"] = uc_.reg_read(UC_X86_REG_SP)
            uc_.emu_stop()

    def on_int(uc_, intno, _):
        raise RuntimeError("stub executed INT %02X, AX=%04X" % (intno, uc_.reg_read(UC_X86_REG_AX)))

    uc.hook_add(UC_HOOK_CODE, on_code)
    uc.hook_add(UC_HOOK_INTR, on_int)
    uc.emu_start(LOAD_SEG * 16 + m.cs * 16 + m.ip, MEM, count=50_000_000)
    if "entry" not in result:
        raise RuntimeError("original entry point not reached")
    return uc, result


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 2
    uc, res = run_packed(argv[1])
    u = MZ(argv[2])
    print("emulated entry %04X:%04X stack %04X:%04X" % (res["entry"] + (res["ss"], res["sp"])))
    print("unpacked header entry %04X:%04X stack %04X:%04X" % (u.cs, u.ip, u.ss, u.sp))
    img = bytearray(u.image)
    for seg, off in u.relocs:
        a = seg * 16 + off
        v = struct.unpack_from("<H", img, a)[0]
        struct.pack_into("<H", img, a, (v + LOAD_SEG) & 0xFFFF)
    emu = bytes(uc.mem_read(LOAD_SEG * 16, len(img)))
    diffs = [i for i in range(len(img)) if img[i] != emu[i]]
    ok = not diffs and res["entry"] == (u.cs, u.ip) and (res["ss"], res["sp"]) == (u.ss, u.sp)
    print("image bytes compared: %d, differences: %d" % (len(img), len(diffs)))
    if diffs:
        print("first differences at:", ", ".join("0x%05X" % d for d in diffs[:10]))
    print("RESULT:", "IDENTICAL" if ok else "MISMATCH")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
