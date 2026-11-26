#!/usr/bin/env python3
"""Differenztest XP00 1076 (Dateien, Anfordern mit Abbruch) und die Teile aus engine::Program,
die sie benutzen (11E8:006F file_read_huge, 1A97 rib_unpack, 1CEC/1D03 DOS-Hüllen):
file_load_into 0CE5 (auch Fehlerfälle → fatal_exit 080C), unpack_in_memory 094D, xalloc 0ECF,
res_load_from_group 1029 (PSMDRV.DAT wie im Systemstart), memgroup_size 1651; Systemstart-Teile:
cmdline_option 0DF9 (mit str_upper 1D22:021C), version_check 107E, dos_handlers_install
1CB1:026E (nur Speicherteil: Interruptvektoren und gesicherte Vektoren CS:00F0…00FF ausgenommen)."""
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
    # pal_set / pal_load (DAC through ports 3C8h/3C9h, shadow palette DS:10D6)
    pal = e.alloc(0x320)
    e.write(pal, 2, bytes((i * 7) & 0x3F for i in range(0x300)))
    for start, count in ((0, 0), (0, 16), (0x80, 0x80), (0xF0, 0x10), (0x10, 1)):
        e.write(pal, 0, bytes([start, count]))
        d.check("1076:08CC", [0, pal], "pal_load %X %X" % (start, count), 0)
    d.check("1076:088F", [2, pal, 5, 20], "pal_set", 0)
    # FGROUP 1136/1496/161E on INTROS.DAT (9 entries; index 9 = n passes the check, as XP01)
    fg = e.alloc(0x60 + 9 * 12 + 16)
    cstr(e, s, 0, b"RESOURCE\\INTROS.DAT")
    for idxs in ([0, 1], [8], [4, 5, 2, 3], [6, 7], [9]):
        d.heap.init(0x6800, dos_block=False)  # fresh, growing heap (loads are never freed here)
        calls = [("1076:1136", [0, s, 0, fg], FULL)]
        calls += [("1076:1496", [0, fg, i, 0, 0, 0, 0], FULL) for i in idxs]
        calls += [("1076:161E", [0, fg], 0)]
        d.check_seq(calls, "INTROS %s" % idxs)
    d.heap.init(0x6800, dos_block=False)
    d.check_seq([("1076:1136", [0, s, 0, 0, 0], FULL), ("1076:1496", [0, fg, 10, 0, 0, 0, 0], FULL)], "INTROS neu, Index 10")
    d.heap.init(0x6800, dos_block=False)
    d.check_seq([("1076:1136", [0, s, 0, fg], FULL), ("1076:1496", [0, fg, 1, 0, big, 0x62, 0], FULL),
                 ("1076:1496", [0, fg, 1, 0, big, 0x10, 0], FULL)], "INTROS Puffer, zu klein")
    for name in (b"RESOURCE\\FEHLT.DAT", b"RESOURCE\\PRGVER.DAT", b"RESOURCE\\PSMDRV.DAT"):
        cstr(e, s, 0, name)
        d.check("1076:1136", [0, s, 0, fg], "fgroup_open %s" % name.decode(), FULL)
    # xp00_load_cfg 105C:00E4: *SAVEGAME.CFG written in the same sequence (create/write/close
    # 1CEC), speed word +12h 0…5, too short; without the file first
    d.check("105C:00E4", [], "load_cfg ohne Datei", 0)
    cfg = e.alloc(0x40)
    cstr(e, s, 0, b"*SAVEGAME.CFG")  # the same path as load_cfg builds it (path_make 0C74)
    for speed, size in ((0, 0x1D), (1, 0x1D), (2, 0x1D), (3, 0x1D), (4, 0x1D), (5, 0x1D), (0xFFFF, 0x14),
                        (0, 0x13), (2, 0x14)):
        e.write(cfg, 0x100, bytes(range(0x12)) + struct.pack("<H", speed) + bytes(9))
        e.write(ds, 0x264, struct.pack("<HH", 0x1234, 0x5678))
        d.check_seq([("1076:0C74", [0, s, 0, cfg, 0x50], 0), ("1CEC:0038", [0, cfg, 0], 0xFFFF), ("1CEC:00BC", [5, 0x100, cfg, size], 0xFFFF),
                     ("1CEC:006F", [5], 0xFFFF), ("105C:00E4", [], 0)],
                    "load_cfg Tempo %d Länge %X" % (speed, size))
    # dos_remove 1D03:0150 (xp00_main, "new game" deletes *SAVEGAME.SAV): a file written in the
    # same sequence (removed, then again: not found), a missing one, a game file (read only)
    cstr(e, s, 0, b"*SAVEGAME.SAV")
    d.check_seq([("1076:0C74", [0, s, 0, cfg, 0x50], 0), ("1CEC:0038", [0, cfg, 0], 0xFFFF),
                 ("1CEC:00BC", [5, 0x100, cfg, 4], 0xFFFF), ("1CEC:006F", [5], 0xFFFF),
                 ("1D03:0150", [0, cfg], 0xFFFF), ("1D03:0150", [0, cfg], 0xFFFF)], "dos_remove geschrieben, zweimal")
    for name in (b"FEHLT.SAV", b"RESOURCE\\INTROS.DAT"):
        cstr(e, s, 0, name)
        d.check("1D03:0150", [0, s], "dos_remove %s" % name.decode(), 0xFFFF)
    # cursor_style: styles 0…5 (1…4 copy a shape over DS:01BE with 1888:0AF0)
    d.check("1888:0B90", [], "input_init (ohne Maus)")  # near hooks DS:028A/028C as in the start
    for n in (1, 2, 3, 4, 0, 5, 0xFFFF, 2):
        d.check("1076:05FE", [n], "cursor_style %d" % n)
    # str_upper, cmdline_option: argc DS:006B, argv DS:006D
    for t in (b"abc", b"Hello World 123", b"\xe4\xf6\xfc\x81\x84\x94", b""):
        cstr(e, s, 0x100, t)
        d.check("1D22:021C", [0x100, s], "str_upper %r" % t, FULL)
    args = [b"", b"/v", b"-Sound", b"/version", b"intro"]
    tab = e.alloc(0x100)
    off = 0x40
    for i, a in enumerate(args):
        cstr(e, tab, off, a)
        e.write(tab, i * 4, struct.pack("<HH", off, tab))
        off += len(a) + 1
    for argc in (1, 2, 5):
        e.write(ds, 0x6B, struct.pack("<HHH", argc, 0, tab))
        for name, mode in ((b"/V", 1), (b"/VERSION", 1), (b"/VERSION", 0), (b"/v", 0), (b"-S", 3), (b"-S", 2), (b"INTRO", 1),
                           (b"X", 1), (b"", 2)):
            cstr(e, s, 0x180, name)
            d.check("1076:0DF9", [0x180, s, mode], "cmdline_option %r %d argc %d" % (name, mode, argc), FULL)
    # version_check: without the option it returns, with it it shows the file and ends (080C)
    for argc in (1, 2, 5):
        e.write(ds, 0x6B, struct.pack("<HHH", argc, 0, tab))
        d.check("1076:107E", [], "version_check argc %d" % argc, 0)
    # dos_handlers_install: first call, again (flag 1), flag 2, small/odd table sizes
    cs = e.seg(0x1CB1)
    # CS:011A = SS at the call: in the harness the emulator stack (9000h), in the port the SS of the
    # Turbo C start-up (174Ah), which is what the game has there
    d.skip_extra = [(0, 0x400), (cs * 16 + 0xF0, cs * 16 + 0x100), (cs * 16 + 0x11A, cs * 16 + 0x11C)]
    for flags, size in ((0, 0x400), (1, 0x400), (2, 0x400), (0, 0x1F), (0, 0x2F), (0, 0xFFFF), (0, 0x20)):
        e.write(cs, 0x112, struct.pack("<H", flags))
        d.check("1CB1:026E", [size], "dos_handlers_install flags %d size %X" % (flags, size))
    d.skip_extra = []
    sys.exit(d.report())


if __name__ == "__main__":
    main()
