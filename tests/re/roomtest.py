#!/usr/bin/env python3
"""Gemeinsamer Rahmen für die Raum-Differenztests (Muster test_room23/24): Raum laden wie im
room_setup-Test, Zeiger wie der Raumhandler setzen, dann je Fall zufällige Spiel- und
Raumvariablen, Inventar und eine Folge von Aktionshandlern, Dialogereignissen (über 19B6:186C)
und ANI-Ereignissen (über 19B6:1A75). Ganzer Speicher.

run(room, module, acts, ptrs=[(var, art, id)], bytevars={off: [werte]}, words={off: [werte]},
    items=[…], dlg_values=[…], ani_values=[…], extra=fn(rng, ds, calls, zeiger))
ptrs: art "sprite"/"object"/"show"; var None = Zeiger nur ermitteln (zeiger[(art, id)]), nicht setzen.
prepare: Aufrufe (adresse, [args, "DS" = Datensegment], maske) einmal nach dem Laden."""
import random
import struct
import sys

import xp01diff
from xp01diff import Xp01Diff
from test_m1060_opts_vs_original import set_args
from test_panel_vs_original import setup

HEAP_END = 0x7A00  # DOS memory for the original allocator 307D (arena, table block, regions)
xp01diff.NEAR |= {"19B6:0042"}
FIND = {"sprite": "16E3:047E", "object": "16E3:04EF", "show": "1F48:0784"}


def run(room, module, acts, ptrs=(), bytevars=None, words=None, items=(), dlg_values=(),
        ani_values=(100, 1, 0x10), extra=None, prepare=()):
    rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 31)
    count = int(sys.argv[2]) if len(sys.argv) > 2 else 300
    d = Xp01Diff()
    e = d.emu
    e.next_free = HEAP_END
    ds = e.seg(0x350A)
    area = e.alloc(0x400)
    set_args(e, ds, area, [])
    e.write(ds, 0x02AC, struct.pack("<H", 1))
    e.write(ds, 0x02B0, struct.pack("<H", 1))
    clip = e.alloc(16)
    d.heap.init(HEAP_END)
    setup(d, rng)
    e.write(e.seg(0x303D), 2, struct.pack("<I", rng.getrandbits(32)))
    ok = d.check_seq([("2819:0C80", [], 0xFFFF), ("1060:02CF", [], 0), ("173C:0007", [], 0),
                      ("1751:000D", [], 0), ("POKE:0000", [ds, 0x200E, 0], 0), ("POKE:0000", [ds, 0x200C, room], 0),
                      ("19B6:0004", [], 0), ("POKE:0000", [ds, 0x200E, room], 0), ("180C:0EAB", [1], 0),
                      ("POKE:0000", [ds, 0x19E4, 0]), ("POKE:0000", [ds, 0x19E6, clip]),
                      ("POKE:0000", [ds, 0x02C4, 0]), ("POKE:0000", [ds, 0x02C6, 0xA000]),
                      ("POKE:0000", [ds, 0x1ED8, 1]), ("19B6:0212", [room, 0xFFFF], 0)], "Raum %d laden" % room)
    if not (ok and ok[0]):
        sys.exit(d.report())
    got = {}
    pokes = []
    for var, kind, arg in ptrs:
        r = d.check_seq([(FIND[kind], [arg], 0xFFFFFFFF)], "%s %X" % (kind, arg))
        p = r[1][0] if r and r[0] else 0
        got[var if var is not None else (kind, arg)] = p
        if var is not None:
            pokes += [("POKE:0000", [ds, var, p & 0xFFFF]), ("POKE:0000", [ds, var + 2, p >> 16])]
    if pokes:
        d.check_seq(pokes, "Zeiger setzen")
    if prepare:
        d.check_seq([(c[0], [ds if a == "DS" else a for a in c[1]], c[2]) for c in prepare], "Vorbereitung")
    sprites = [p for p in got.values() if p]
    for k in range(count):
        calls = []
        for off, vals in (bytevars or {}).items():
            hi = e.read(ds, off + 1, 1)[0]
            calls.append(("POKE:0000", [ds, off, rng.choice(vals) | hi << 8]))
        for off, vals in (words or {}).items():
            calls.append(("POKE:0000", [ds, off, rng.choice(vals)]))
        calls.append(("POKE:0000", [ds, 0x1796, rng.choice([0xFFFF, 0xFFFF, 0, 1])]))
        hi = e.read(ds, 0x1781, 1)[0]
        calls.append(("POKE:0000", [ds, 0x1780, rng.choice([0, 0x0A, 0x0A, 3]) | hi << 8]))
        for off in (0x1ECA, 0x1ECC, 0x2D6C):
            calls.append(("POKE:0000", [ds, off, rng.choice([0, 1, 2, 3, 5])]))
        for item in rng.sample(list(items) + [1, 9], rng.randrange(0, 3)):
            calls.append((rng.choice(["1751:090E", "1751:099D"]), [item], 0xFFFF))
        if extra:
            extra(rng, ds, calls, got)
        for _ in range(rng.randrange(1, 5)):
            op = rng.random()
            if op < 0.4 and acts:
                calls.append(("%s:%s" % (module, rng.choice(acts)), [0], 0xFFFF))
            elif op < 0.8:
                t = rng.randrange(12)
                a = rng.choice(list(dlg_values) + [0, 1, 2, 0x32, 0x5A, 0x5E, 0xFFFF, rng.randrange(0x70)])
                calls.append(("19B6:186C", [t, a, rng.choice([0, 0, 1])], 0))
            elif sprites:
                sp = rng.choice(sprites)
                calls.append(("19B6:1A75", [sp & 0xFFFF, sp >> 16, rng.choice(list(ani_values))], 0))
        d.check_seq(calls, "Fall %d" % k)
    sys.exit(d.report())
