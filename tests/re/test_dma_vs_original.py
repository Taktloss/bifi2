#!/usr/bin/env python3
"""Differenztest DMA-Modul 3 (PSMDRV.DAT, SB16 stereo; mit --module N Modul 1, 2 oder 4, Offsets
über src/engine/psm_dma_map.h): Initialisierung und Abschluss samt
Anbindung 2975 (psm_dma_init/psm_dma_shutdown) und Dienstkette. Der Modulcode läuft im
Emulator auf der nachgebildeten Hardware (tests/re/pchw.py), der Port auf core/pchw.
Verglichen werden Speicher, Rückgaben und das Gerätelog (jeder Portzugriff, jede
Unterbrechung). Mit --xp00 gegen XP00 (1AB4, Tonhüllen 1076). Doku: docs/modules/dma.md,
docs/modules/pchw.md."""
import os
import random
import re
import struct
import sys

from xp01diff import ROOT, Xp01Diff

sys.path.insert(0, os.path.join(ROOT, "tools", "extract"))
import plx  # noqa: E402

DMA = {i: "2975:%04X" % (0x03DC + 5 * i) for i in range(25)}  # Stubs der DMA-Einsprünge
BLOCK = 6927  # PIT-Takte je Puffer-IRQ: 128 Stereo-Werte bei 22050 Hz

# XP00 (--xp00): sound wrappers 1076 and the flags DS:0098/009E/009C (XP01 − 214h)
XP00_FN = {"1104:069C": "1076:065A", "1104:0798": "1076:0756", "1104:07E9": "1076:07A7",
           "1104:080B": "1076:07C9", "1104:0837": "1076:07F5"}
XP00_DS = {0x2AC: 0x98, 0x2B2: 0x9E, 0x2B0: 0x9C}
XP00 = "--xp00" in sys.argv
if XP00:
    sys.argv.remove("--xp00")


MODULE = 3
if "--module" in sys.argv:
    i = sys.argv.index("--module")
    MODULE = int(sys.argv[i + 1])
    del sys.argv[i:i + 2]


def load_map(n):
    """Offsets von Modul 3 → Modul n (dieselbe Tabelle wie der Port)."""
    if n == 3:
        return {}
    text = open(os.path.join(ROOT, "src/engine/psm_dma_map.h")).read()
    part = text.split("kDma3To%d[]" % n)[1].split("};")[0]
    return {int(a, 16): int(b, 16) for a, b in re.findall(r"\{0x([0-9A-F]{4}), 0x([0-9A-F]{4})\}", part)}


MAP = load_map(MODULE)


def O(off):
    """Offset im getesteten Modul zu einem Offset von Modul 3."""
    return off if MODULE == 3 or off < 0x100 else MAP[off]


def S(addr):
    return XP00_FN[addr] if XP00 else addr


def main():
    if XP00:
        from xp00diff import Xp00Diff
        d = Xp00Diff()
    else:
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

    dma = open(os.path.join(ROOT, "re/private/extract/psmdrv/%d.bin" % MODULE), "rb").read()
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
        d.heap.init(0x6800)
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
            d.check_seq([init(dseg), ("POKE:0000", [dseg, O(0x1A32), flag]),
                         ("POKE:0000", [dseg, O(0x1B26), O(vh)]), shut],
                        "Abschluss laufend %04X/%04X" % (flag, vh))
    output_tests(d, e, dma, mus, dseg, museg, area)
    sys.exit(d.report())


def output_tests(d, e, dma, mus, dseg, museg, area):
    """Schritt 3: Mischen, Puffer-IRQ, Geräusche, Musik-Samples (MDH), Lautstärke, Qualität."""
    rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 3)
    p2l = open(os.path.join(ROOT, "re/private/extract/PSMP2L.bin"), "rb").read()
    off, _, size = struct.unpack_from("<III", p2l, 0x10)  # Tabelle A: SM8
    sm8 = [plx.load(p2l, *struct.unpack_from("<III", p2l, off + 12 * i)) for i in range(size // 12)]
    plxs = [b for _, b in plx.entries(p2l)]
    heads = [b for _, b in plx.songs(p2l)]
    short = [i for i, b in enumerate(sm8) if len(b) < 2500]
    longer = [i for i, b in enumerate(sm8) if 2500 <= len(b) < 0x4000]
    sseg = e.alloc(0x4000)   # Geräusch (SM8) für Einsprung 17
    hseg = e.alloc(0x1000)   # Stückkopf MTCVTS (mit MDH ab +38h)
    pseg = e.alloc(max(len(b) for b in plxs) + 0x10)
    def need(h):
        return sum((len(sm8[n]) + 0x1F) & ~0xF for n in struct.unpack_from("<16H", h, 0x14)[::2] if n < len(sm8))
    aseg = e.alloc(max(need(h) for h in heads))  # die 8 Samples des Stücks
    ds = e.dgroup
    snap2 = e.snapshot()
    # Modulstapel des IRQ-Handlers (CS:068A abwärts) und gesichertes SS:SP (CS:0692): Inhalt
    # hängt von den Registern des unterbrochenen Codes ab – nicht verglichen.
    stack = (O(0x068A) - 0x2A, O(0x068A), O(0x0692), O(0x0692) + 4)
    d.skip_extra = [(dseg * 16 + stack[0], dseg * 16 + stack[1]), (dseg * 16 + stack[2], dseg * 16 + stack[3])]

    def setup(song=None, sfx=None):
        e.restore(snap2)
        d.heap.init(0x6800)
        e.write(0, 0x3C, struct.pack("<HH", 0x000E, 0x0070))
        e.write(dseg, 0, dma)
        e.write(museg, 0, mus)
        for o, v in ((0x2AC, 1), (0x2B2, 1), (0x2B0, 1)):  # Musik an, Treiber da, digital an
            e.write(ds, XP00_DS[o] if XP00 else o, struct.pack("<H", v))
        if sfx is not None:
            e.write(sseg, 0, sm8[sfx])
        if song is not None:
            h = bytearray(heads[song])
            nums = struct.unpack_from("<16H", h, 0x14)[::2]
            struct.pack_into("<HH", h, 0x10, 0, pseg)
            a = 0
            for k, n in enumerate(nums):
                if n < len(sm8):
                    e.write(aseg + (a >> 4), 0, sm8[n])
                    struct.pack_into("<HH", h, 0x14 + 4 * k, 0, aseg + (a >> 4))
                    a += (len(sm8[n]) + 0x1F) & ~0xF
                else:
                    struct.pack_into("<HH", h, 0x14 + 4 * k, 0, 0)
            struct.pack_into("<HH", h, 0x34, 0xFFFF, 0xFFFF)  # schon reloziert
            e.write(hseg, 0, bytes(h))
            e.write(pseg, 0, plxs[song])

    start = [("2975:0283", [0, museg, 0x388], 0xFFFF), ("2975:0469", [0, dseg, 0x220, 7, 1, 6], 0xFFFF),
             (DMA[22], [0x50], 0xFFFF)]
    shut = [(DMA[18], [1], 0xFFFF), ("2975:050B", [], 0), ("2975:02D4", [], 0)]
    tick = lambda n=1: ("HWTIME:0000", [(BLOCK * n) & 0xFFFF, (BLOCK * n) >> 16], 0)
    sfx = lambda reps=0: (DMA[17], [0, sseg, reps], 0xFFFF)

    # 6. Geräusche: kurze und lange Samples, Wiederholungen, bis die Ausgabe ausgelaufen ist
    for k in range(8):
        n = rng.choice(short if k % 2 == 0 else longer)
        reps = rng.choice([0, 0, 1, 3])
        setup(sfx=n)
        frames = (len(sm8[n]) - 10) * (reps + 1)
        blocks = frames * 22050 // 1192800 * struct.unpack_from("<H", sm8[n], 8)[0] // 128 + 6
        calls = start + [sfx(reps)] + [tick() for _ in range(min(blocks, 60))] + shut
        d.check_seq(calls, "Geräusch %d x%d" % (n, reps + 1))
    # 7. mehrere Geräusche gleichzeitig (mehr als Stimmen), Stopp, Lautstärke, Qualität
    for k in range(4):
        setup(sfx=rng.choice(short))
        calls = list(start)
        for _ in range(rng.randrange(2, 9)):
            calls.append(sfx(rng.choice([0, 1])))
            if rng.random() < 0.5:
                calls.append(tick())
        if k == 1:
            calls += [(DMA[22], [0x10], 0xFFFF), sfx(), tick()]
        if k == 2:
            calls += [(DMA[24], [0x46], 0xFFFF), tick(), sfx(), tick(), (DMA[24], [100], 0xFFFF), tick()]
        if k == 3:
            calls += [(DMA[18], [0], 0xFFFF), tick(2), sfx()]
        calls += [tick() for _ in range(40)] + shut
        d.check_seq(calls, "Geräusche gemischt %d" % k)
    # 7b. über die Hüllen snd_play_sfx/snd_stop_sfx (1104:080B/0837 bzw. 1076:07C9/07F5), auch NULL
    for k in range(3):
        setup(sfx=rng.choice(short))
        calls = list(start) + [(S("1104:080B"), [0, sseg, 0x1234, k], 0), tick(),
                               (S("1104:080B"), [0, 0, 0, 1], 0), tick(), (S("1104:080B"), [0, sseg, 0, 0], 0)]
        calls += [tick() for _ in range(10)] + [(S("1104:0837"), [], 0), tick(2)] + shut
        d.check_seq(calls, "Geräusch über Hülle %d" % k)
    # 8. Musik mit Sample-Teil: Stückstart, MUS-Takte mit Rückruf 27C8, Mischen, Blende, Ende
    for k in range(6):
        song = k * 2 % len(heads)
        setup(song=song, sfx=rng.choice(short))
        calls = list(start) + [(S("1104:069C"), [0, hseg, 0], 0)]
        for t in range(rng.randrange(40, 120)):
            calls.append(("MUSTICK:0000", [], 0))
            if t % 3 == 2:
                calls.append(tick())
            if t == 30 and k % 2:
                calls.append(sfx())
            if t == 60 and k % 3 == 0:
                calls.append((S("1104:0798"), [8], 0))  # Blende
        calls += [(S("1104:07E9"), [], 0)] + [tick() for _ in range(6)] + shut
        d.check_seq(calls, "Stück %d mit Samples" % song)
    # 9. Stückende (Vorspulen bis kurz davor: Ereignisse ohne Auslösung, Endebefehl 20h 00h),
    #    Blende einzelner Samples (MUS-Einsprung 2), fehlendes Sample, Stück ohne Samples
    mus_stub = lambda i: "2975:%04X" % (0x021C + 5 * i)
    for k in range(6):
        song = (k * 5 + 1) % len(heads)
        setup(song=song, sfx=rng.choice(short))
        n = max(r for r in plx.walk(plxs[song])["rows"] if r is not None)
        calls = list(start)
        if k == 2:
            calls.append(sfx(3))  # Ausgabe läuft schon beim Stückstart
        if k == 3:  # Sample 1 fehlt in der Tabelle
            calls.append(("POKE:0000", [hseg, 0x18, 0]))
            calls.append(("POKE:0000", [hseg, 0x1A, 0]))
        calls.append((S("1104:069C"), [0, hseg, 0], 0))
        if k != 4:
            calls.append((mus_stub(14), [max(1, n - rng.choice([2, 4, 8, 16])), 0], 0))
        for t in range(150):
            calls.append(("MUSTICK:0000", [], 0))
            if t % 3 == 2:
                calls.append(tick())
            if t == 20:
                calls.append((mus_stub(2), [rng.choice([0xFFFE, 0xFFFF, 0xFFFC]), rng.choice([0x40, 0x100, 0x101, 0x200])], 0xFFFF))
            if t == 40 and k == 4:
                calls.append((mus_stub(2), [0xFFFD, 0x80], 0xFFFF))
        calls += [tick() for _ in range(6)] + shut
        d.check_seq(calls, "Ende Stück %d, Fall %d" % (song, k))
    setup(song=0)
    calls = list(start) + [(S("1104:069C"), [0, pseg, 0], 0)]  # PLX ohne Sample-Teil
    calls += [("MUSTICK:0000", [], 0) for _ in range(20)] + [tick(2)] + shut
    d.check_seq(calls, "Stück ohne Samples")

    # 10. Qualität: alle Prozentwerte (Rundungsstellen), schnelle Samples (Verhältnis ≥ 2)
    setup(sfx=min(range(len(sm8)), key=lambda i: struct.unpack_from("<H", sm8[i], 8)[0]))
    calls = list(start) + [(DMA[24], [q], 0xFFFF) for q in list(range(0, 101)) + [150, 0]]
    calls += [sfx(1)] + [tick() for _ in range(30)] + [(DMA[24], [100], 0xFFFF)] + shut
    d.check_seq(calls, "Qualität")

    # 11. Direktausgabe: eine Stimme (CS:1622 = 2), Lautstärke 0 bzw. < 0 (+0A = lineare
    #     Adresse), Wiederholungen, Geräusch während laufender Direktausgabe, Wechsel zum Mischen
    for k in range(6):
        n = rng.choice(short if k % 2 else longer)
        setup(sfx=n, song=1 if k == 5 else None)
        voices = 1 if k in (0, 1, 4, 5) else 6
        calls = [start[0], ("2975:0469", [0, dseg, 0x220, 7, 1, voices], 0xFFFF), start[2]]
        if k == 2:
            calls.append(("POKE:0000", [sseg, 4, 0]))
        if k == 3:
            lin = sseg * 16 + 0x20
            calls += [("POKE:0000", [sseg, 4, 0xFF00]), ("POKE:0000", [sseg, 0x0A, lin & 0xFFFF]),
                      ("POKE:0000", [sseg, 0x0C, lin >> 16])]
        if k == 5:
            calls.append((S("1104:069C"), [0, hseg, 0], 0))
            calls += [("MUSTICK:0000", [], 0) for _ in range(10)]
        calls.append(sfx(rng.choice([0, 2])))
        for t in range(50):
            calls.append(tick())
            if t == 3 and k in (1, 4):
                calls.append(sfx(0))
            if k == 5 and t < 20:
                calls.append(("MUSTICK:0000", [], 0))
        calls += shut
        d.check_seq(calls, "Direkt %d (Sample %d, %d Stimmen)" % (k, n, voices))
    # 12. Sonderfälle: Nullzeiger, Direkt- und Mischausgabe im Wechsel, Periode > FFh, Stück
    #     mit nur einem vorhandenen Sample, Direktsample über eine 64-KiB-Grenze
    n = rng.choice(short)
    setup(sfx=n)
    calls = list(start) + [(DMA[17], [0, 0, 0], 0xFFFF), ("POKE:0000", [sseg, 4, 0]), sfx(1), tick(),
                           ("POKE:0000", [sseg, 4, 0x100]), sfx(0)] + [tick() for _ in range(40)] + shut
    d.check_seq(calls, "Direkt dann gemischt")
    setup(sfx=n)
    calls = list(start) + [("POKE:0000", [sseg, 4, 0]), ("POKE:0000", [sseg, 8, 0x120]), sfx(0)]
    calls += [tick() for _ in range(30)] + shut
    d.check_seq(calls, "Periode > FFh")
    setup(song=3)
    calls = list(start) + [("POKE:0000", [hseg, 0x18 + 2 * i, 0]) for i in range(14)]
    calls += [(S("1104:069C"), [0, hseg, 0], 0)]
    for t in range(90):
        calls.append(("MUSTICK:0000", [], 0))
        if t % 3 == 2:
            calls.append(tick())
    d.check_seq(calls + shut, "Stück mit einem Sample")
    # Der Bereich des Moduls (Teil 1) enthält eine 64-KiB-Grenze B: Sample kurz davor, das
    # Modul davor oder (wenn kein Platz) dahinter.
    b = (area * 16 + 0xFFFF) & ~0xFFFF
    for k, before in enumerate((0x30, 0x200, 0x1001)):
        n = rng.choice(longer)
        lin = b - before
        seg, o = lin >> 4, lin & 0xF
        mseg = dseg if lin >= dseg * 16 + len(dma) + 0x10 else (b + 0x3100) >> 4
        assert mseg * 16 + len(dma) <= area * 16 + 0x10000 + len(dma) + 0x100
        setup()
        e.write(mseg, 0, dma)
        e.write(seg, o, sm8[n])
        d.skip_extra = [(mseg * 16 + stack[0], mseg * 16 + stack[1]), (mseg * 16 + stack[2], mseg * 16 + stack[3])]
        calls = [start[0], ("2975:0469", [0, mseg, 0x220, 7, 1, 6], 0xFFFF), start[2],
                 ("POKE:0000", [seg, o + 4, 0]), (DMA[17], [o, seg, k], 0xFFFF)]
        calls += [tick() for _ in range(60)] + shut
        d.check_seq(calls, "Direkt über 64-KiB-Grenze %d" % k)


if __name__ == "__main__":
    main()
