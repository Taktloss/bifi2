#!/usr/bin/env python3
"""Differenztest XP01 3177:0040 tc_sprintf / 3177:0068 tc_vsprintf (Turbo-C-__VPRINTER 3122:0034,
__LONGTOA 3110:0007): zufällige Formate mit Flags, Breite/Genauigkeit (auch '*'), Größenangaben,
allen Ganzzahl-, Zeichen-, Zeichenketten-, Zeiger- und %n-Umwandlungen, ungültigen Angaben und
langen Literalen. Gleitkomma ist ausgenommen (in XP01 unbenutzt, Port bricht ab).
Aufruf: test_printf_vs_original.py [SEED] [ANZAHL] [ERSTER]"""
import random
import struct
import sys

from xp01diff import Xp01Diff

NEAR_STRS = [0x05D1, 0x05D8, 0x05FC, 0x0606, 0x18F0, 0]


def gen_spec(rng):
    """(spec text, [arg words])"""
    s = "%"
    args = []
    if rng.random() < 0.5:
        s += "".join(rng.choice(" +-#0") for _ in range(rng.randrange(1, 4)))
    r = rng.random()
    if r < 0.15:
        s += "*"
        args.append(rng.choice([0, 1, 3, 8, 12, 0xFFFF, 0xFFFD]))
    elif r < 0.5:
        s += str(rng.randrange(0, 14))
    if rng.random() < 0.35:
        s += "."
        r = rng.random()
        if r < 0.2:
            s += "*"
            args.append(rng.choice([0, 1, 2, 5, 0xFFFF]))
        elif r < 0.85:
            s += str(rng.randrange(0, 12))
    size = rng.choice(["", "", "", "l", "h", "N", "F", "L"])
    s += size
    conv = rng.choice("diouxXcsspnn" + "dux" * 2)
    if rng.random() < 0.04:
        conv = rng.choice("kyzqA\x01!$")  # ungültig: Rest wird wörtlich ausgegeben
        return s + conv, args, True
    s += conv
    far = size != "N"  # Large Model: Daten-Zeiger sind ohne N far (Flag 20h)
    if conv in "diouxX":
        args.append(rng.choice([0, 1, 7, 42, 0x7FFF, 0x8000, 0xFFFF, rng.getrandbits(16)]))
        if size == "l":
            args.append(rng.choice([0, 0xFFFF, 1, rng.getrandbits(16)]))
    elif conv == "c":
        args.append(rng.choice([0x41, 0x7A, 0x20, 0xE4, 0x3141]))
    elif conv == "s":
        if far:
            args += rng.choice([[0, 0], ["STR"], ["STR"]])
        else:
            args.append(rng.choice(NEAR_STRS))
    elif conv == "p":
        args.append(rng.getrandbits(16))
        if far:
            args.append(rng.getrandbits(16))
    elif conv == "n":
        args += ["NPTR"] if far else [0x2BE6 + 2 * rng.randrange(8)]
    return s, args, False


def main():
    rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 5)
    count = int(sys.argv[2]) if len(sys.argv) > 2 else 600
    first = int(sys.argv[3]) if len(sys.argv) > 3 else 0  # Fälle davor nur erzeugen, nicht prüfen
    d = Xp01Diff()
    e = d.emu
    seg = e.alloc(0x2000)
    strs = [b"Hallo", b"", b"Betrachte", b"x" * 30, b"\xe4\xf6\xfc ok"]
    for k, t in enumerate(strs):
        e.write(seg, 0x1000 + 0x40 * k, t + b"\0")
    for n in range(count):
        parts, args = [], []
        lit_budget = rng.choice([4, 10, 30, 70])
        for _ in range(rng.randrange(0, 5)):
            if rng.random() < 0.6:
                parts.append(bytes(rng.choice(b"abc XYZ:[]()%%\n") for _ in range(rng.randrange(0, 6))).replace(b"%", b"%%"))
            sp, a, bad = gen_spec(rng)
            parts.append(sp.encode("latin-1"))
            args += a
            if bad:
                parts.append(b" rest %d")
                break
        if rng.random() < 0.1:
            parts.insert(0, b"L" * rng.randrange(min(40, lit_budget), lit_budget + 9))
        fmt = b"".join(parts)
        if len(fmt) > 0x300:
            continue
        e.write(seg, 0x400, fmt + b"\0")
        words = []
        for a in args:
            if a == "STR":
                words += [0x1000 + 0x40 * rng.randrange(len(strs)), seg]
            elif a == "NPTR":
                words += [0x1800 + 2 * rng.randrange(8), seg]
            else:
                words.append(a)
        if rng.random() < 0.2:
            words.append(rng.getrandbits(16))  # überzählige Argumente
        vs = rng.random() < 0.2
        if n < first:
            continue
        e.write(seg, 0, b"\xCC" * 0x200)
        if vs:
            e.write(seg, 0x1C00, b"".join(struct.pack("<H", w) for w in words))
            d.check("3177:0068", [0, seg, 0x400, seg, 0x1C00, seg], "vsprintf %d %r %s" % (n, fmt, [hex(x) for x in words]))
        else:
            d.check("3177:0040", [0, seg, 0x400, seg] + words, "sprintf %d %r %s" % (n, fmt, [hex(x) for x in words]))
    sys.exit(d.report())


if __name__ == "__main__":
    main()
