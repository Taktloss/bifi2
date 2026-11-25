#!/usr/bin/env python3
"""Differenztest XP00 1076 (Dateien, Anfordern mit Abbruch) und die Teile aus engine::Program,
die sie benutzen (11E8:006F file_read_huge, 1A97 rib_unpack, 1CEC/1D03 DOS-Hüllen):
file_load_into 0CE5 (auch Fehlerfälle → fatal_exit 080C), unpack_in_memory 094D, xalloc 0ECF,
res_load_from_group 1029 (PSMDRV.DAT wie im Systemstart), memgroup_size 1651."""
import struct
import sys

from xp00diff import Xp00Diff

FULL = 0xFFFFFFFF


def cstr(e, seg, off, s):
    e.write(seg, off, s + b"\0")


def main():
    d = Xp00Diff()
    e = d.emu
    s = e.alloc(0x200)
    buf = e.alloc(0x9800)
    big = e.alloc(0x18000)
    # whole files, then the error cases (missing, larger than max)
    for name, mx in ((b"RESOURCE\\CMBMOU.DAT", 0x8000), (b"RESOURCE\\PSMDRV.DAT", 0x9000),
                     (b"RESOURCE\\FEHLT.DAT", 0x8000), (b"RESOURCE\\CMBMOU.DAT", 0x100)):
        cstr(e, s, 0, name)
        d.check("1076:0CE5", [0, s, 0, buf, mx, 0], "%s max %X" % (name.decode(), mx), FULL)
    cstr(e, s, 0, b"RESOURCE\\CMBMOU.DAT")
    r = d.check("1076:0CE5", [0, s, 0, buf, 0x8000, 0], "CMBMOU", FULL)
    n = r[1] if r else 0
    d.check("1076:094D", [0, buf, n, 0, 0, 0, 0, 0], "RIB->neu", FULL)
    d.check("1076:094D", [0, buf, n, 0, 0, big, 0x8000, 0], "RIB->Puffer", FULL)
    d.check("1076:094D", [0, buf, n, 0, 0, big, 0x10, 0], "RIB->Puffer zu klein", FULL)
    e.write(buf, 0x9000, bytes(range(256)) * 4)  # raw (not RIB) data
    d.check("1076:094D", [0x9000, buf, 1000, 0, 0, big, 0x8000, 0], "roh", FULL)
    d.check("1076:094D", [0x9000, buf, 1000, 0, 0, 0, 0x20, 0], "roh->neu", FULL)
    # xalloc: normal, zero, too large
    for size in (0x10, 0x1000, 0, 0x100000):
        d.check("1076:0ECF", [size & 0xFFFF, size >> 16], "xalloc %X" % size, FULL)
    # PSMDRV.DAT as in the system start: group entries unpacked into new blocks
    cstr(e, s, 0, b"RESOURCE\\PSMDRV.DAT")  # RIB-packed: load, then unpack into `big`
    r = d.check("1076:0CE5", [0, s, 0, buf, 0x9800, 0], "PSMDRV", FULL)
    n = r[1] if r else 0
    d.check("1076:094D", [0, buf, n, 0, 0, big, 0xFFDC, 0], "PSMDRV entpacken", FULL)
    for i in (0, 1, 5):
        d.check("1076:1029", [0, big, i], "res_load_from_group %d" % i, FULL)
    # file_load with a fileinfo {name[81], +51 size, +55 max, +59 buffer}
    fi = e.alloc(0x60)
    for name, mx, bufp in ((b"RESOURCE\\CMBMOU.DAT", 0, 0), (b"RESOURCE\\CMBMOU.DAT", 0x8000, big << 16),
                           (b"RESOURCE\\CMBMOU.DAT", 0x10, big << 16), (b"RESOURCE\\PRGVER.DAT", 0, 0),
                           (b"RESOURCE\\PRGVER.DAT", 0x8000, big << 16), (b"RESOURCE\\FEHLT.DAT", 0, 0)):
        e.write(fi, 0, bytes(0x60))
        cstr(e, fi, 0, name)
        e.write(fi, 0x55, struct.pack("<II", mx, bufp))
        d.check("1076:0A71", [0, fi], "file_load %s max %X%s" % (name.decode(), mx, "" if bufp else " neu"), 0)
    d.check("1076:0C0E", [0, fi, 0x1234, 0], "fileinfo_alloc", 0)
    # path_make: argv[0] = program directory (DS:006D), as left behind by the system start
    ds = e.seg(0x1DD7)
    argv = e.alloc(64)
    cstr(e, argv, 16, b"C:\\BIFI2\\")
    e.write(argv, 0, struct.pack("<HH", 16, argv))
    e.write(ds, 0x6D, struct.pack("<HH", 0, argv))
    out = e.alloc(0x100)
    for name in (b"RESOURCE\\PSMDRV.DAT", b"*PSMCFG4.DAT", b"", b"*"):
        cstr(e, s, 0, name)
        for n in (0x4F, 5, 12):
            d.check("1076:0C74", [0, s, 0, out, n], "path_make %s %d" % (name.decode(), n), 0)
    # memgroup_size on a table {n offsets, 0, sizes}
    tab = e.alloc(0x40)
    e.write(tab, 0, struct.pack("<8I", 0x10, 0x20, 0x30, 0, 111, 222, 333, 0))
    for i in range(4):
        d.check("1076:1651", [0, tab, i], "memgroup_size %d" % i, FULL)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
