#!/usr/bin/env python3
"""Bildweise Aufzeichnung des Originals für den Vergleich mit dem Port (docs/TESTING.md).

Aufruf: tools/dbx/framelog.py --game re/private/run/c --out re/private/obs/NAME
        [SCHRITTE] [--limit N] [--sound]

Startet XP01 über eine Stapeldatei (wie `bifi2 --engine`, PSP 0814h) im gepatchten DOSBox-X
mit einer Kopie des Spielordners ohne SAVEGAME.SAV. Karte SB16 (bifi.conf); in der Kopie von
PSMCFG4.DAT sind Musik (+16h) und Digitalton (+1Ah) aus (ohne --sound), damit kein
Tontreiber-Zeitverhalten hineinspielt. (Ohne Karte bricht das Original mit dieser
PSMCFG4.DAT bei der Initialisierung ab.) Die Kopie OUT/c/PSMCFG4.DAT braucht der Port im
Benutzerordner, sie liegt in DGROUP (DS:1D00). Logpoints (LOGPOINT, tools/dbx/patches) schreiben nach OUT/frames.bin:
  Kennung 1    XP01 19B6:01E9 game_frame, Speicher DGROUP DS:0000…302F und der Zustand des
               Spiel-Zufallsgenerators 303D:0002 (4 Bytes, im Codesegment)
  Kennung 2/3  nach INT 33h/0Bh bzw. 05h in input_tick (2819:0D8D, 0D9C) – in der
               Zeitscheibe (Interrupt-Stapel) oder synchron aus cursor_show/cursor_unfreeze
               (Programmstapel); SS unterscheidet beides
  Kennung 9    Zeitscheibe 2819:0D22 nach dem Zählen: AX = Ticks, DS:03B6 (Bit 15 = Cursor
               eingefroren, dann zählt sie nur DS:03B8/0466)
  Kennung 4    nach INT 33h/0Bh außerhalb (2819:0CAC, 159F), CX/DX = Mickeys
  Kennung 5    nach INT 33h/05h außerhalb (2819:15A6), AX = Knöpfe
  Kennung 7    Gleichlaufpunkt nach der Einblend-Zeitschleife des Optionsmenüs (1C5E:0699),
               Zustand 303D:0002 (die Zahl der Würfe dort hängt vom CPU-Tempo ab)
  Kennung 0Ah  Taste aus dem Tastaturring genommen (2819:0837 kbd_get, 080C kbd_wait), AX = Tastenwort
  Kennung 8    (mit --trace ADR) Aufruf an ADR, 10h Bytes ab SS:SP (Rücksprung, Argumente)
  Kennung 6    (mit --rng) rnd_range 303D:0024, 30h Bytes ab SS:SP (Rücksprung, lo, hi, Aufrufer)
Gespielt wird wie bei replay.py: Optionsmenü „Neues Spiel“, dann die Schrittliste bis zum
N-ten `w` (Standard 3); Schritte w, click, choose, pause, key, save, reload, down, up. Danach im Port nachspielen:
  BIFI_FRAMELOG=OUT/frames.bin bifi2 --engine --no-sound …   (siehe docs/TESTING.md)
"""
import argparse
import os
import shutil
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dbx import Dbx  # noqa: E402
from replay import KEYS, Game  # noqa: E402

PSP = 0x0814


def real(ghidra_seg):
    return PSP + 0x10 + ghidra_seg - 0x1000


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("steps", nargs="?", default=os.path.join(
        os.path.dirname(__file__), "../../tests/playthrough/durchspiel.txt"))
    ap.add_argument("--limit", type=int, default=3, help="nach N wait-Schritten aufhören")
    ap.add_argument("--cycles", type=int, default=3000,
                    help="DOSBox-X-Zyklen je ms (weniger = weniger Bilder, kleinere Datei)")
    ap.add_argument("--snap", type=int, action="append", default=[],
                    help="beim N-ten Bild (ab 0) 1 MB Speicher und DAC-Palette nach OUT/snapN.bin (mehrfach)")
    ap.add_argument("--rng", action="store_true",
                    help="auch jeden rnd_range-Aufruf (303D:0024) mit Rücksprung und Grenzen")
    ap.add_argument("--trace", action="append", default=[], metavar="SSSS:OOOO",
                    help="Kennung 8 an dieser Ghidra-Adresse (mehrfach): 10h Bytes ab SS:SP")
    ap.add_argument("--sound", action="store_true", help="PSMCFG4.DAT unverändert lassen")
    ap.add_argument("--pause-scale", type=float, default=1.0,
                    help="Faktor für pause-Schritte (Spielzeit → Echtzeit; DOSBox läuft langsamer)")
    ap.add_argument("--tail", type=float, default=0, help="nach dem letzten Schritt noch S Sekunden aufzeichnen")
    a = ap.parse_args()
    out = os.path.abspath(a.out)
    game = os.path.join(out, "c")
    if os.path.exists(game):
        shutil.rmtree(game)
    shutil.copytree(a.game, game, ignore=shutil.ignore_patterns("SAVEGAME.SAV"))
    if not a.sound:
        cfg = bytearray(open(os.path.join(game, "PSMCFG4.DAT"), "rb").read())
        cfg[0x16:0x18] = cfg[0x1A:0x1C] = b"\0\0"
        open(os.path.join(game, "PSMCFG4.DAT"), "wb").write(cfg)
    t0 = time.time()

    def log(msg):
        print("[%7.1f] %s" % (time.time() - t0, msg), flush=True)

    steps = []
    for line in open(a.steps, encoding="utf-8"):
        line = line.split("#")[0].strip()
        steps += [s.strip() for s in line.split(";") if s.strip()]

    with Dbx(game, out, extra_args=["-set", "cpu cycles=fixed %d" % a.cycles]) as d:
        d.start()
        time.sleep(1)
        dg, s2819 = real(0x350A), real(0x2819)
        d.request("LOGPOINT", "FILE " + os.path.join(out, "frames.bin"))
        for n in a.snap:
            d.request("LOGPOINT", "SNAP 1 %d %s" % (n, os.path.join(out, "snap%d.bin" % n)))
        d.request("LOGPOINT", "ADD %x 699 7 %x:2:4" % (real(0x1C5E), real(0x303D)))
        for t in a.trace:
            seg, off = (int(v, 16) for v in t.split(":"))
            d.request("LOGPOINT", "ADD %x %x 8 SS:10" % (real(seg), off))
        if a.rng:
            d.request("LOGPOINT", "ADD %x 24 6 SS:30" % real(0x303D))
        d.request("LOGPOINT", "ADD %x 0 0" % real(0x1000))  # Einsprung XP01: scharf schalten
        d.request("LOGPOINT", "ADD %x 1e9 1 %x:0:3030 %x:2:4" % (real(0x19B6), dg, real(0x303D)))
        for off, tag in ((0x0D8D, 2), (0x0D9C, 3), (0x0CAC, 4), (0x159F, 4), (0x15A6, 5)):
            d.request("LOGPOINT", "ADD %x %x %d" % (s2819, off, tag))
        d.request("LOGPOINT", "ADD %x d22 9 %x:3b6:2" % (s2819, dg))
        for off in (0x0837, 0x080C):  # Taste aus dem Ring (AX), Kennung 0Ah
            d.request("LOGPOINT", "ADD %x %x a" % (s2819, off))
        # über eine Stapeldatei wie BIFI.BAT: dann PSP 0814h wie im Port (direkt: 0812h)
        with open(os.path.join(game, "FL.BAT"), "w") as f:
            f.write("@echo off\r\nxp01.exe\r\n")
        d.type("FL\n")
        g = Game(d, log)
        g.ds = dg
        for _ in range(600):  # Optionsmenü: Zone 8 über die volle Breite
            time.sleep(0.1)
            try:
                z = g.zone(8)
                if z and z[3] == 320:
                    break
            except Exception:
                pass
        else:
            sys.exit("XP01-Optionsmenü erscheint nicht")
        time.sleep(1)
        g.click_zone(8)
        k = 0
        for st in steps:
            op, _, arg = st.partition(" ")
            if op == "w":
                g.wait()
                k += 1
                log("w%03d %s" % (k, g.state_line()))
                if k >= a.limit:
                    break
            elif op == "click":
                item = arg.startswith("i")
                g.click(int(arg[1:] if item else arg, 16), item)
            elif op == "choose":
                g.choose(int(arg))
            elif op == "pause":
                time.sleep(float(arg) * a.pause_scale)
            elif op in ("save", "reload"):  # wie replay.py
                d.key("esc")
                time.sleep(2)
                g.click_zone(5 if op == "save" else 6)
                time.sleep(2)
                g.click_zone(1)
                time.sleep(2)
            elif op == "key":
                d.key(KEYS[int(arg, 16)])
            elif op in ("down", "up"):
                d.button(int(arg), op == "down")
            else:
                sys.exit("Schritt nicht unterstützt: " + st)
        if a.tail:
            time.sleep(a.tail)
        log("Ende, Zustand " + d.state())
        log("Datensätze: " + d.request("LOGPOINT", "COUNT")[0])
        d.request("LOGPOINT", "CLEAR")
    log("fertig: " + os.path.join(out, "frames.bin"))


if __name__ == "__main__":
    main()
