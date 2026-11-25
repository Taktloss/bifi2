#!/usr/bin/env python3
"""Differenztest der gemeinsamen Bildschirmhilfen des Effektmoduls (XP01 1B7E, mit --xp00 XP00
1248 = 1B7E − 143h): screen_reset 04E2, clip_reset_full 053C, text_draw_centered 0570,
text_draw_centered_xy 059C. Schrift und Palette aus der echten CMBMOU.DAT, eingerichtet wie im
Systemstart (Datei laden, reloc_offset_list, Schriftzustand aus cmb+3Ch, Sprite-Ziel). Ganzer
Speicher samt DAC wird verglichen."""
import random
import struct
import sys

from xp01diff import Xp01Diff


def main():
    xp00 = "--xp00" in sys.argv
    if xp00:
        from xp00diff import Xp00Diff
        d = Xp00Diff()
    else:
        d = Xp01Diff()
    rng = random.Random(11)
    e = d.emu
    ds = e.dgroup
    sh = 0x912 if xp00 else 0  # DGROUP block configuration/CMBMOU (docs/modules/xp00.md)

    def orig(a, args):
        seg, off = (int(x, 16) for x in d.prog.addr(a).split(":"))
        return e.call_far(e.seg(seg), off, args)

    # CMBMOU.DAT as in the system start: file_load (fileinfo {name, +51 size, +55 max, +59 buffer})
    fi = e.alloc(0x60)
    e.write(fi, 0, b"RESOURCE\\CMBMOU.DAT\0")
    e.write(fi, 0x55, struct.pack("<II", 0, 0))
    orig("1076:0A71" if xp00 else "1104:0AE4", [0, fi])
    coff, cseg = struct.unpack("<HH", e.read(fi, 0x59, 4))
    orig("10D7:0147" if not xp00 else "11E8:0143", [coff, cseg])
    # font state (2EA0:108C) from cmb+3Ch, sprite target (2EA0:0E1E)
    fax, fdx = orig("2EA0:108C", [])
    tax, tdx = orig("2EA0:0E1E", [])
    font_off, font_seg = struct.unpack("<HH", e.read(cseg, coff + 0x3C, 4))
    w6, w8 = struct.unpack("<HH", e.read(font_seg, font_off + 6, 4))
    e.write(fdx, fax, struct.pack("<HHBBHH", w6, w8, 0x7E, 0xFF, font_off, font_seg))
    e.write(ds, 0x19E0 - sh, struct.pack("<HHHH", fax, fdx, tax, tdx))
    e.write(ds, 0x19DC - sh, struct.pack("<HH", coff, cseg))
    e.write(tdx, tax, struct.pack("<8H", 0, 0, 320, 200, 320, 200, 0, 0xA000))

    strs = e.alloc(0x200)
    texts = [b"", b"Erster Punkt", b"Zweiter Punkt", b"X" * 60, bytes(range(0x20, 0x7F)),
             b"\x81\x84\x94\x99\x9a\xe1"]
    toff, off = [], 0
    for t in texts:
        e.write(strs, off, t + b"\0")
        toff.append(off)
        off += len(t) + 1

    def scramble():
        e.write(0xA000, 0, bytes(rng.randrange(256) for _ in range(64000)))
        e.write(tdx, tax, struct.pack("<8H", *(rng.randrange(0x10000) for _ in range(6)), 0, 0xA000))

    for k in range(3):
        scramble()
        d.check("1B7E:04E2", [], "screen_reset %d" % k, 0)
        scramble()
        d.check("1B7E:053C", [], "clip_reset_full %d" % k, 0)
    d.check("1B7E:053C", [], "clip_reset_full", 0)
    for k in range(40):
        fn = rng.choice(["1B7E:0570", "1B7E:059C"])
        x, y = rng.choice([(0xA0, 0x9A + 0x0F * rng.randrange(3)), (rng.randrange(-40, 360), rng.randrange(-20, 210))])
        i = rng.randrange(len(texts))
        d.check(fn, [x & 0xFFFF, y & 0xFFFF, toff[i], strs], "%s %r bei %d,%d" % (fn, texts[i][:12], x, y), 0)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
