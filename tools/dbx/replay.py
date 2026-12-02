#!/usr/bin/env python3
"""Schrittliste des Durchspieltests (tests/playthrough/durchspiel.txt) im Original abspielen.

Aufruf: tools/dbx/replay.py --game re/private/run/c --out re/private/obs/NAME [SCHRITTE]
        [--png] [--limit N]

Gleiche Schritte und gleiche Bedeutung wie im Port (src/engine/runner.cpp, gen.py):
  click CODE|iN  Zone CODE (hex) bzw. Inventargegenstand N anklicken (Cursor in die Zone bis
                 auf halbe Größe − 2, Knopf 0,1 s); iN blättert vorher mit 115h/116h
  choose N       Option N im Dialogmenü (Zone 200h, Zeilenhöhe DS:0594, Tabelle DS:0596)
  w              warten, bis das Spiel Eingaben annimmt (Bedingung wie im Port), Spur schreiben
  pause S        S Sekunden warten
  save / reload  Esc, Speichern bzw. Laden, Ja
  key HEX, down/up N, zones, peek … werden ausgeführt bzw. (zones/peek) protokolliert.
Die Zeit läuft hier echt (DOSBox-X), die Spur enthält daher keine Zeiten: je `w` eine Zeile
„frei (Raum N), Inventar …“ oder „Menü, Optionen …“ – vergleichbar mit durchspiel.expect.
Ausgabe: OUT/trace.txt, mit --png zusätzlich ein Bild je `w` (OUT/wNNN.png).
"""
import argparse
import os
import struct
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dbx import Dbx  # noqa: E402

DGROUP = 0x350A        # XP01 DGROUP (Ghidra-Segment)
KEYS = {0x01: "esc"}   # Scancode (Eingabeskript) → DOSBox-X-Tastenname


class Game:
    def __init__(self, d, log):
        self.d, self.log = d, log
        self.ds = None

    # --- Speicher (XP01) -------------------------------------------------
    def attach(self):
        self.ds = self.d.seg(DGROUP)

    def rd(self, seg, off, n):
        return self.d.peek(seg, off, n, ghidra=False)

    def u8(self, off):
        return self.rd(self.ds, off, 1)[0]

    def u16(self, off):
        return struct.unpack("<H", self.rd(self.ds, off, 2))[0]

    def ptr(self, seg, off):
        o, s = struct.unpack("<HH", self.rd(seg, off, 4))
        return s, o

    def zones(self):
        """Aktive Zonen der Liste ab DS:0496 (+0 next, +4 Bit 0 aktiv, +8 x, +A y, +C b, +E h,
        +10h Code)."""
        out = []
        s, o = self.ptr(self.ds, 0x0496)
        for _ in range(1000):
            if s == 0 and o == 0:
                break
            z = self.rd(s, o, 0x12)
            nxt_o, nxt_s, flags, _, x, y, w, h, code = struct.unpack("<HHHHhhHHH", z)
            if flags & 1:
                out.append((code, x, y, w, h))
            s, o = nxt_s, nxt_o
        return out

    def zone(self, code):
        for z in self.zones():
            if z[0] == code:
                return z
        return None

    def inventory(self):
        n = min(self.u8(0x1662), 48)
        return list(self.rd(self.ds, 0x1664, n)) if n else []

    def idle(self):
        s0 = self.u16(0x1E1A)
        if s0 in (1, 5):
            return True
        return (self.u16(0x2D3A) <= 1 and not (self.u16(0x2D46) & 2) and s0 in (0, 2)
                and self.u16(0x1796) != 0xFFFF and self.u16(0x057C) != 0
                and self.u16(0x057E) == 0 and self.u16(0x0582) == 0)

    # --- Eingabe ----------------------------------------------------------
    def cursor(self):
        b = self.rd(self.ds, 0x0486, 4)
        return struct.unpack("<hh", b)

    def move_into(self, tx, ty, tolx, toly, tries=80):
        for _ in range(tries):
            cx, cy = self.cursor()
            dx, dy = tx - cx, ty - cy
            if abs(dx) <= tolx and abs(dy) <= toly:
                return True
            step = lambda v: max(-40, min(40, v * 2))
            self.d.mouse(step(dx), step(dy))
            time.sleep(0.06)
        return False

    def click_rect(self, x, y, w, h):
        if not self.move_into(x + w // 2, y + h // 2, max(0, w // 2 - 2), max(0, h // 2 - 2)):
            self.log("Cursor erreicht Ziel nicht (%d,%d)" % (x + w // 2, y + h // 2))
        self.d.click(0, 0.1)
        time.sleep(0.25)

    def click(self, code, item=False):
        for _ in range(10):
            if item:
                inv = self.inventory()
                if code not in inv:
                    self.log("Gegenstand %X fehlt" % code)
                    return
                idx, first = inv.index(code), self.u8(0x1663)
                if idx < first or idx >= first + 8:
                    self.click_zone(0x115 if idx < first else 0x116)
                    continue
                return self.click_zone(0x11E + idx - first)
            return self.click_zone(code)

    def click_zone(self, code):
        z = self.zone(code)
        if not z:
            self.log("keine aktive Zone %X" % code)
            return
        self.click_rect(*z[1:])

    def choose(self, n):
        z = self.zone(0x200)
        h = struct.unpack("<h", self.rd(self.ds, 0x0594, 2))[0]
        ts, to = self.ptr(self.ds, 0x0596)
        lines = struct.unpack("<h", self.rd(self.ds, 0x058A, 2))[0]
        tab = struct.unpack("<%dH" % lines, self.rd(ts, to, 2 * lines)) if lines > 0 else ()
        if not z or h <= 0 or n not in tab:
            self.log("keine Menüoption %d" % n)
            return
        line = tab.index(n)
        self.click_rect(z[1], z[2] + line * h, z[3], h)

    def wait(self, timeout=600):
        t0 = time.time()
        stable = None
        while time.time() - t0 < timeout:
            if self.idle():
                stable = stable or time.time()
                if time.time() - stable >= 0.25:
                    return True
            else:
                stable = None
            time.sleep(0.05)
        return False

    def state_line(self):
        s0 = self.u16(0x1E1A)
        if s0 in (1, 5):
            ts, to = self.ptr(self.ds, 0x0596)
            lines = struct.unpack("<h", self.rd(self.ds, 0x058A, 2))[0]
            tab = struct.unpack("<%dH" % lines, self.rd(ts, to, 2 * lines)) if lines > 0 else ()
            return "Menü, Optionen" + "".join(" %d" % v for v in tab if v)
        return "frei (Raum %d), Inventar%s" % (self.u16(0x200E),
                                               "".join(" %X" % v for v in self.inventory()))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("steps", nargs="?", default=os.path.join(
        os.path.dirname(__file__), "../../tests/playthrough/durchspiel.txt"))
    ap.add_argument("--png", action="store_true")
    ap.add_argument("--limit", type=int, default=0, help="nach N wait-Schritten aufhören")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    trace = open(os.path.join(a.out, "trace.txt"), "w", encoding="utf-8")
    t_start = time.time()

    def log(msg):
        line = "[%7.1f] %s" % (time.time() - t_start, msg)
        print(line, flush=True)

    steps = []
    for line in open(a.steps, encoding="utf-8"):
        line = line.split("#")[0].strip()
        steps += [s.strip() for s in line.split(";") if s.strip()]

    with Dbx(a.game, a.out) as d:
        d.start("BIFI.BAT")
        g = Game(d, log)
        # XP00: Intro abwarten, „Neues Spiel“ (wie gen.py: 17 s, Cursor 160/160)
        time.sleep(20)
        d.moveto(160, 160, "XP00")
        d.click(0, 0.1)
        g.attach()  # XP01 bekommt dasselbe PSP wie XP00 (DOS gibt es nach XP00 wieder frei)
        for _ in range(600):  # Optionsmenü von XP01: Zone 8 über die volle Breite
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
                ok = g.wait()
                k += 1
                line = g.state_line() if ok else "nicht frei nach 600 s"
                trace.write(line + "\n")
                trace.flush()
                log("w%03d %s" % (k, line))
                if a.png:
                    d.png("w%03d" % k)
                if a.limit and k >= a.limit:
                    break
            elif op == "click":
                item = arg.startswith("i")
                g.click(int(arg[1:] if item else arg, 16), item)
            elif op == "choose":
                g.choose(int(arg))
            elif op == "pause":
                time.sleep(float(arg))
            elif op in ("save", "reload"):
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
            elif op == "zones":
                log("Zonen: " + " ".join("%X:%d,%d,%d,%d" % z for z in g.zones()))
            elif op == "peek":
                log("peek %s = %04X" % (arg, g.u16(int(arg, 16))))
            else:
                log("unbekannter Schritt: " + st)
        time.sleep(5)
        log("Ende, Zustand " + d.state())
        d.png("ende")
    trace.close()


if __name__ == "__main__":
    main()
