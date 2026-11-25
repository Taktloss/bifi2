#!/usr/bin/env python3
"""Konstanten zweier befehlsgleicher Funktionen vergleichen (Ergänzung zu funcmatch.py).

Für jedes Paar aus der funcmatch-Ausgabe (Status „exakt“) werden die Befehle beider
Funktionen paarweise verglichen; jede abweichende Konstante (Displacement, Immediate,
Sprungziel, Segment) wird mit ihrer Differenz B − A ausgegeben. Damit lässt sich prüfen,
ob die Funktionen bis auf verschobene Datenadressen gleich sind.

Aufruf:
  tools/re/constdiff.py A.unp.exe B.unp.exe MATCH.txt [--summary]
MATCH.txt: Ausgabe von funcmatch.py (Spalten: Adresse Größe Name Status Gegenstück …).
"""
import argparse
import collections
import re
import sys

from capstone import Cs, CS_ARCH_X86, CS_MODE_16

sys.path.insert(0, __import__("os").path.dirname(__file__))
from mz import MZ  # noqa: E402

NUM = re.compile(r"0x[0-9a-f]+|\b\d+\b")


def insns(md, image, seg, off, size):
    lin = (seg - 0x1000) * 16 + off
    return list(md.disasm(bytes(image[lin:lin + size]), off))


def consts(i):
    text = "%s %s" % (i.mnemonic, i.op_str)
    return [int(x, 0) for x in NUM.findall(text)], NUM.sub("#", text)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("a")
    ap.add_argument("b")
    ap.add_argument("match")
    ap.add_argument("--summary", action="store_true", help="nur Differenzen je Segmentpaar zählen")
    args = ap.parse_args()
    ia, ib = MZ(args.a).image, MZ(args.b).image
    md = Cs(CS_ARCH_X86, CS_MODE_16)
    summary = collections.defaultdict(collections.Counter)
    for line in open(args.match, encoding="utf-8"):
        f = line.split()
        if len(f) < 5 or f[3] != "exakt":
            continue
        sa, oa = (int(x, 16) for x in f[0].split(":"))
        sb, ob = (int(x, 16) for x in f[4].split(":"))
        size = int(f[1])
        la, lb = insns(md, ia, sa, oa, size), insns(md, ib, sb, ob, size)
        diffs = []
        for x, y in zip(la, lb):
            cx, nx = consts(x)
            cy, ny = consts(y)
            if nx != ny:
                diffs.append("%04X: Befehl verschieden (%s | %s)" % (x.address, nx, ny))
                continue
            for vx, vy in zip(cx, cy):
                if vx != vy:
                    if x.mnemonic in ("call", "jmp") or x.mnemonic.startswith("j") or x.mnemonic.startswith("loop"):
                        d = (vy - y.address) - (vx - x.address)
                        if d == 0:
                            continue  # relative target, same distance
                        kind = "Ziel"
                    elif x.mnemonic == "lcall":
                        kind = "far"
                    else:
                        kind = "Wert"
                    delta = (vy - vx) & 0xFFFF
                    summary[(sa, sb)][(kind, delta)] += 1
                    diffs.append("%04X: %s %X -> %X (%+X)  %s %s" % (
                        x.address, kind, vx, vy, delta if delta < 0x8000 else delta - 0x10000, x.mnemonic, x.op_str))
        if not args.summary:
            print("%s = %s %s: %d Konstanten verschieden" % (f[0], f[4], f[2], len(diffs)))
            for d in diffs:
                print("    " + d)
    if args.summary:
        for (sa, sb), c in sorted(summary.items()):
            print("%04X -> %04X: %s" % (sa, sb, ", ".join(
                "%s %+X ×%d" % (k, d if d < 0x8000 else d - 0x10000, n) for (k, d), n in c.most_common())))


if __name__ == "__main__":
    main()
