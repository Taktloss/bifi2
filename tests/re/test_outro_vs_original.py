#!/usr/bin/env python3
"""Differenztest XP01 1D84:0008 (Abspann, docs/modules/outro.md): Raum 1 laden wie in roomtest.py und entladen,
dann den ganzen Abspann mit echten Spieldaten (Bild/Palette aus der Dateigruppe DS:0B7E,
Rolltext; PSMP2L.DAT mit zufälligen Musik/Sample-Schaltern geöffnet). Die Schleife des Rolltexts endet über ein vorab gesetztes Maus-Druckbit (DS:0474) oder einen
späteren Klick über den Watchdog-Countdown des Prüfstands.
Ganzer Speicher samt DAC. Aufruf: test_outro_vs_original.py [SEED] [ANZAHL]"""
import random
import struct
import sys

import xp01diff
from xp01diff import Xp01Diff
from test_m1060_opts_vs_original import set_args
from test_panel_vs_original import setup
HEAP_END = 0x7E00  # mehr Heap als roomtest (Bild, 64-KB-Puffer, Musik); Testpuffer danach bis zum Stack 9000

xp01diff.NEAR |= {"19B6:0042"}


def main():
    rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 5)
    count = int(sys.argv[2]) if len(sys.argv) > 2 else 8
    d = Xp01Diff()
    e = d.emu
    e.next_free = HEAP_END
    ds = e.seg(0x350A)
    area = e.alloc(0x400)
    set_args(e, ds, area, [])
    e.write(ds, 0x02AC, struct.pack("<H", 1))
    e.write(ds, 0x02B0, struct.pack("<H", 1))
    clip = e.alloc(16)
    d.heap.init(0x3060, HEAP_END)
    setup(d, rng)
    room = 1
    ok = d.check_seq([("2819:0C80", [], 0xFFFF), ("1060:02CF", [], 0), ("173C:0007", [], 0),
                      ("1751:000D", [], 0), ("POKE:0000", [ds, 0x200E, 0], 0), ("POKE:0000", [ds, 0x200C, room], 0),
                      ("19B6:0004", [], 0), ("POKE:0000", [ds, 0x200E, room], 0), ("180C:0EAB", [1], 0),
                      ("POKE:0000", [ds, 0x19E4, 0]), ("POKE:0000", [ds, 0x19E6, clip]),
                      ("POKE:0000", [ds, 0x02C4, 0]), ("POKE:0000", [ds, 0x02C6, 0xA000]),
                      ("POKE:0000", [ds, 0x1ED8, 1]), ("19B6:0212", [room, 0xFFFF], 0)], "Raum %d laden" % room)
    if not (ok and ok[0]):
        sys.exit(d.report())
    d.check_seq([("12D5:0D62", [], 0)], "Raum entladen")  # wie room01_main vor dem Abspann
    for k in range(count):
        calls = [("1E5C:0009", [rng.choice([0, 1]), rng.choice([0, 1])], 0),  # p2l_open(Musik, Samples)
                 ("POKE:0000", [ds, 0x02B2, rng.choice([0, 1])]),
                 ("POKE:0000", [ds, 0x1CF6, rng.randrange(0x100)])]
        # Druckbits im Maus-Ereigniswort DS:0474 (sonst vom Maus-Rückruf gesetzt): das erste
        # input_get_event des Rolltexts meldet den Klick, die Schleife endet nach einem Durchgang
        if k % 2 == 0:
            calls.append(("POKE:0000", [ds, 0x0474, rng.choice([0x10, 0x20, 0x30, 0x11])]))
        else:  # Klick später über den Watchdog-Countdown (SCRATCH:0F18, xp01diff.CLICK_COUNT)
            calls.append(("POKE:0000", [xp01diff.SCRATCH, xp01diff.CLICK_COUNT, rng.choice([rng.randrange(400, 3000), 30000])]))
        calls += [("1D84:0008", [], 0), ("1E5C:0119", [], 0)]
        d.check_seq(calls, "Abspann %d" % k)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
