#!/usr/bin/env python3
"""Differenztest XP00 1311 (Intro-Hilfen) und 1248:09CD: intro_poll_abort 0002, fade_step 001E,
fade 0056, fade_dir 00DD, wait 010B, play_frames 0134 (INTROS-Eintrag 8), show_still 0243,
show_entry 02C1, main_menu 0342 (Ereignisskript: Zeiger über die Einträge, Klicks; Schrift und
Sprite-Ziel aus CMBMOU.DAT wie im Systemstart), intro_sequence 059D (ohne und mit P2L), jukebox
0789 und jukebox_run 0BB5 (je Fall eigener Prüfstand) – mit den echten Daten aus INTROS.DAT (im
Emulator vorab über das Original geladen: FGROUP 1076:1136/1496, CMBMOU-Palette wie im Systemstart). Ganzer Speicher samt DAC.
Der Watchdog-Stub zählt DS:13E4 hoch; ein Abbruch wird über DS:141C (ODER-Sammler) vorgegeben."""
import random
import struct
import sys

from xp00diff import Xp00Diff
from xp01diff import SCRATCH, EVENT_INDEX, EVENT_SCRIPT, MOUSE_HW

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
    menu(d, rng)
    sys.exit(d.report())


def setup(d):
    """Font/sprite target as in the system start (1076:0002 step 10), cursor table, mouse
    present, input_init, cursor_hide, keymap."""
    e = d.emu
    ds = e.dgroup

    def orig(a, args):
        seg, off = (int(x, 16) for x in a.split(":"))
        return e.call_far(e.seg(seg), off, args)

    fi = e.alloc(0x60)
    e.write(fi, 0, b"RESOURCE\\CMBMOU.DAT\0")
    e.write(fi, 0x55, struct.pack("<II", 0, 0))
    orig("1076:0A71", [0, fi])
    coff, cseg = struct.unpack("<HH", e.read(fi, 0x59, 4))
    orig("11E8:0143", [coff, cseg])
    fax, fdx = orig("14EB:108A", [])
    tax, tdx = orig("14EB:0E1C", [])
    font_off, font_seg = struct.unpack("<HH", e.read(cseg, coff + 0x3C, 4))
    w6, w8 = struct.unpack("<HH", e.read(font_seg, font_off + 6, 4))
    e.write(fdx, fax, struct.pack("<HHBBHH", w6, w8, 0x7E, 0xFF, font_off, font_seg))
    e.write(ds, 0x10CE, struct.pack("<HHHH", fax, fdx, tax, tdx))
    e.write(ds, 0x10CA, struct.pack("<HH", coff, cseg))
    e.write(tdx, tax, struct.pack("<8H", 0, 0, 320, 200, 320, 200, 0, 0xA000))
    # cursor table as in the system start (1076:0002, step 11; port Xp00::sys_start)
    e.write(ds, 0x10C0, struct.pack("<HH", coff + 4, cseg))
    e.write(ds, 0x10C6, struct.pack("<HH", coff + 2, cseg))
    lst = [struct.unpack("<HH", e.read(cseg, coff + 4 + 4 * i, 4)) for i in range(0x0E)]
    dims = [struct.unpack("<hh", e.read(sg, of, 4)) for of, sg in lst]
    best = 0
    for wd, ht in dims:
        p = (wd * ht + 0x8000) % 0x10000 - 0x8000
        best = max(best, p)
    size = best + 8
    cbuf = e.alloc(2 * size)
    e.write(cbuf, 0, bytes(2 * size))
    e.write(ds, 0x0244, struct.pack("<HHHH", 0, cbuf, size, cbuf))
    e.write(ds, 0x10BE, struct.pack("<H", size - 8))
    lp = struct.pack("<HH", coff + 4, cseg)

    def hot(i):
        wd, ht = dims[i]
        return struct.pack("<hh", -(wd >> 1), -(ht >> 1))

    for o, rest in ((0x00BE, struct.pack("<hh", 0, 0)), (0x00DE, hot(1)), (0x00FE, struct.pack("<hh", -5, -1)),
                    (0x011E, struct.pack("<hh", -6, -6)), (0x013E, hot(5)), (0x015E, hot(6)), (0x01FE, hot(2))):
        e.write(ds, o, lp + rest)
    e.write(ds, 0x01BE, e.read(ds, 0x00BE, 0x20))
    e.write(ds, 0x023E, struct.pack("<HH", 0x00DE, ds))
    e.write(ds, 0x01B6, struct.pack("<HH", *lst[0]))
    e.write(0, 0xCC, struct.pack("<HH", 0x1234, 0xC000))  # mouse driver present
    e.write(SCRATCH, MOUSE_HW, struct.pack("<HhhH", 1, 0, 0, 0))
    d.check_seq([("1888:0B90", [], 0xFFFF), ("1888:0A12", [], 0xFFFF), ("1888:00F0", [], 0),
                 ("2819:055F", [0xB2, ds], 0)], "input_init, cursor_hide, keymap (mit Maus)")


def fresh(d):
    """Own test bench for one long case (intro, jukebox): chained, later cases did not return in
    the original or the emulation failed after restoring memory; each case alone runs."""
    n = Xp00Diff()
    n.heap.init(0x6800, dos_block=False)
    setup(n)
    return n


def merge(d, n):
    d.cases += n.cases
    d.failures += n.failures
    d.unfinished += n.unfinished


def menu(d, rng):
    """main_menu: each case pointer moves over the entries, then a click on one of them; then
    intro_sequence, jukebox and jukebox_run, each case on its own test bench."""
    e = d.emu
    ds = e.dgroup
    setup(d)
    ys = [0x9A + 0x0F * i for i in range(3)]
    for k in range(12):
        ev = []
        for _ in range(rng.randrange(0, 5)):  # hover (also outside the entries)
            y = rng.choice(ys + [0x40, 0x9A - 4]) + rng.randrange(0, 8)
            ev.append((rng.randrange(2, 10), rng.randrange(0x60, 0xE0), y, 0x8000 | 0x2000))
        target = rng.randrange(3)
        ev.append((rng.randrange(2, 10), 0xA0 + rng.randrange(-20, 20), ys[target] + 2, 0x8000 | 0x2000))
        ev.append((rng.randrange(2, 5), 0, 0, 0x4000 | 0x2000 | 1))
        ev.append((rng.randrange(1, 5), 0, 0, 0x4000 | 0x2000))
        if target == 1:  # without a saved game the second entry is inactive: then the third
            ev.append((rng.randrange(2, 10), 0xA0, ys[2] + 2, 0x8000 | 0x2000))
            ev.append((rng.randrange(2, 5), 0, 0, 0x4000 | 0x2000 | 1))
            ev.append((rng.randrange(1, 5), 0, 0, 0x4000 | 0x2000))
        data = b"".join(struct.pack("<HhhH", *x) for x in ev[:16]).ljust(128, b"\0")
        e.write(SCRATCH, EVENT_SCRIPT, data)
        e.write(SCRATCH, EVENT_INDEX, struct.pack("<H", 0))
        e.write(SCRATCH, MOUSE_HW + 6, struct.pack("<H", 0))
        save = rng.choice([0, 1])
        e.write(ds, 0x10BC, bytes([save]))
        e.write(0xA000, 0, bytes(rng.randrange(256) for _ in range(64000)))
        # DS:0284…0289 (XP01 049A…, last zone hit) and DS:10AC…10AF (event: zone hit) point to
        # the menu zones, which lie on the stack in the original (bp−3Eh, 9000:EFAC) and in
        # scratch memory in the port (D000:0D00); seen in the deviation reports: the same zone
        # (offsets AC/BE/D0 ↔ 00/12/24).
        d.skip_extra = [(ds * 16 + 0x0284, ds * 16 + 0x028A), (ds * 16 + 0x10AC, ds * 16 + 0x10B0)]
        r = d.check("1311:0342", [], "main_menu %d (Spielstand %d, Ziel %d)" % (k, save, target + 1))
        d.skip_extra = []
    # intro_sequence: back buffer as in the system start; in odd cases an early click aborts
    # the logos, then four clicks on menu entries 1/3 at long intervals (events during the
    # fades are consumed by intro_poll_abort), so that the menu always ends
    for k in range(4):
        n = fresh(d)
        e, ds = n.emu, n.emu.dgroup
        back = e.alloc(0xFFDC + 16)
        e.write(back, 0, struct.pack("<HHHH", 320, 200, 8, back))
        e.write(ds, 0x1412, struct.pack("<HH", 0, back))
        ev = []
        for j in range(5 if k & 1 else 4):
            y = ys[rng.choice([0, 2])] + 2
            dly = rng.randrange(5, 60) if (k & 1 and j == 0) else rng.randrange(200, 700)
            ev.append((dly, 0xA0, y, 0x8000 | 0x2000))
            ev.append((rng.randrange(2, 5), 0, 0, 0x4000 | 0x2000 | 1))
            ev.append((rng.randrange(1, 5), 0, 0, 0x4000 | 0x2000))
        data = b"".join(struct.pack("<HhhH", *x) for x in ev[:16]).ljust(128, b"\0")
        e.write(SCRATCH, EVENT_SCRIPT, data)
        e.write(SCRATCH, EVENT_INDEX, struct.pack("<H", 0))
        e.write(SCRATCH, MOUSE_HW + 6, struct.pack("<H", 0))
        e.write(ds, 0x10BC, bytes([rng.choice([0, 1])]))
        calls = [("147F:0004", [k & 1, 0], 0)] if k & 1 else []
        calls += [("1311:059D", [], 0xFFFF)]
        if k & 1:
            calls += [("147F:0114", [], 0)]
        # additionally DS:109A…10AB (event record): after main_menu returns, DS:0284 still points
        # to its zones on the stack (bp−3Eh), which the palette buffer bp−300h of the following
        # intro_fade and its frame data (saved bp, return address, arguments) overwrite in the
        # original; input_get_event in intro_poll_abort reads that zone (type, relative
        # position). The port has no real stack (docs/modules/xp00.md, "Abweichungen").
        n.skip_extra = [(ds * 16 + 0x0284, ds * 16 + 0x028A), (ds * 16 + 0x109A, ds * 16 + 0x10B0)]
        n.max_insns = 3_000_000_000
        n.check_seq(calls, "intro_sequence %d%s" % (k, " mit P2L" if k & 1 else ""))
        merge(d, n)
    # jukebox / jukebox_run: P2L open (147F:0004), hovers and clicks on songs (also the one that
    # is playing), finally a click on the last entry ("back")
    yj = [0x1C + 0x0C * i + (0x0C if i == 12 else 0) for i in range(13)]

    def click(ev, i, dly):
        ev.append((dly, 0xA0 + rng.randrange(-8, 8), yj[i] + 2, 0x8000 | 0x2000))
        ev.append((rng.randrange(2, 5), 0, 0, 0x4000 | 0x2000 | 1))
        ev.append((rng.randrange(1, 5), 0, 0, 0x4000 | 0x2000))

    for k in range(6):
        ev = []
        n = fresh(d)
        e, ds = n.emu, n.emu.dgroup
        for _ in range(rng.randrange(0, 3)):
            ev.append((rng.randrange(2, 10), rng.randrange(0x40, 0x100), rng.randrange(0, 200), 0x8000 | 0x2000))
        songs = [rng.randrange(12) for _ in range(rng.randrange(0, 4))]
        if len(songs) >= 2 and k & 1:
            songs[1] = songs[0]  # the song that is already playing
        for i in songs:
            click(ev, i, rng.randrange(2, 30))
        click(ev, 12, rng.randrange(2, 30))
        if k >= 4:  # jukebox_run fades in first (34h steps, each polls one event): start later
            ev[0] = (ev[0][0] + 400,) + ev[0][1:]
        data = b"".join(struct.pack("<HhhH", *x) for x in ev[:16]).ljust(128, b"\0")
        e.write(SCRATCH, EVENT_SCRIPT, data)
        e.write(SCRATCH, EVENT_INDEX, struct.pack("<H", 0))
        e.write(SCRATCH, MOUSE_HW + 6, struct.pack("<H", 0))
        fn = "1311:0BB5" if k >= 4 else "1311:0789"
        args = [] if k >= 4 else [0, 0, 0, 0]
        if k < 4:
            e.write(0xA000, 0, bytes(rng.randrange(256) for _ in range(64000)))
        n.skip_extra = [(ds * 16 + 0x0284, ds * 16 + 0x028A), (ds * 16 + 0x10AC, ds * 16 + 0x10B0)]
        n.max_insns = 3_000_000_000
        n.check_seq([("147F:0004", [1, 0], 0), (fn, args, 0), ("147F:0114", [], 0)],
                    "%s %d (Lieder %s)" % ("jukebox_run" if k >= 4 else "jukebox", k, songs))
        merge(d, n)


if __name__ == "__main__":
    main()
