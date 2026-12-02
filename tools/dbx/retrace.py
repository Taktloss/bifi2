#!/usr/bin/env python3
"""Rücklauf-Wartestellen des Originals zeitlich vermessen (docs/modules/settings.md, Bildrate).

Aufruf: tools/dbx/retrace.py --game re/private/run/c --out re/private/obs/NAME [--seconds S]

Startet XP00 über eine Stapeldatei (PSP 0814h) im gepatchten DOSBox-X und schreibt mit
LOGPOINT bei jedem Ende von vga_wait_vretrace (XP00 19D4:0141 `retf`, also am Beginn eines
Rücklaufs) einen Datensatz mit der BIOS-Uhr 0040:006C (4 Byte, 18,2 Hz) nach OUT/retrace.bin
(Kennung 1). Kennung 2 = Einsprung XP00 (Zeitpunkt des Programmstarts). Auswertung:
`--eval OUT` (Rate in dichten Folgen, Zahl der Wartestellen, Dauer bis zum Hauptmenü).
Ohne Ton (Musik/Digitalton in der Kopie von PSMCFG4.DAT aus), wie framelog.py.
"""
import argparse
import os
import shutil
import struct
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dbx import Dbx  # noqa: E402

PSP = 0x0814
BIOS_HZ = 1193182 / 65536


def real(ghidra_seg):
    return PSP + 0x10 + ghidra_seg - 0x1000


def records(path):
    data = open(path, "rb").read()
    pos = 0
    while pos + 40 <= len(data):
        tag, count = struct.unpack_from("<IQ", data, pos)
        regs = struct.unpack_from("<14H", data, pos + 12)
        pos += 40
        extra = b""
        if tag in (1, 2):
            extra = data[pos:pos + 4]
            pos += 4
        yield tag, count, regs, struct.unpack("<I", extra)[0] if extra else None


def evaluate(out):
    recs = list(records(os.path.join(out, "retrace.bin")))
    start = next((r[3] for r in recs if r[0] == 2), None)
    ticks = [r[3] for r in recs if r[0] == 1]
    print("Wartestellen:", len(ticks), "Start (BIOS-Ticks):", start)
    if not ticks:
        return
    # dichte Folgen: aufeinanderfolgende Aufrufe ohne Lücke > 2 Ticks, mindestens 100 Aufrufe
    runs, cur = [], [ticks[0]]
    for t in ticks[1:]:
        if t - cur[-1] <= 2:
            cur.append(t)
        else:
            runs.append(cur)
            cur = [t]
    runs.append(cur)
    for r in runs:
        if len(r) >= 100 and r[-1] > r[0]:
            secs = (r[-1] - r[0]) / BIOS_HZ
            print("Folge: %5d Aufrufe in %6.2f s ab %6.2f s -> %.2f je s" % (
                len(r), secs, (r[0] - start) / BIOS_HZ if start is not None else 0, (len(r) - 1) / secs))
    print("letzte Wartestelle %.2f s nach dem Start" % ((ticks[-1] - start) / BIOS_HZ))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--game")
    ap.add_argument("--out", required=True)
    ap.add_argument("--seconds", type=float, default=60)
    ap.add_argument("--cycles", type=int, default=3000)
    ap.add_argument("--eval", action="store_true", help="nur auswerten")
    a = ap.parse_args()
    out = os.path.abspath(a.out)
    if a.eval:
        evaluate(out)
        return
    game = os.path.join(out, "c")
    if os.path.exists(game):
        shutil.rmtree(game)
    shutil.copytree(a.game, game, ignore=shutil.ignore_patterns("SAVEGAME.SAV"))
    cfg = bytearray(open(os.path.join(game, "PSMCFG4.DAT"), "rb").read())
    cfg[0x16:0x18] = cfg[0x1A:0x1C] = b"\0\0"
    open(os.path.join(game, "PSMCFG4.DAT"), "wb").write(cfg)
    with Dbx(game, out, extra_args=["-set", "cpu cycles=fixed %d" % a.cycles]) as d:
        d.start()
        time.sleep(1)
        d.request("LOGPOINT", "FILE " + os.path.join(out, "retrace.bin"))
        d.request("LOGPOINT", "ADD %x 0 0" % real(0x1000))  # Einsprung XP00: scharf schalten
        d.request("LOGPOINT", "ADD %x 0 2 40:6c:4" % real(0x1000))
        d.request("LOGPOINT", "ADD %x 141 1 40:6c:4" % real(0x19D4))
        with open(os.path.join(game, "RT.BAT"), "w") as f:
            f.write("@echo off\r\nxp00.exe\r\n")
        d.type("RT\n")
        time.sleep(a.seconds)
        d.png(os.path.join(out, "ende.png"))
        print("Datensätze:", d.request("LOGPOINT", "COUNT")[0])
        d.request("LOGPOINT", "CLEAR")
    evaluate(out)


if __name__ == "__main__":
    main()
