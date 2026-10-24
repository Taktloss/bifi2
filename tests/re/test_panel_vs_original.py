#!/usr/bin/env python3
"""Differenztest XP01 Leiste: 173C panels_load/panels_palette, 1751 panel_*/inv_*/panel_text,
2EA0 Schrift (text_draw, text_width, char_width, sprite_recolor), 12AF:0217 – mit echten
Ressourcen (PANELS.DAT, Schrift aus CMBMOU.DAT wie in sys_init 1104:0348…041B). Ganzer
Speicher inkl. Rückpuffer und DAC wird verglichen."""
import random
import struct
import sys

from xp01diff import Xp01Diff, SCRATCH, MOUSE_HW


def setup(d, rng):
    e = d.emu
    ds = e.dgroup
    fi = e.alloc(0x80)
    ax, dx = e.call_far(e.seg(0x206F), 0x0092, [0, fi, 0x0B12, ds])
    cmb = (dx, ax)
    e.call_far(e.seg(0x10D7), 0x0147, [ax, dx])
    font_off, font_seg = struct.unpack("<HH", e.read(dx, ax + 0x3C, 4))
    cs = e.seg(0x2EA0)
    w6, w8 = struct.unpack("<HH", e.read(font_seg, font_off + 6, 4))
    e.write(cs, 0xF6A, struct.pack("<HHBBHH", w6, w8, 0x7E, 0xFF, font_off, font_seg))
    e.write(ds, 0x19E0, struct.pack("<HHHH", 0xF6A, cs, 0xD4, cs))
    e.write(ds, 0x2CEE, struct.pack("<HH", 0xD4, cs))
    back = e.alloc(64000 + 16)
    e.write(back, 0, struct.pack("<HHHH", 320, 200, 8, back) + bytes(rng.randrange(256) for _ in range(64000)))
    e.write(ds, 0x1D24, struct.pack("<HH", 0, back))
    e.write(cs, 0xD4, struct.pack("<HHHHHHHH", 0, 0, 320, 200, 320, 200, 8, back))
    e.write(0, 0xCC, struct.pack("<HH", 0x1234, 0xC000))  # mouse driver present
    e.write(SCRATCH, MOUSE_HW, struct.pack("<HhhH", 1, 0, 0, 0))
    return cmb


def main():
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 200
    rng = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 5)
    d = Xp01Diff()
    e = d.emu
    ds = e.dgroup
    setup(d, rng)
    strs = e.alloc(0x400)
    texts = [b"", b"Gehe zu", b"Nimm Bi-Fi", b"\x09Benutze\x0a Leiter mit \x0dTuer",
             b"X" * 80, b"Sehr langer Text, der nicht mehr in die Statuszeile passt, weil er zu breit ist",
             bytes(range(0x20, 0x7F)), bytes([0x81, 0x84, 0x94, 0x99, 0x9A, 0xE1, 0x01, 0x1F])]
    off = 0
    toff = []
    for t in texts:
        e.write(strs, off, t + b"\0")
        toff.append(off)
        off += len(t) + 1
    d.check_seq([("2819:0C80", [], 0xFFFF), ("173C:0007", [], 0), ("1751:000D", [], 0), ("1751:0067", [], 0)], "laden")
    items = list(range(1, 0x30))
    zseg = e.seg(0x330B)
    # own sprites for sprite_recolor: type 0 (raw) and packed with opcode 0Eh/04h/02h
    spr = e.alloc(0x200)
    e.write(spr, 0, struct.pack("<HHB3x", 7, 5, 0) + bytes(range(35)))
    pk = struct.pack("<HHB3x", 0x1203, 3, 1)
    pk += struct.pack("<BB", 0, 0x0E) + bytes([0, 2, 0, 2, 9, 9, 0, 1, 7])
    pk += struct.pack("<BB", 0, 0x04) + bytes(3)
    pk += struct.pack("<BB", 0, 0x02) + struct.pack("<BB", 0, 0x0A) + bytes([0, 1, 5, 2, 6, 6])
    pk += struct.pack("<BB", 0, 0x0C) + bytes([0, 0, 2, 1, 1]) + struct.pack("<BB", 0, 0)
    e.write(spr, 0x100, pk)
    for k in range(n):
        calls = []
        for _ in range(rng.randrange(1, 6)):
            op = rng.random()
            it = rng.choice(items)
            if op < 0.25:
                calls.append(("1751:090E", [it], 0xFFFF))
            elif op < 0.35:
                calls.append(("1751:099D", [it], 0xFFFF))
            elif op < 0.40:
                calls.append(("1751:0A43", [it, rng.choice(items)], 0))
            elif op < 0.45:
                calls.append(("1751:0A58", [it], 0xFFFF))
            elif op < 0.48:
                calls.append(("1751:0ACD", [it], 0xFFFF))
            elif op < 0.58:
                calls.append(("1751:0B06", [toff[rng.randrange(len(texts))], strs, rng.choice([0, 1, 2])], 0xFFFFFFFF))
            elif op < 0.66:
                fn = rng.choice(["1751:057D", "1751:05D6", "1751:0635", "1751:0655"])
                calls.append((fn, [rng.choice([1, 2, 4, 0x8000, 3, 0xFFFF])], 0))
            elif op < 0.70:
                calls.append(("1751:04A2", [], 0))
            elif op < 0.73:
                calls.append(("173C:012D", [rng.choice([0, 1])], 0))
            elif op < 0.76:
                calls.append(("1751:089B", [], 0xFFFF))
            elif op < 0.80:
                calls.append(("POKE:0000", [ds, 0x57A, rng.choice([0xFFFF, 0x100, 0x200, 0xFF, 0x81, 0x0A, 0x3C0])], 0))
            elif op < 0.85:
                calls.append(("2EA0:0F8F", [rng.randrange(-20, 320), rng.randrange(-10, 200),
                                            toff[rng.randrange(len(texts))], strs], 0))
            elif op < 0.88:
                calls.append(("2EA0:100D", [toff[rng.randrange(len(texts))], strs], 0xFFFF))
                calls.append(("2EA0:1062", [rng.randrange(256)], 0xFFFF))
            elif op < 0.90:
                calls.append(("POKE:0000", [e.seg(0x2EA0), 0xF6E, rng.randrange(0x10000)], 0))
            elif op < 0.93:
                z = rng.choice([0, rng.randrange(0x11)])
                calls.append(("POKE:0000", [ds, 0x19B8, z * 0x12]))
                calls.append(("POKE:0000", [ds, 0x19BA, zseg if z else 0]))
                if z and rng.random() < 0.5:
                    calls.append(("POKE:0000", [zseg, z * 0x12 + 0x10, rng.choice([0x100, 0x101, 0x113, 0x114, 0x11D, 0x11E, 0x125, 0x126, 0xFFFF])]))
                if rng.random() < 0.7:
                    calls.append(("POKE:0000", [ds, 0x57E, 0]))
                    calls.append(("POKE:0000", [ds, 0x582, 0]))
                calls.append(("1751:089B", [], 0xFFFF))
            elif op < 0.94:
                ev = rng.choice([0xFFFF, 0xFFFF, 5, 6, 7, 0, 3, 8])
                if ev == 0xFFFF:
                    code = rng.choice([ord(c) for c in "0123456789BQWbqwx"] + [0x106, 0x106])
                else:
                    code = rng.choice([0xFF, 0x100, 0x105, 0x113, 0x114, 0x115, 0x116, 0x118, 0x11E, 0x121, 0x125, 0x126])
                z = rng.choice([0, rng.randrange(1, 0x11)])
                calls.append(("POKE:0000", [ds, 0x19B8, z * 0x12]))
                calls.append(("POKE:0000", [ds, 0x19BA, zseg if z else 0]))
                calls.append(("POKE:0000", [ds, 0x19A6, ev]))
                calls.append(("POKE:0000", [ds, 0x19AA, code]))
                if rng.random() < 0.7:
                    calls.append(("POKE:0000", [ds, 0x57E, 0]))
                    calls.append(("POKE:0000", [ds, 0x582, 0]))
                calls.append(("1751:0673", [], 0xFFFF))
            elif op < 0.95:
                calls.append(("2EA0:1175", [rng.choice([0, 0x100]), spr, rng.randrange(256)], 0))
            elif op < 0.98:
                calls.append(("1751:0B06", [toff[3], strs, rng.choice([0, 1, 2])], 0xFFFFFFFF))
            calls.append(("1751:0067", [], 0))
        d.check_seq(calls, "%d" % k)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
