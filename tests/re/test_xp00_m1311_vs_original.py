#!/usr/bin/env python3
"""Differenztest XP00 1311 (Intro-Hilfen) und 1248:09CD: intro_poll_abort 0002, fade_step 001E,
fade 0056, fade_dir 00DD, wait 010B, play_frames 0134 (INTROS-Eintrag 8), show_still 0243,
show_entry 02C1 – mit den echten Daten aus INTROS.DAT (im Emulator vorab über das Original
geladen: FGROUP 1076:1136/1496, CMBMOU-Palette wie im Systemstart). Ganzer Speicher samt DAC.
Der Watchdog-Stub zählt DS:13E4 hoch; ein Abbruch wird über DS:141C (ODER-Sammler) vorgegeben."""
import random
import struct
import sys

from xp00diff import Xp00Diff

FULL = 0xFFFFFFFF


def main():
    d = Xp00Diff()
    e = d.emu
    ds = e.dgroup
    rng = random.Random(13)

    def orig(a, args):
        seg, off = (int(x, 16) for x in a.split(":"))
        return e.call_far(e.seg(seg), off, args)

    d.heap.init(0x6800, dos_block=False)
    name = e.alloc(0x20)
    e.write(name, 0, b"RESOURCE\\INTROS.DAT\0")
    fg = e.alloc(0x60 + 9 * 12 + 16)
    orig("1076:1136", [0, name, 0, fg])

    def load(idxs):
        """Entries into a fresh heap; the harness gives every sequence a fresh DOS, so the FGROUP
        handle is set to −1 (fgroup_load reopens the file)."""
        d.heap.init(0x6800, dos_block=False)
        r = {}
        for i in idxs:
            e.write(fg, 0, b"\xff\xff")
            r[i] = orig("1076:1496", [0, fg, i, 0, 0, 0, 0])
        e.write(fg, 0, b"\xff\xff")
        return r

    ents = load([1, 5])
    # back buffer as in the system start (header 320 x 200, pointer to +8)
    back = e.alloc(0xFFDC + 16)
    e.write(back, 0, struct.pack("<HHHH", 320, 200, 8, back))
    e.write(ds, 0x1412, struct.pack("<HH", 0, back))
    d.check("1888:0B90", [], "input_init (ohne Maus)")  # input_get_event needs the hooks
    pal4 = ents[5]  # title palette {start, count, rgb}

    def abort(mask, val):
        e.write(ds, 0x141A, struct.pack("<HH", mask, val))

    def scramble():
        e.write(0xA000, 0, bytes(rng.randrange(256) for _ in range(64000)))
        e.write(ds, 0x10D6, bytes(rng.randrange(64) for _ in range(0x300)))

    abort(0, 0)
    d.check("1311:0002", [], "poll ohne Maske")
    abort(0xFFFF, 0x0005)
    d.check("1311:0002", [], "poll gesammelt")
    for lv in (0, 0x40, 0x100, 0x180):
        scramble()
        buf = e.alloc(0x300)
        d.check("1311:001E", [pal4[0] + 2, pal4[1], 0, buf, 32, lv], "fade_step %X" % lv, 0)
    for step, frm, to, ab in ((4, 0, 0x100, 0), (-8, 0x100, 0, 0), (3, 0x10, 0x20, 0), (-1, 5, 10, 0),
                              (0, 0, 0x100, 0), (4, 0, 0x100, 1)):
        scramble()
        abort(0xFFFF, ab)
        d.check("1311:0056", [pal4[0] + 2, pal4[1], 32, step & 0xFFFF, frm & 0xFFFF, to & 0xFFFF],
                "fade %d %X..%X%s" % (step, frm, to, " Abbruch" if ab else ""), 0)
    for step in (2, -2, 0, 0x7F):
        scramble()
        abort(0, 0)
        d.check("1311:00DD", [pal4[0] + 2, pal4[1], 32, step & 0xFFFF], "fade_dir %d" % step, 0)
    for t, ab in ((0, 0), (10, 0), (150, 0), (150, 1)):
        abort(0xFFFF, ab)
        d.check("1311:010B", [t], "wait %d%s" % (t, " Abbruch" if ab else ""), 0)
    for k in range(2):  # play_frames relocates the table in place: entry loaded anew each time
        scramble()
        abort(0xFFFF, k)  # no abort check: the result is the same with an abort pending
        ax, dx = load([8])[8]
        d.check("1311:0134", [ax, dx], "play_frames %d" % k, 0)
    ents = load(range(8))
    for img, pal, w, st, ab in ((4, 5, 20, 4, 0), (0, 1, 5, 8, 0), (2, 3, 150, 4, 1), (6, 7, 0, 0x40, 0)):
        scramble()
        abort(0xFFFF, ab)
        d.check("1311:0243", [ents[img][0], ents[img][1], ents[pal][0], ents[pal][1], w, st],
                "show_still %d%s" % (img, " Abbruch" if ab else ""), 0)
    for i, w, st, ab in ((0, 10, 4, 0), (2, 10, 4, 0), (4, 3, 8, 0), (0, 10, 4, 1)):
        scramble()
        abort(0xFFFF if ab else 0, ab)
        load([])
        d.check("1311:02C1", [0, fg, i, w, st], "show_entry %d%s" % (i, " Abbruch" if ab else ""), 0)
    d.check("1248:09CD", [], "input_restart", 0)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
