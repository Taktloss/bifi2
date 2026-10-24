#!/usr/bin/env python3
"""Differenztest XP01 1104 (Pfade, Dateien laden, FGROUP, Speichergruppen, Entpacken) und
3044 (Zeichenketten) mit den Originaldateien (BIFI.PAK im Port, installiertes Spiel im Emulator)."""
import random
import struct
import sys

from xp01diff import Xp01Diff

FULL = 0xFFFFFFFF


def cstr(e, seg, off, s):
    e.write(seg, off, s + b"\0")


def main():
    rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 4)
    d = Xp01Diff()
    e = d.emu
    ds = e.seg(0x350A)
    # argv[0] = program directory, as left behind by sys_init
    argv = e.alloc(64)
    cstr(e, argv, 16, b"C:\\BIFI2\\")
    e.write(argv, 0, struct.pack("<HH", 16, argv))
    e.write(ds, 0x61, struct.pack("<HH", 0, argv))
    s = e.alloc(0x200)
    out = e.alloc(0x100)
    # strings
    for t in (b"", b"A", b"RESOURCE\\BFROOM.DAT", b"\\\\x\\", b"ABCABC"):
        cstr(e, s, 0, t)
        for c in (ord("\\"), ord("A"), ord("Z")):
            d.check("3044:0032", [0, s, c], t.decode(), FULL)
            d.check("3044:0062", [0, s, c], t.decode(), FULL)
        d.check("3044:0296", [0, s], t.decode())
        for n in (0, 1, 5, 200):
            d.check("3044:00BA", [0, s, 0, out, n], t.decode(), 0)
        d.check("3044:00E8", [0, s, 0, out], t.decode(), 0)
    tab = e.alloc(0x40)
    for k in range(6):
        e.write(tab, 0, b"".join(struct.pack("<I", rng.choice([0, 0x10000, 5, 0x10005])) for _ in range(12)) + bytes(8))
        d.check("3044:000C", [0, tab])
    # path_make
    for name in (b"RESOURCE\\BFROOM.DAT", b"*C:\\X.DAT", b"", b"*"):
        cstr(e, s, 0, name)
        for n in (0x4F, 5, 12):
            d.check("1104:0CE7", [0, s, 0, out, n], name.decode(), 0)
    # whole files
    buf = e.alloc(0x9800)
    cstr(e, s, 0, b"RESOURCE\\PRGVER.DAT")
    d.check("1104:0D58", [0, s, 0, buf, 0x8000, 0], "PRGVER", FULL)
    cstr(e, s, 0, b"RESOURCE\\CMBMOU.DAT")
    d.check("1104:0D58", [0, s, 0, buf, 0x8000, 0], "CMBMOU", FULL)
    # unpack the loaded CMBMOU (RIB) into new memory and into a given buffer
    d.check("1104:09C0", [0, buf, 2967, 0, 0, 0, 0, 0], "RIB->neu", FULL)
    big = e.alloc(0x18000)
    d.check("1104:09C0", [0, buf, 2967, 0, 0, big, 0x8000, 0], "RIB->Puffer", FULL)
    e.write(buf, 0x9000, bytes(range(256)) * 4)  # raw (not RIB) data
    d.check("1104:09C0", [0x9000, buf, 1000, 0, 0, big, 0x8000, 0], "roh", FULL)
    # FGROUP: open BFROOM.DAT into a given structure, load entries, close
    fg = e.alloc(0x60 + 91 * 12 + 16)
    cstr(e, s, 0, b"RESOURCE\\BFROOM.DAT")
    for idxs in ([1, 4], [0, 37, 90], [5], [2, 3]):
        d.heap.init(0x3060, 0x6800)  # fresh heap for each group (loads are never freed here)
        calls = [("1104:11A9", [0, s, 0, fg], FULL)]
        calls += [("1104:1556", [0, fg, i, 0, 0, 0, 0], FULL) for i in idxs]
        calls += [("1104:16FC", [0, fg], 0)]
        d.check_seq(calls, "BFROOM %s" % idxs)
    # memory group of room 4: relocate, sizes, unpack part 5 (RDO)
    d.heap.init(0x3060, 0x6800)
    calls = [("1104:11A9", [0, s, 0, fg], FULL), ("1104:1556", [0, fg, 4, 0, big, 0x8000, 1], FULL),
             ("1104:16FC", [0, fg], 0)]
    d.check_seq(calls, "Raum 4 laden")
    d.check("1104:17A5", [0, big], "memgroup_reloc")
    for i in range(6):
        d.check("1104:172F", [0, big, i], "memgroup_size", FULL)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
