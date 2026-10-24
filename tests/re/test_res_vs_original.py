#!/usr/bin/env python3
"""Differenztest XP01 1104:0AE4 file_load, 206F res_load/res_load_tmp, 1104:1045 file_exists,
3044:014C str_cat – mit echten Ressourcen (DIALOG, PANELS, PLAYER, CMBMOU, PSMDRV, PRGVER)."""
import struct
import sys

from xp01diff import Xp01Diff

FULL = 0xFFFFFFFF


def main():
    d = Xp01Diff()
    e = d.emu
    ds = e.seg(0x350A)
    argv = e.alloc(64)
    e.write(argv, 16, b"C:\\BIFI2\\\0")
    e.write(argv, 0, struct.pack("<HH", 16, argv))
    e.write(ds, 0x61, struct.pack("<HH", 0, argv))
    s, s2, fi = e.alloc(0x100), e.alloc(0x100), e.alloc(0x80)
    for a, b in ((b"ABC", b"DEF"), (b"", b"X"), (b"Y", b"")):
        e.write(s, 0, a + b"\0")
        e.write(s2, 0, b + b"\0")
        d.check("3044:014C", [0, s, 0, s2], "str_cat", FULL)
    for name in (b"RESOURCE\\DIALOG.DAT", b"RESOURCE\\PANELS.DAT", b"RESOURCE\\PLAYER.DAT",
                 b"RESOURCE\\PRGVER.DAT", b"RESOURCE\\FEHLT.DAT"):
        e.write(s, 0, name + b"\0")
        d.check("1104:1045", [0, s], name.decode())
    for name in (b"RESOURCE\\DIALOG.DAT", b"RESOURCE\\PANELS.DAT", b"RESOURCE\\PLAYER.DAT",
                 b"RESOURCE\\CMBMOU.DAT", b"RESOURCE\\PSMDRV.DAT", b"RESOURCE\\PRGVER.DAT"):
        d.heap.init(0x3060, 0x6800)
        e.write(s, 0, name + b"\0")
        e.write(fi, 0, bytes(0x80))
        d.check("206F:0092", [0, fi, 0, s], name.decode(), FULL)
    # file_load into a given buffer (fileinfo: name, max, buffer)
    buf = e.alloc(0xA000)
    for name, mx in ((b"C:\\BIFI2\\RESOURCE\\PANELS.DAT", 0xA000), (b"RESOURCE\\PRGVER.DAT", 0x100)):
        e.write(fi, 0, bytes(0x80))
        e.write(fi, 0, name + b"\0")
        e.write(fi, 0x55, struct.pack("<IHH", mx, 0, buf))
        d.check("1104:0AE4", [0, fi], name.decode(), 0)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
