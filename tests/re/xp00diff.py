#!/usr/bin/env python3
"""Prüfstand für XP00: wie xp01diff.py (gleiche Klasse), mit XP00 geladen wie in DOSBox
(PSP 0814h, Abbild ab 0824h) und dem Port über `bifi_probe call00`.

    d = Xp00Diff()
    d.check("1D4F:0750", [0x20], "mem_alloc", 0xFFFFFFFF)
"""
from xp01diff import Prog, Xp01Diff

# Arenastart nach dem Turbo-C-Start, aus XP00 1000:007B…00AC: SS + SP/16 + _stklen/16 + 1 mit
# SS = 0F26h + 0824h, SP = 0200h (EXE-Kopf), _stklen DS:0094 = 2000h → 196Bh.
# Bestätigt im DOSBox-X-Lauf (2026-11-25, re/private/obs/xp00heap): DS:0089 = 196Bh, DS:007B = 0814h.
ARENA00 = 0x0F26 + 0x0824 + 0x20 + 0x200 + 1
# Zählerblock DS:13D6 (XP01 1CE8), 1/100-s-Zähler +0Eh
XP00 = Prog("xp00", 0x1DD7, (0x1D4F, 0x7B, 0x89, 0x8D), ARENA00, "1076:080C", "call00", 0x1AB4, 0x1B07, 0x13E4,
            (0x14EB, -2),
            # Zeichenfläche 19D4: nur ein Teil von XP01 2B72, andere Offsets (Zustand CS − 70h)
            (0x19D4, {0x0008: 0x000A, 0x0048: 0x004A, 0x0082: 0x0084, 0x010A: 0x010C,
                      0x0130: 0x0132, 0x020E: 0x01E0, 0x0224: 0x01F6, 0x02AC: 0x023C}),
            # Eingabe 1888 = XP01 2819 ab 00C0: DGROUP −216h/−90Ch, CS −C0h/−F0h
            (0x1888, 0x216, 0x90C, 0xC0, 0xF0),
            # P2L 147F = XP01 1E5C, jede Funktion 5 Byte tiefer
            (0x147F, 5),
            # Effekt-Hilfen 1248:039F…0459 = XP01 1B7E:04E2…059C
            (0x1248, 0x143),
            # Bildhilfen 1215:004C/009E = XP01 1DE4:004E/00A0
            (0x1215, 2))


class Xp00Diff(Xp01Diff):
    def __init__(self):
        super().__init__(XP00)
