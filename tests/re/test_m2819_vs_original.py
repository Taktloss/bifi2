#!/usr/bin/env python3
"""Differenztest XP01 2819 (Eingabe, Mauszeiger, Zonen, Tastatur) auf dem ganzen Speicher.

Maus über das INT-33h-Modell des Prüfstands (MOUSE-Aufrufe), Tastatur über echte IRQ-1-
Aufrufe (KEY: Scancode + BIOS-Wort, BIOS-Stub F000:0100). Zeigerformen, Bilder und
Hintergrundpuffer werden im Testspeicher aufgebaut.

Mit --xp00 gegen XP00 1888 (= 2819 ab 00C0; Adressen über Prog.addr/in_ds). Dort fehlen
cursor_set_pos 0000, key_translate 09A1 und zone_remove_checked 09B0; die Schritte mit den
XP01-Modulen 2C3C/1B7E entfallen."""
import random
import struct
import sys

from xp01diff import Xp01Diff, SCRATCH, MOUSE_HW

XP00 = "--xp00" in sys.argv
if XP00:
    sys.argv.remove("--xp00")


def main():
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 300
    rng = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 21)
    if XP00:
        from xp00diff import Xp00Diff
        d = Xp00Diff()
    else:
        d = Xp01Diff()
    e = d.emu
    ds = e.dgroup
    X = d.prog.in_ds  # XP01 DGROUP offset of the input module → this program
    # BIOS data area keyboard ring, mouse vector + hardware
    e.write(0x40, 0x1A, struct.pack("<HH", 0x1E, 0x1E))
    e.write(0x40, 0x80, struct.pack("<HH", 0x1E, 0x3E))
    e.write(0, 0xCC, struct.pack("<HH", 0x1234, 0xC000))
    e.write(SCRATCH, MOUSE_HW, struct.pack("<HhhH", 1, 0, 0, 0))
    e.write(0xA000, 0, bytes(rng.randrange(256) for _ in range(0x10000)))
    # frame images {w, h, kind != 0, 0, pixels}
    imgs = []
    blob = e.alloc(0x2000)
    off = 0
    for _ in range(6):
        w, h = rng.randrange(3, 20), rng.randrange(3, 20)
        px = bytes(0 if rng.random() < 0.3 else rng.randrange(1, 256) for _ in range(w * h))
        e.write(blob, off, struct.pack("<HHHH", w, h, 1, 0) + px)
        imgs.append(off)
        off += 8 + len(px) + 1
    ftab = e.alloc(64)
    e.write(ftab, 0, b"".join(struct.pack("<HH", o, blob) for o in imgs))

    def shape(flags):
        cnt = rng.randrange(1, 5)
        return (struct.pack("<HHhhHHHH", 0, ftab, rng.randrange(-6, 3), rng.randrange(-6, 3), flags,
                            rng.randrange(0, 6 - cnt + 1), rng.randrange(1, 6), cnt) +
                bytes(rng.randrange(1, 8) for _ in range(16)))

    game = e.alloc(0x100)
    flagset = [0, 0x20, 0x01, 0x02, 0x03, 0x04, 0x08, 0x0C, 0x10, 0x14, 0x90, 0x210, 0x2D, 0x23,
               0x120, 0x101, 0x30F, 0x1A3]
    e.write(game, 0, b"".join(shape(rng.choice(flagset)) for _ in range(8)))
    src = e.alloc(0x40)
    bg = e.alloc(0x400), e.alloc(0x400)
    zones = e.alloc(0x200)
    e.write(ds, X(0x454), struct.pack("<HH", 0, game))
    e.write(ds, X(0x45A), struct.pack("<HHHH", 0, bg[0], 0, bg[1]))
    e.write(ds, X(0x3D4), shape(0))            # built-in 0
    e.write(ds, X(0x3D4 + 0x40), shape(0x20))  # built-in 40h (wait shape)
    back = e.alloc(64000 + 16)  # engine buffer: descriptor {w, h, far pixels} + pixels
    e.write(back, 0, struct.pack("<HHHH", 320, 200, 8, back) + bytes(rng.randrange(256) for _ in range(64000)))
    if not XP00:
        e.write(ds, 0x1D24, struct.pack("<HH", 0, back))
    keymap = e.alloc(16)
    e.write(keymap, 0, bytes([0x47, 0x48, 0x49, 0x4B, 0x4D, 0x4F, 0x50, 0x51, 0x39, 0x1C, 0x2A, 0x36]))
    for i in range(16):  # zones {next, flags, shapes, x, y, w, h, code}
        fl = rng.choice([1, 1, 1, 0, 3])
        x, y = rng.randrange(0, 300), rng.randrange(0, 190)
        w, h = rng.randrange(5, 120), rng.randrange(5, 80)
        if fl & 2:
            w, h = (-w) & 0xFFFF, (-h) & 0xFFFF
        sh = rng.choice([0, 1, 2, 0x0201, 0x0300, 0x0405])
        e.write(zones, i * 0x14, struct.pack("<HHHHHHHHH", 0, 0, fl, sh, x, y, w, h, 0x30 + i))

    d.check_seq([("2819:0C80", [], 0xFFFF)], "init")
    d.check_seq([("2819:055F", [0, keymap], 0), ("2819:0AB0", [], 0xFFFF)], "show")
    keys = [(0x1E, 0x1E61), (0x1C, 0x1C0D), (0x01, 0x011B), (0x48, 0x4800), (0x48, 0x48E0),
            (0x3B, 0x3B00), (0x0E, 0x0E08), (0x39, 0x3920), (0x10, 0x1071), (0x47, 0x4700),
            (0x2A, 0), (0x1D, 0), (0x53, 0x5300), (0x5E, 0x5E00), (0x0F, 0x0F09)]
    for k in range(n):
        calls = []
        for _ in range(rng.randrange(1, 8)):
            op = rng.random()
            if op < 0.35:
                calls.append(("MOUSE:0000", [rng.randrange(-40, 41), rng.randrange(-30, 31),
                                             rng.choice([0, 0, 1, 2, 3])], 0))
                calls.append(("2819:0D10", [rng.choice([1, 1, 2, 5])], 0))
            elif op < 0.42:
                calls.append(("2819:0000", [rng.randrange(-20, 340), rng.randrange(-20, 220)], 0))
            elif op < 0.56:
                calls.append((rng.choice(["2819:01B0", "2819:01B0", "2819:01A2"]), [], 0xFFFF))
            elif op < 0.60:
                i = rng.randrange(16)
                op = rng.choice(["2819:0210", "2819:09B0"])
                calls.append((op, [i * 0x14, zones], 0xFFFF if op == "2819:09B0" else 0))
            elif op < 0.64:
                sc, word = rng.choice(keys)
                if rng.random() < 0.3:
                    sc |= 0x80
                calls.append(("KEY:0000", [sc, word], 0))
            elif op < 0.66:
                calls.append(("2819:0590", [rng.choice([-1, 0, 1])], 0xFFFF))
            elif op < 0.68:
                calls.append((rng.choice(["2819:0B02", "2819:0AB0", "2819:0B8A", "2819:0B9A"]), [], 0xFFFF))
            elif op < 0.71:
                calls.append(("2819:0B2A", [rng.randrange(0, 320), rng.randrange(0, 200),
                                            rng.randrange(1, 80), rng.randrange(1, 60)], 0xFFFF))
            elif op < 0.76:
                calls.append(("POKE:0000", [ds, X(0x3C6), rng.choice([0, 0x40, 0x80, 0xA0, 0xC0, 0xE0, 0x100])]))
                if rng.random() < 0.3:
                    calls.append(("2819:1297", [], 0))
            elif op < 0.79:
                s = shape(rng.choice(flagset))
                e.write(src, 0, s)
                dst = rng.choice([X(0x3D4), X(0x3D4 + 0x40)]) if rng.random() < 0.5 else None
                calls.append(("2819:0BE0", [0, src] + ([dst, ds] if dst else [rng.randrange(8) * 32, game]), 0))
            elif op < 0.83:
                calls.append((rng.choice(["2819:098D", "2819:0987", "2819:0843", "2819:07E9"]), [], 0xFFFF))
            elif op < 0.86:
                calls.append(("2819:09A1", [rng.choice([w for _, w in keys] + [rng.randrange(0x10000)])], 0xFFFF))
            elif op < 0.87:
                for _ in range(rng.randrange(0, 4)):
                    calls.append(("2C3C:2036", [rng.randrange(0, 300), rng.randrange(0, 190),
                                                rng.randrange(1, 60), rng.randrange(1, 40)], 0))
                calls.append(("1B7E:000E", [], 0))
                calls.append(("2C3C:1FA4", [], 0))
            elif op < 0.88:
                calls.append(("2819:0233", [rng.randrange(0, 3)], 0))
            elif op < 0.90:
                calls.append(("2819:15B1", [], 0))
            elif op < 0.92:
                calls.append(("2819:0847", [], 0))
            else:
                calls.append(("2819:0D10", [rng.choice([1, 3, 20, 60])], 0))
        if XP00:  # functions XP00 does not have (same random sequence as for XP01)
            calls = [c for c in calls if c[0] not in ("2819:0000", "2819:09A1", "2819:09B0")
                     and not c[0].startswith(("2C3C:", "1B7E:"))]
            if not calls:
                continue
        d.check_seq(calls, "%d" % k)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
