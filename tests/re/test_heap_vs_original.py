#!/usr/bin/env python3
"""Differenztest XP01 307D Speicherverwaltung (Original im Emulator mit DOS 48h/49h/4Ah wie
DOSBox-X, Port core/heap.cpp + core/dosmcb.cpp): zufällige Folgen von Anforderungen
(0750/0790/07D0), Freigaben (0720/0840, auch ungültige Zeiger) und mem_max_free (0870) bei
reichlich und knappem DOS-Speicher, dazu gezielt mehrere Regionen und deren Rückgabe
(Originalfehler 02D4/02E6).
Mit --xp00 gegen XP00 1D4F (gleicher Code, andere DGROUP-Offsets; ohne mem_alloc_fill und
mem_max_free: statt 0790 wird 0750 angefordert, max_free entfällt)."""
import random
import struct
import sys

from xp01diff import Xp01Diff, DosMcb

# Einsprünge je Programm (XP00: docs/modules/xp00.md, Speicherverwaltung 1D4F)
ADDR01 = dict(seg=0x307D, init="307D:0081", alloc="307D:0750", fill="307D:0790", huge="307D:07D0",
              free="307D:0720", free2="307D:0840", max="307D:0870")
ADDR00 = dict(seg=0x1D4F, init="1D4F:0081", alloc="1D4F:0750", fill="1D4F:0750", huge="1D4F:0790",
              free="1D4F:0720", free2="1D4F:0800", max=None)
A = dict(ADDR01)


def max_free(d, label):
    if A["max"]:
        d.check(A["max"], [], label, 0xFFFFFFFF)


SIZES = (0x10, 0x100, 0x7D0, 0x1000, 0x4000)  # repeated sizes: equal blocks in the free lists


def holes(d, sizes):
    """Fremde DOS-Blöcke mit Lücken dazwischen (zerstückelter DOS-Speicher): Regionen können
    nicht wachsen, es entstehen mehrere."""
    mcb = DosMcb(d.emu)
    segs = []
    for n in sizes:
        segs.append(mcb.alloc(n)[1])
        mcb.alloc(1)
    for sg in segs:
        mcb.free(sg)


def region_cycle(d):
    """Regionsliste (CS:000E, weiter über +4) zyklisch? Entsteht durch den Originalfehler 02D4
    (Rückgabe einer Region in der Listenmitte: vorige.+4 = vorige); danach läuft 051D (Region
    vergrößern) im Original endlos."""
    e = d.emu
    r = struct.unpack("<H", e.read(e.seg(A["seg"]), 0x0E, 2))[0]
    seen = set()
    while r:
        if r in seen:
            return True
        seen.add(r)
        r = struct.unpack("<H", e.read(r, 4, 2))[0]
    return False


CYCLES = [0]


def run(d, rng, end, steps, label, big=0x60000, setup=True, dos_block=True, gaps=(), init_call=0):
    d.heap.init(end, setup, dos_block)
    holes(d, gaps)
    live = []
    if not setup:  # set up by the original's code: heap_init or the first mem_alloc
        if init_call == 0:
            d.check(A["init"], [], "%s heap_init" % label, 0)
        else:
            r = d.check(A["alloc"], [0x20], "%s erste Anforderung" % label, 0xFFFFFFFF)
            if r and r[1]:
                live.append(r[1])
    for i in range(steps):
        if region_cycle(d):
            print("%s: Regionsliste zyklisch vor Schritt %d (Originalfehler 02D4), Folge beendet" % (label, i))
            CYCLES[0] += 1
            break
        before = d.unfinished
        step(d, rng, live, big, label, i)
        if d.unfinished != before:  # the original only hangs on a cyclic region list
            print("%s #%d: Original hängt ohne zyklische Regionsliste" % (label, i))
            d.failures += 1


def step(d, rng, live, big, label, i):
    if True:
        op = rng.random()
        if op < 0.45 or not live:
            kind = rng.random()
            if kind < 0.1:
                addr, args = A["alloc"], [rng.choice([0, 1, 0x20, rng.randrange(1, 0x10000)])]
            elif kind < 0.8:
                size = rng.choice([rng.randrange(1, 0x100), rng.randrange(1, 0x1000),
                                   rng.randrange(1, 0x10000), 0xFFDC, 0, rng.choice(SIZES),
                                   rng.choice(SIZES)])
                addr, args = A["fill"], [size]
            else:
                size = rng.choice([rng.randrange(1, 0x20000), rng.randrange(0x10000, big), 0,
                                   rng.choice([0xFFFEB, 0xFFFEA, 0x100000, 0x1000000])])
                addr, args = A["huge"], [size & 0xFFFF, size >> 16]
            r = d.check(addr, args, "%s #%d" % (label, i), 0xFFFFFFFF)
            if r and r[1] and (r[1] & 0xFFFF) == 0 and r[1] >> 16:
                live.append(r[1])
        elif op < 0.9:
            p = live.pop(rng.randrange(len(live)))
            if rng.random() < 0.05:
                p += 1  # offset ≠ 0
            elif rng.random() < 0.05:
                live.append(p)  # freed twice later
            addr = rng.choice([A["free"], A["free2"]])
            d.check(addr, [p & 0xFFFF, p >> 16], "%s #%d" % (label, i), 0xFFFF)
        else:
            max_free(d, "%s #%d" % (label, i))


def fragments(d, rng, end, label):
    """Viele Blöcke derselben Größenklasse mit Trennblöcken, gemischt freigegeben (Einfügen
    mitten in die Freiliste)."""
    d.heap.init(end)
    blocks = []
    for i in range(24):
        r = d.check(A["fill"], [rng.randrange(0x400, 0x7E0)], "%s Block %d" % (label, i), 0xFFFFFFFF)
        d.check(A["fill"], [0x10], "%s Trenner %d" % (label, i), 0xFFFFFFFF)
        if r and r[1]:
            blocks.append(r[1])
    rng.shuffle(blocks)
    for i, p in enumerate(blocks):
        d.check(A["free2"], [p & 0xFFFF, p >> 16], "%s frei %d" % (label, i), 0xFFFF)
    for i in range(10):
        d.check(A["fill"], [rng.choice([0x400, 0x500, 0x600, 0x7D0])], "%s neu %d" % (label, i), 0xFFFFFFFF)
    max_free(d, "%s max" % label)


def regions(d, end, order, label):
    """Mehrere Regionen (große Blöcke), dann Rückgabe in der gegebenen Reihenfolge."""
    d.heap.init(end)
    holes(d, (0x1000, 0x1000, 0x1000, 0x1000))
    ptrs = []
    for i in range(4):
        r = d.check(A["huge"], [0xF000, 0], "%s alloc %d" % (label, i), 0xFFFFFFFF)
        ptrs.append(r[1] if r else 0)
    for k in order:
        p = ptrs[k]
        d.check(A["free"], [p & 0xFFFF, p >> 16], "%s free %d" % (label, k), 0xFFFF)
    for i in range(3):
        if region_cycle(d):
            print("%s: Regionsliste zyklisch nach der Rückgabe (Originalfehler 02D4)" % label)
            CYCLES[0] += 1
            break
        d.check(A["fill"], [0x8000], "%s danach %d" % (label, i), 0xFFFFFFFF)
    max_free(d, "%s max" % label)


def main():
    if "--xp00" in sys.argv:
        from xp00diff import Xp00Diff
        A.update(ADDR00)
        d = Xp00Diff()
    else:
        d = Xp01Diff()
    e = d.emu
    snap = e.snapshot()
    rng = random.Random(307)
    for n, (end, steps, setup, block, gaps) in enumerate((
            (0x6800, 150, True, True, ()), (0x6800, 150, True, True, ()), (0x4200, 120, True, True, ()),
            (0x3800, 100, True, True, ()), (0x6800, 150, True, False, ()), (0x4200, 120, True, False, ()),
            (0x6800, 100, False, False, ()), (0x5000, 100, False, False, ()), (0x7780, 200, True, True, ()),
            (0x3400, 80, True, False, ()), (0x7780, 200, True, True, (0x800, 0x1000, 0x300, 0x2000)),
            (0x7780, 200, True, True, (0x180, 0x400, 0x900, 0x100, 0x1800)),
            (0x6000, 150, True, False, (0x200, 0x600, 0x1000)))):
        e.restore(snap)
        run(d, rng, end, steps, "Folge %d Ende %04X%s%s%s" % (
            n, end, "" if setup else " ohne Einrichten", " DOS-Block" if block else "",
            " Lücken" if gaps else ""), setup=setup, dos_block=block, gaps=gaps, init_call=n & 1)
    for n in range(3):
        e.restore(snap)
        fragments(d, rng, 0x7780, "Klasse %d" % n)
    for order in ((0, 1, 2, 3), (3, 2, 1, 0), (1, 2, 0, 3), (2, 0, 3, 1)):
        e.restore(snap)
        regions(d, 0x7780, order, "Regionen %s" % (order,))
    print("%d Folgen/Reihenfolgen mit zyklischer Regionsliste (Originalfehler 02D4) vorzeitig beendet" % CYCLES[0])
    sys.exit(d.report())


if __name__ == "__main__":
    main()
