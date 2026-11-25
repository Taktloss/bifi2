#!/usr/bin/env python3
"""Differenztest XP01 1C5E (Optionsmenü, docs/modules/options.md) und 1B7E:0570/059C: Raum
laden wie in roomtest.py, dann je Fall zufällige Einstellungen und ein Klickskript (Ereignisskript
des Prüfstands, SCRATCH:0F20: Zeiger absolut auf einen Menüpunkt bzw. eine Antwort der
Abfrage, Taste drücken/loslassen über INT 33h/05h). Ganzer Speicher samt DAC. Aufruf: test_options_vs_original.py [SEED] [ANZAHL]"""
import random
import struct
import sys

import xp01diff
from xp01diff import Xp01Diff, SCRATCH, EVENT_INDEX, EVENT_SCRIPT, MOUSE_HW
from test_m1060_opts_vs_original import set_args
from test_panel_vs_original import setup
from roomtest import HEAP_END

xp01diff.NEAR |= {"19B6:0042"}
ITEM_Y = [16, 30, 44, 58, 72, 86, 100, 115]  # DS:14B6 + 0Ah·i, +2 (y der Menüpunkte)
ASK_Y = {1: 0x22 + 0x14 + 8, 2: 0x22 + 0x28 + 8}  # Antwortzonen der Abfrage (Ja/Nein)


def script(rng):
    ev = []

    def click(x, y, answer=False):
        # Zeiger absolut setzen, dann linke Taste drücken und loslassen (getrennte Schritte
        # wie bei echter Bedienung).
        # Antwort der Abfrage: Loslassen genau einen Tick später, d. h. im ersten Watchdog
        # des Menüs danach. Dessen Timer-Slot prüft die Zonen neu, bevor das Menü die
        # Trefferzone liest; sonst läse das Original die ausgehängte Antwortzone auf dem
        # Stapel (Stapelreste, im Port nicht nachgebildet, siehe options.md).
        ev.append((rng.randrange(3, 30), x, y, 0x8000 | 0x2000))
        ev.append((rng.randrange(2, 5), 0, 0, 0x4000 | 0x2000 | 1))
        ev.append((1 if answer else rng.randrange(1, 5), 0, 0, 0x4000 | 0x2000))

    ended = False
    while len(ev) < 4 and not ended:
        r = rng.random()
        # Keine Tasten: im Prüfstand ist der Spieltasten-Handler (2819:050A) aktiv, der den
        # Ring CS:06D0 nicht füllt; das Menü sieht dann kein Tastenereignis.
        if r < 0.1:  # nur bewegen (relativ) bzw. ins Leere klicken
            ev.append((rng.randrange(2, 20), rng.randrange(-300, 300), rng.randrange(-300, 300), 0x2000))
            continue
        if r < 0.15:
            click(rng.randrange(0, 320), rng.randrange(0x82, 0xC0))
            continue
        k = rng.choice([0, 1, 1, 2, 2, 3, 3, 3, 4, 5, 6])
        click(rng.randrange(40, 280), ITEM_Y[k] + rng.randrange(1, 9))
        if k in (4, 5, 6):
            a = rng.choice([1, 2])
            click(rng.randrange(120, 200), ASK_Y[a], True)
            if a == 1:
                if k == 6:
                    click(rng.randrange(120, 200), ASK_Y[rng.choice([1, 2])], True)
                ended = True
    if not ended:
        click(160, ITEM_Y[7] + 4)
    # Das Einblenden (bis DS:1CF6 = 64h) verbraucht die ersten 100 Watchdog-Aufrufe; danach
    # zuerst ein Timer-Slot ohne Eingabe.
    ev.insert(0, (0x64 + 2, 0, 0, 0x2000))
    return ev[:16]


def main():
    rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 3)
    count = int(sys.argv[2]) if len(sys.argv) > 2 else 40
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
    room = rng.choice([4, 5, 7])
    ok = d.check_seq([("2819:0C80", [], 0xFFFF), ("1060:02CF", [], 0), ("173C:0007", [], 0),
                      ("1751:000D", [], 0), ("POKE:0000", [ds, 0x200E, 0], 0), ("POKE:0000", [ds, 0x200C, room], 0),
                      ("19B6:0004", [], 0), ("POKE:0000", [ds, 0x200E, room], 0), ("180C:0EAB", [1], 0),
                      ("POKE:0000", [ds, 0x19E4, 0]), ("POKE:0000", [ds, 0x19E6, clip]),
                      ("POKE:0000", [ds, 0x02C4, 0]), ("POKE:0000", [ds, 0x02C6, 0xA000]),
                      ("POKE:0000", [ds, 0x1ED8, 1]), ("19B6:0212", [room, 0xFFFF], 0)], "Raum %d laden" % room)
    if not (ok and ok[0]):
        sys.exit(d.report())
    for k in range(count):
        ev = script(rng)
        data = b"".join(struct.pack("<HhhH", *x) for x in ev).ljust(128, b"\0")
        e.write(SCRATCH, EVENT_SCRIPT, data)
        e.write(SCRATCH, EVENT_INDEX, struct.pack("<H", 0))
        # Maustaste los: endet das Menü schon beim Drücken, läuft das Loslassen nicht mehr
        calls = [("POKE:0000", [SCRATCH, MOUSE_HW + 6, 0]),
                 ("POKE:0000", [ds, 0x17CE, rng.choice([0, 1, 2, 3, 4, 7])]),
                 ("POKE:0000", [ds, 0x175C, rng.choice([150, 120, 100, 130, 90])]),
                 ("POKE:0000", [ds, 0x1782, rng.choice([14, 11, 8, 9, 12]) | 0x100 * rng.randrange(256)]),
                 ("POKE:0000", [ds, 0x02B2, rng.choice([0, 1])]),
                 ("POKE:0000", [ds, 0x14BA, rng.choice([0, 1])]),
                 ("POKE:0000", [ds, 0x1F38, rng.choice([0, 0, 0x10])]),
                 ("POKE:0000", [ds, 0x1F2E, 0]),
                 ("POKE:0000", [ds, 0x02AC, rng.choice([0, 1])]), ("POKE:0000", [ds, 0x02B0, rng.choice([0, 1])]),
                 ("POKE:0000", [ds, 0x200C, room]), ("POKE:0000", [ds, 0x200A, 0]),
                 ("1C5E:0436", [], 0xFFFF),
                 ("2819:01B0", [], 0)]  # Zone unter dem Zeiger neu bestimmen (lokale Zonen sind ausgehängt)
        d.check_seq(calls, "Fall %d %s" % (k, [(x[1], x[2]) for x in ev]))
    sys.exit(d.report())


if __name__ == "__main__":
    main()
