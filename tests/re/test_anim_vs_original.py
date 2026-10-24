#!/usr/bin/env python3
"""Differenztest XP01 13F7 (Sprite-Animation, ANIS-Interpreter mit allen Opcodes, Teil-Sprites)
mit echten Raumdaten: Raum laden (12D5:010A), dann viele sprites_update-Schritte mit
zufälligen dt, dazwischen sprite_play_seq/_any, sprite_set_frame, room_redraw. Ganzer Speicher
(inkl. RNG 303D:0002) wird verglichen.
Aufruf: test_anim_vs_original.py [RÄUME…] (Standard: alle)"""
import random
import struct
import sys

from xp01diff import Xp01Diff
from test_m1060_opts_vs_original import set_args
from test_room_load_vs_original import HEAP_END, room_types


def sprites(e, ds):
    """All layer sprites and objects of the loaded room: (far ptr, mode)."""
    def ptr(seg, off):
        o, s = struct.unpack("<HH", e.read(seg, off, 4))
        return s, o
    rs, ro = ptr(ds, 0x2CFC)
    n, = struct.unpack("<H", e.read(rs, ro + 0xC, 2))
    ls, lo = ptr(rs, ro + 0x18)
    out = []
    for i in range(n):
        base = lo + i * 0x14
        cnt, = struct.unpack("<H", e.read(ls, base + 2, 2))
        ss, so = ptr(ls, base + 0xC)
        for k in range(cnt):
            out.append((ss, so + k * 0x20, e.read(ss, so + k * 0x20 + 0x12, 1)[0]))
        os_, oo = ptr(ls, base + 0x10)
        guard = 0
        while (os_ or oo) and guard < 200:
            out.append((os_, oo, e.read(os_, oo + 0x12, 1)[0]))
            os_, oo = ptr(os_, oo + 0x20)
            guard += 1
    return out


def main():
    rng = random.Random(7)
    d = Xp01Diff()
    e = d.emu
    e.next_free = HEAP_END
    ds = e.seg(0x350A)
    area = e.alloc(0x400)
    set_args(e, ds, area, [])
    e.write(ds, 0x02AC, struct.pack("<H", 1))
    e.write(ds, 0x02B0, struct.pack("<H", 1))
    snap = e.snapshot()
    types = room_types(e)
    rooms = [int(a) for a in sys.argv[1:]] or [r for r in range(1, 91) if types[r] != 4 or r in (40, 55, 90)]
    for r in rooms:
        e.restore(snap)
        d.heap.init(0x3060, HEAP_END)
        e.write(e.seg(0x303D), 2, struct.pack("<I", rng.getrandbits(32)))
        d.check_seq([("1060:02CF", [], 0), ("POKE:0000", [ds, 0x200E, 0], 0), ("POKE:0000", [ds, 0x200C, r], 0),
                     ("19B6:0004", [], 0),
                     ("2C3C:1FC4", [], 0), ("16E3:01E1", [], 0)], "Raum %d laden" % r)
        sp = sprites(e, ds)
        def seqs(s):  # valid sequences of the bound ANIS object (others recurse endlessly)
            o, g = struct.unpack("<HH", e.read(s[0], s[1] + 0x18, 4))
            n = e.read(g, o + 4, 1)[0]
            return [i for i in range(n) if struct.unpack("<H", e.read(g, o + 0x78 + 2 * i, 2))[0]]
        anis = [(s, seqs(s)) for s in sp if s[2] in (7, 8, 9)]
        anis = [a for a in anis if a[1]]
        for k in range(25):
            calls = []
            for _ in range(rng.randrange(2, 9)):
                op = rng.random()
                if op < 0.6 or not sp:
                    calls.append(("13F7:02D0", [rng.choice([0, 1, 2, 3, 5, 8, 12, 20, 40, 120])], 0))
                elif op < 0.75 and anis:
                    s, q = rng.choice(anis)
                    calls.append(("13F7:1CF9", [s[1], s[0], rng.choice(q)], 0))
                elif op < 0.8 and anis:
                    s, q = rng.choice(anis)
                    calls.append(("13F7:1DAE", [s[1], s[0], rng.choice(q)], 0xFFFF))
                elif op < 0.83:
                    s = rng.choice(sp)  # mode 0: ani_find_for_sprite binds it (mode 0Ah)
                    calls.append(("13F7:1DAE", [s[1], s[0], rng.randrange(0, 4)], 0xFFFF))
                elif op < 0.85:
                    s = rng.choice(sp)
                    calls.append(("1F48:01A1", [s[1], s[0]], 0))
                elif op < 0.88:
                    s = rng.choice(sp)
                    calls.append(("13F7:03A0", [s[1], s[0], rng.choice([-1, 0, 1, 2, 3])], 0))
                elif op < 0.92:
                    s = rng.choice(sp)
                    calls.append(("13F7:0001", [s[1], s[0]], 0))
                else:
                    calls.append(("16E3:01E1", [], 0))
                    calls.append(("2C3C:1FA4", [], 0))
            d.check_seq(calls, "Raum %d Schritt %d" % (r, k))
    sys.exit(d.report())


if __name__ == "__main__":
    main()
