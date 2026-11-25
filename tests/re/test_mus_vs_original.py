#!/usr/bin/env python3
"""Differenztest MUS-Modul (PSMDRV.DAT Modul 5) und Anbindung 2975 (psm_mus_init, Dienstkette):
der Modulcode läuft im Emulator, der Port arbeitet auf demselben Modulspeicher. Verglichen
werden Speicher, Rückgaben und das Gerätelog (OPL-Schreibzugriffe, Timer-Treiber-API).
Mit --xp00 gegen XP00 (Anbindung 1AB4, Timerkern 1B07). Doku: docs/modules/sound.md. Daten: re/private/extract (lokal, nicht im Repo)."""
import os
import random
import struct
import sys

import xp01diff
from xp01diff import ROOT, Xp01Diff
from unicorn.x86_const import UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_ES

sys.path.insert(0, os.path.join(ROOT, "tools", "extract"))
import plx  # noqa: E402

FULL = 0xFFFFFFFF
STUB = {i: "2975:%04X" % (0x021C + 5 * i) for i in range(15)}
# Rückgaben ohne festen Wert (AX aus dem Timer-Treiber bzw. unverändert): nicht vergleichen
MASK = {0: 0xFFFF, 1: 0, 2: 0xFFFF, 3: 0xFFFF, 4: 0xFFFF, 5: 0xFFFF, 6: FULL, 7: 0, 8: 0,
        9: 0xFFFF, 10: 0, 11: 0, 12: 0xFFFF, 13: 0xFFFF, 14: 0xFFFF}


def main():
    xp00 = "--xp00" in sys.argv
    if xp00:
        sys.argv.remove("--xp00")
    rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 5)
    if xp00:  # same module against XP00 (1AB4/1B07, translated by the harness)
        from xp00diff import Xp00Diff
        d = Xp00Diff()
    else:
        d = Xp01Diff()
    e = d.emu
    uc = e.uc
    # Timer-Treiber des Originals (29C8) wie im Port: nicht ausgeführt, nur protokolliert
    d.stub("29C8:1958", lambda: 1)   # timer_is_installed
    d.stub("29C8:184F", lambda: 7)   # timer_calibrate (Messwert DOSBox-X)

    def tdrv(kind):
        def f():
            ax = uc.reg_read(UC_X86_REG_AX) if kind == 3 else 0
            d.devlog_add(kind, uc.reg_read(UC_X86_REG_ES), uc.reg_read(UC_X86_REG_BX), ax)
            return 0
        return f
    d.stub("29C8:11BE", tdrv(2))
    d.stub("29C8:10EE", tdrv(3))

    mod = open(os.path.join(ROOT, "re/private/extract/psmdrv/5.bin"), "rb").read()
    p2l = open(os.path.join(ROOT, "re/private/extract/PSMP2L.bin"), "rb").read()
    songs = [s for _, s in plx.entries(p2l)]
    mseg = e.alloc(len(mod) + 0x40)
    sseg = e.alloc(max(len(s) for s in songs) + 0x10)
    snap = e.snapshot()

    def setup(off, song):
        e.restore(snap)
        d.heap.init(0x6800)
        e.write(mseg, off, mod)
        e.write(sseg, 0, song)

    # 1. Einbinden an verschiedenen Offsets (ausgerichtet, verschoben, mit Füllbyte)
    for off in (0, 4, 0x0C, 0x10, 0x23):
        setup(off, songs[0])
        d.check_seq([("2975:0283", [off, mseg, 0x388], 0xFFFF), ("2975:02D4", [], 0)],
                    "psm_mus_init Offset %X" % off)

    # 2. Abspielen mit zufälligen Steueraufrufen
    for k in range(60):
        si = rng.randrange(len(songs))
        song = songs[si]
        setup(0, song)
        calls = [("2975:0283", [0, mseg, 0x388], 0xFFFF)]
        if rng.random() < 0.15:
            calls.append((STUB[5], [0, 0], MASK[5]))  # kein Stück
        if rng.random() < 0.1:  # kaputter Kopf
            calls.append(("POKE:0000", [sseg, 0, 0x4C51]))
        calls.append((STUB[5], [0, sseg], MASK[5]))
        if rng.random() < 0.2:
            calls.append((STUB[4], [rng.choice([0x80, 0x100, 0x180, 0x200, 0x0F, 0x1001])], MASK[4]))
        if rng.random() < 0.2:
            calls.append((STUB[3], [rng.choice([0x80, 0x100, 0x140, 0x10, 0x1000])], MASK[3]))
        start = rng.random()
        if start < 0.6:
            calls.append((STUB[10], [rng.choice([0, 1, 0xFFFF])], MASK[10]))
        elif start < 0.8:
            calls.append((STUB[7], [rng.choice([0, 1, 100, 1000, 30000]), rng.choice([0, 0xFFFF])], MASK[7]))
        else:
            calls.append((STUB[14], [rng.choice([1, 5, 40, 300])], MASK[14]))
        ticks = rng.choice([50, 300, 1500])
        for t in range(ticks):
            calls.append(("MUSTICK:0000", [], 0))
            r = rng.random()
            if r < 0.004:
                calls.append((STUB[8], [rng.choice([0, 1, 50, 500, 5000])], MASK[8]))
            elif r < 0.008:
                calls.append((STUB[7], [rng.choice([0, 20, 2000]), 0], MASK[7]))
            elif r < 0.012:
                calls.append((STUB[2], [rng.choice([0, 1, 3, 9, 10, 0xFFFE]), rng.choice([0, 0x80, 0x100, 0x101])], MASK[2]))
            elif r < 0.015:
                calls.append((STUB[4], [rng.choice([0x90, 0x100, 0x1C0])], MASK[4]))
            elif r < 0.017:
                calls.append((STUB[3], [rng.choice([0x90, 0x100, 0x300])], MASK[3]))
            elif r < 0.019:
                q = rng.choice([6, 9, 12, 13])
                calls.append((STUB[q], [], MASK[q]))
            elif r < 0.020:
                calls.append((STUB[11], [], MASK[11]))
            elif r < 0.021:
                calls.append((STUB[14], [rng.choice([1, 10, 100])], MASK[14]))
            elif r < 0.022:
                calls.append((STUB[5], [0, sseg], MASK[5]))  # Auswahl während des Spielens
            elif r < 0.023:
                calls.append((STUB[10], [rng.choice([0, 2])], MASK[10]))
        calls.append(("2975:02D4", [], 0))
        d.check_seq(calls, "Stück %d, %d Takte" % (si, ticks))

    # 3. Stückende (Vorspulen bis kurz davor), OPL3-Umschaltung, Tonhöhen-/Tempo-Extreme
    def rows(song):
        return max(r for r in plx.walk(song)["rows"] if r is not None)
    for k in range(24):
        si = rng.randrange(len(songs))
        song = songs[si]
        setup(0, song)
        calls = [("2975:0283", [0, mseg, 0x388], 0xFFFF)]
        if k % 3 == 0:  # nur 8 Kanäle: Start fordert Kanal 8 zurück (0105h/0103h)
            calls.append(("POKE:0000", [mseg, 0x0582, 7]))
        calls.append((STUB[5], [0, sseg], MASK[5]))
        if k % 4 == 1:
            calls.append((STUB[4], [rng.choice([0x10, 0x20, 0x40, 0x800, 0x1000, 0xFFF])], MASK[4]))
        if k % 4 == 2:
            calls.append((STUB[3], [0x10], MASK[3]))  # Tickrate auf das Minimum 200h
        n = rows(song)
        calls.append((STUB[14], [max(1, n - rng.choice([1, 2, 4, 8]))], MASK[14]))
        calls.append(("POKE:0000", [mseg, 0x026C, rng.choice([0, 1, 2, 0xFFFF])]))
        for t in range(rng.choice([120, 400])):
            calls.append(("MUSTICK:0000", [], 0))
            if t == 30 and k % 4 == 1:
                calls.append((STUB[4], [rng.choice([0x10, 0x1000, 0x100, 0x333])], MASK[4]))
            if t == 50 and k % 4 == 2:
                calls.append((STUB[rng.choice([7, 8])], [rng.choice([30000, 60000, 3])], 0))
        calls.append((STUB[13], [], MASK[13]))
        calls.append(("2975:02D4", [], 0))
        d.check_seq(calls, "Ende Stück %d (%d Zeilen), Fall %d" % (si, n, k))

    # 3b. Künstliche Stücke: Spurende bei gehaltener Note (Übertrag beendet das Stück),
    #     nur Instrument, fehlerhafte Ereignisse, Tonhöhenwechsel
    def synth(r):
        instr = bytes([0]) + bytes(r.randrange(256) for _ in range(11))
        hdr_len = 4 + 1 + 2 + 18
        tracks = []
        for ch in range(9):
            t = bytearray()
            for _ in range(r.randrange(0, 6)):
                ev = r.choice([0x01, 0x03, 0x28, 0x2A, 0x04, 0x30, 0x10, 0x80, 0x24, 0x81, 0x40, 0x41, 0x0C])
                t.append(ev)
                if ev & 1 and ev != 0x81:
                    t += struct.pack("<H", hdr_len - 0)  # Instrument direkt hinter dem Kopf
                if ev & 2:
                    t.append(r.randrange(256))
                if ev & 8:
                    t.append(r.choice([24, 48, 100, 168]))
                elif ev & 0x10:
                    t += struct.pack("<H", r.randrange(0x2000))
                if ev == 0x40:
                    t += struct.pack("<H", r.choice([0x1662, 0x0300, 0x9000]))
                t.append(r.randrange(1, 4))
            t.append(0)
            tracks.append(bytes(t))
        body = instr
        offs = []
        for t in tracks:
            if r.random() < 0.15:
                offs.append(0)
                continue
            offs.append(hdr_len + len(body))
            body += t
        return (b"PLX\0" + bytes([r.randrange(1, 4)]) + struct.pack("<H", 0x1662) +
                struct.pack("<9H", *offs) + body)
    for k in range(40):
        song = synth(rng)
        setup(0, song)
        calls = [("2975:0283", [0, mseg, 0x388], 0xFFFF), (STUB[5], [0, sseg], MASK[5])]
        if k % 3 == 0:
            calls.append((STUB[4], [rng.choice([0x10, 0x18, 0x30, 0x700, 0x1000])], MASK[4]))
        calls.append((STUB[10], [rng.choice([0, 1, 3])], MASK[10]))
        for t in range(60):
            calls.append(("MUSTICK:0000", [], 0))
            if t == 5 and k % 3 == 1:
                calls.append((STUB[4], [rng.choice([0x10, 0x14, 0x20, 0x1000])], MASK[4]))
            if t == 7 and k % 4 == 2:
                calls.append((STUB[3], [0x10], MASK[3]))
                calls.append((STUB[8], [rng.choice([30000, 60000])], 0))
            if t == 9 and k % 4 == 2:
                calls.append((STUB[7], [rng.choice([30000, 60000, 1000]), 1], 0))
        calls.append((STUB[13], [], MASK[13]))
        d.check_seq(calls, "künstliches Stück %d" % k)

    # 4. Dienstkette: Nachrichten, Antwort eines zweiten MUS beim Start, Austragen
    m2 = e.alloc(len(mod) + 0x20)
    for k in range(12):
        setup(0, songs[0])
        e.write(m2, 0, mod)
        calls = []
        if k % 2:  # zweites MUS (nicht eingebunden) beantwortet 0102h
            calls.append(("SERVICE:0000", [0, 0, 0, 0x0F21, m2, 0x12], 0))
            calls.append(("POKE:0000", [m2, 0x0264, rng.choice([0, 7])]))
        port = rng.choice([0x388, 0x388, 0, 0x220])
        calls.append(("2975:0283", [0, mseg, port], 0xFFFF))
        for _ in range(6):
            bx = rng.choice([0x100, 0x101, 0x102, 0x103, 0x104, 0x105, 0x8006, 0x8008, 0x800A, 0x8011])
            calls.append(("SERVICE:0000", [rng.choice([0, 1, 0x388]), bx, 0x55, rng.choice([0x388, 0x220]),
                                           mseg, 0x40], FULL))
        calls.append(("SERVICE:0000", [0, 0x8009, 0, 0, mseg, 0x057E], 0))  # Rückruf = Standard
        calls.append(("SERVICE:0000", [0, 1, 0, 0, mseg, 0x12], 0))         # austragen
        calls.append(("SERVICE:0000", [0x388, 0x102, 0, 0, 0, 0], FULL))
        d.check_seq(calls, "Dienstkette Fall %d" % k)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
