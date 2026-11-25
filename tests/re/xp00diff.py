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
XP00 = Prog("xp00", 0x1DD7, (0x1D4F, 0x7B, 0x89, 0x8D), ARENA00, "1076:080C", "call00")


class Xp00Diff(Xp01Diff):
    def __init__(self):
        super().__init__(XP00)
