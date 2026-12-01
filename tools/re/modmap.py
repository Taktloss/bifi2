#!/usr/bin/env python3
"""Offsets zweier verwandter PSMDRV-Module zuordnen (z. B. DMA-Modul 3 → Modul 1/2/4).

Eingabe sind die lokalen Listings (re/private/asm/psmdrv/dmaN.asm, Format von segdis.py:
"1000:OOOO  bytes  befehl"). Die Befehlsfolgen werden mit normalisierten Konstanten
ausgerichtet (difflib); für jedes Paar gleicher Befehle werden die Konstanten paarweise
verglichen:
  - Konstanten ≥ 100h, die verschieden sind, gelten als Adressen: Zuordnung A → B.
  - Jede A-Adresse sollte genau ein Ziel haben, sonst „Widerspruch“ (meist Werte wie 100h
    oder vertauschte Befehle); --table nimmt dann das häufigste Ziel.
  - Kleinere abweichende Konstanten werden als „Wertabweichung“ gemeldet.
Nicht ausgerichtete Blöcke werden als abweichender Code gelistet.

Aufruf:
  tools/re/modmap.py A.asm B.asm [--code] [--table]
  --code   abweichende Codeblöcke mit Befehlen ausgeben
  --table  nur die Zuordnung „A B“ je Zeile (für den Port)
"""
import argparse
import collections
import difflib
import re

LINE = re.compile(r"([0-9A-F]{4}):([0-9A-F]{4})\s+([0-9a-f]+)\s+(.*)")
DATA = re.compile(r"([0-9A-F]{4}):([0-9A-F]{4})\s+db\s+(.*)")
NUM = re.compile(r"0x[0-9a-f]+|\b\d+\b")


def load(path):
    out = []
    for line in open(path, encoding="utf-8"):
        d = DATA.match(line)
        if d: # data bytes: compared as text, no constants
            out.append((int(d.group(2), 16), "db " + d.group(3).strip(), [], "db " + d.group(3).strip()))
            continue
        m = LINE.match(line)
        if not m:
            continue
        text = m.group(4).strip()
        consts = [int(x, 0) for x in NUM.findall(text)]
        out.append((int(m.group(2), 16), NUM.sub("#", text), consts, text))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("a")
    ap.add_argument("b")
    ap.add_argument("--code", action="store_true")
    ap.add_argument("--table", action="store_true")
    args = ap.parse_args()
    a, b = load(args.a), load(args.b)
    sm = difflib.SequenceMatcher(None, [x[1] for x in a], [x[1] for x in b], autojunk=False)
    amap = collections.defaultdict(collections.Counter)
    values = []
    blocks = []
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag != "equal":
            blocks.append((a[i1:i2], b[j1:j2]))
            continue
        for x, y in zip(a[i1:i2], b[j1:j2]):
            # the instruction's own address maps too (code offsets, jump targets)
            amap[x[0]][y[0]] += 1
            for ca, cb in zip(x[2], y[2]):
                if ca == cb:
                    if ca >= 0x100:
                        amap[ca][cb] += 1
                    continue
                if ca >= 0x100 or cb >= 0x100:
                    amap[ca][cb] += 1
                else:
                    values.append((x, y))
    if args.table:
        for k in sorted(amap):
            (v, n), *rest = amap[k].most_common()
            note = "  # auch " + ", ".join("%04X×%d" % kv for kv in rest) if rest else ""
            print("%04X %04X%s" % (k, v, note))
        return
    conflicts = {k: v for k, v in amap.items() if len(v) > 1}
    eq = sum(i2 - i1 for t, i1, i2, _, _ in sm.get_opcodes() if t == "equal")
    print("Befehle: A %d, B %d, gleich %d" % (len(a), len(b), eq))
    print("Zuordnungen: %d, Widersprüche: %d" % (len(amap), len(conflicts)))
    for k in sorted(conflicts):
        print("  Widerspruch %04X -> %s" % (k, ", ".join("%04X×%d" % kv for kv in conflicts[k].items())))
    print("Wertabweichungen (Konstanten < 100h) in gleichen Befehlen: %d" % len(values))
    for x, y in values:
        print("  %04X %-40s | %04X %s" % (x[0], x[3], y[0], y[3]))
    print("Abweichende Blöcke: %d" % len(blocks))
    for xa, xb in blocks:
        ra = "%04X-%04X" % (xa[0][0], xa[-1][0]) if xa else "-"
        rb = "%04X-%04X" % (xb[0][0], xb[-1][0]) if xb else "-"
        print("  A %s (%d)  B %s (%d)" % (ra, len(xa), rb, len(xb)))
        if args.code:
            for x in xa:
                print("      A %04X %s" % (x[0], x[3]))
            for y in xb:
                print("      B %04X %s" % (y[0], y[3]))


if __name__ == "__main__":
    main()
