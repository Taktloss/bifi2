#!/usr/bin/env python3
"""Differenztest DMA-Modul 3 (PSMDRV.DAT, SB16 stereo): Initialisierung und Abschluss samt
Anbindung 2975 (psm_dma_init/psm_dma_shutdown) und Dienstkette. Der Modulcode läuft im
Emulator auf der nachgebildeten Hardware (tests/re/pchw.py), der Port auf core/pchw.
Verglichen werden Speicher, Rückgaben und das Gerätelog (jeder Portzugriff, jede
Unterbrechung). Doku: docs/modules/dma.md, docs/modules/pchw.md."""
import os
import struct
import sys

from xp01diff import ROOT, Xp01Diff

def main():
    d = Xp01Diff()
    e = d.emu
    d.stub("29C8:1958", lambda: 1)  # timer_is_installed
    d.stub("29C8:184F", lambda: 7)  # timer_calibrate (Messwert DOSBox-X)
    uc = e.uc

    def tdrv(kind):
        from unicorn.x86_const import UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_ES

        def f():
            ax = uc.reg_read(UC_X86_REG_AX) if kind == 3 else 0
            d.devlog_add(kind, uc.reg_read(UC_X86_REG_ES), uc.reg_read(UC_X86_REG_BX), ax)
            return 0
        return f
    d.stub("29C8:11BE", tdrv(2))
    d.stub("29C8:10EE", tdrv(3))

    dma = open(os.path.join(ROOT, "re/private/extract/psmdrv/3.bin"), "rb").read()
    mus = open(os.path.join(ROOT, "re/private/extract/psmdrv/5.bin"), "rb").read()
    # Platz für das Modul an frei wählbarem Segment (u. a. kurz vor einer 64-KiB-Grenze)
    area = e.alloc(0x10000 + len(dma) + 0x100)
    near_page = ((area + 0x0FFF) & ~0x0FFF) + 0x0FD0  # CS·16 + 28Ah liegt jenseits FE00h
    dseg = area + 0x10
    museg = e.alloc(len(mus) + 0x40)
    d.enable_pchw(legacy_pit_cs=(museg,))
    snap = e.snapshot()

    def setup(seg=None, off=0):
        e.restore(snap)
        d.heap.init(0x3060, 0x6800)
        e.write(0, 0x3C, struct.pack("<HH", 0x000E, 0x0070))  # IRQ-7-Vektor wie unter DOSBox-X
        e.write(seg or dseg, off, dma)
        e.write(museg, 0, mus)

    init = lambda seg, off=0, port=0x220, dmach=1, voices=6: ("2975:0469", [off, seg, port, 7, dmach, voices], 0xFFFF)
    shut = ("2975:050B", [], 0)

    # 1. Einbinden an verschiedenen Stellen, Abschluss
    for seg, off in ((dseg, 0), (dseg, 4), (dseg, 0x23), (near_page, 0)):
        setup(seg, off)
        d.check_seq([init(seg, off), shut], "init/shutdown %04X:%X" % (seg, off))
    # 2. Argumente: DMA-Kanal, Stimmen, Port
    for dmach in (0, 3, 4):
        setup()
        d.check_seq([init(dseg, dmach=dmach), shut], "DMA-Kanal %d" % dmach)
    for voices in (0, 1, 8, 9, 0xFFFF):
        setup()
        d.check_seq([init(dseg, voices=voices), shut], "Stimmen %d" % voices)
    for port in (0, 0x210, 0x22C, 0x1F0):
        setup()
        d.check_seq([init(dseg, port=port), shut], "Port %X" % port)
    # 3. Zweimal einrichten (das zweite Mal schließt das erste ab), Abschluss ohne Einrichtung
    setup()
    d.check_seq([init(dseg), init(dseg, voices=3), shut, shut], "zweimal")
    setup()
    d.check_seq([shut], "nur Abschluss")
    # 4. Zusammen mit MUS (Reihenfolge wie sys_init und umgekehrt), Dienstkette
    setup()
    d.check_seq([("2975:0283", [0, museg, 0x388], 0xFFFF), init(dseg),
                 ("SERVICE:0000", [0, 0x8006, 5, 0, 0, 0], 0xFFFFFFFF),
                 ("SERVICE:0000", [0x220, 0x0202, 0, 0, 0, 0], 0xFFFFFFFF),
                 ("SERVICE:0000", [0x22C, 0x0206, 9, 0, 0, 0], 0xFFFFFFFF),
                 ("SERVICE:0000", [0x22C, 0x0204, 1, 0, 0, 0], 0xFFFFFFFF),
                 ("SERVICE:0000", [0x22C, 0x0204, 0, 0, 0, 0], 0xFFFFFFFF),
                 shut, ("2975:02D4", [], 0)], "MUS dann DMA")
    # DMA vor MUS (nicht die Reihenfolge von sys_init) ruft im MUS den Rückruf 27C8 – Schritt 3.
    # 5. Abschluss bei laufender Ausgabe (Zustand per POKE): Abfrage 0BD3 über die DMA-Zähler
    for flag in (0x00FF, 0x0001, 0x0080):
        for vh in (0x1E0B, 0x1E11):
            setup()
            d.check_seq([init(dseg), ("POKE:0000", [dseg, 0x1A32, flag]),
                         ("POKE:0000", [dseg, 0x1B26, vh]), shut],
                        "Abschluss laufend %04X/%04X" % (flag, vh))
    sys.exit(d.report())


if __name__ == "__main__":
    main()
