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
  --table  nur die Zuordnung „A B“ je Zeile
  --cpp N  Zuordnung der Operandenkonstanten ≥ 100h als C++-Array N (für
           src/engine/psm_dma_map.h); --extra HEX,… ergänzt Befehlsadressen (Einsprünge),
           --drop HEX,… lässt Offsets weg, die in B kein Gegenstück haben (Fehlzuordnung)
  --ranges Abschnitte gleicher Ausrichtung „A_von A_bis Versatz“ (B − A) als C++-Tabelle für
           den Port; ein Abschnitt endet vor dem nächsten abweichenden Block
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
    ap.add_argument("--imm", action="store_true",
                    help="gleiche Befehle mit abweichendem Unmittelbarwert (nicht in [...])")
    ap.add_argument("--table", action="store_true")
    ap.add_argument("--ranges", action="store_true")
    ap.add_argument("--extra", metavar="HEX,…",
                    help="mit --cpp: zusätzlich diese Befehlsadressen von A zuordnen")
    ap.add_argument("--drop", metavar="HEX,…",
                    help="mit --cpp: diese A-Offsets weglassen (kein Gegenstück in B)")
    ap.add_argument("--cpp", metavar="NAME",
                    help="Zuordnung der Operandenkonstanten ≥ 100h als C++-Array NAME (Mehrheit)")
    args = ap.parse_args()
    a, b = load(args.a), load(args.b)
    sm = difflib.SequenceMatcher(None, [x[1] for x in a], [x[1] for x in b], autojunk=False)
    amap = collections.defaultdict(collections.Counter)
    cmap = collections.defaultdict(collections.Counter)  # from operand constants only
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
                        cmap[ca][cb] += 1
                    continue
                if ca >= 0x100 or cb >= 0x100:
                    amap[ca][cb] += 1
                    cmap[ca][cb] += 1
                else:
                    values.append((x, y))
    if args.imm:
        brk = re.compile(r"\[[^\]]*\]")
        for tag, i1, i2, j1, j2 in sm.get_opcodes():
            if tag != "equal":
                continue
            for x, y in zip(a[i1:i2], b[j1:j2]):
                if x[1].startswith(("j", "call", "loop", "db ")):
                    continue
                ia = [int(v, 0) for v in NUM.findall(brk.sub("", x[3]))]
                ib = [int(v, 0) for v in NUM.findall(brk.sub("", y[3]))]
                if ia != ib:
                    print("%04X %-42s | %04X %s" % (x[0], x[3], y[0], y[3]))
        return
    if args.cpp:
        print("// generated: tools/re/modmap.py %s %s --cpp %s%s%s" % (
            args.a.split("/")[-1], args.b.split("/")[-1], args.cpp,
            " --extra " + args.extra if args.extra else "",
            " --drop " + args.drop if args.drop else ""))
        drop = {int(v, 16) for v in args.drop.split(",")} if args.drop else set()
        print("inline constexpr std::pair<std::uint16_t, std::uint16_t> %s[] = {" % args.cpp)
        # instruction addresses for entries/handlers that no operand names (--extra)
        extra = {int(v, 16) for v in args.extra.split(",")} if args.extra else set()
        for tag, i1, i2, j1, j2 in sm.get_opcodes():
            if tag == "equal":
                for x, y in zip(a[i1:i2], b[j1:j2]):
                    if x[0] in extra and x[0] not in cmap:
                        cmap[x[0]][y[0]] += 1
        missing = extra - set(cmap)
        if missing:
            raise SystemExit("--extra ohne Gegenstück: " + " ".join("%04X" % v for v in sorted(missing)))
        for k in sorted(cmap):
            if k > 0xFFFF or k < 0x100 or k in drop:
                continue
            (v, n), *rest = cmap[k].most_common()
            note = " // also " + ", ".join("%04X x%d" % kv for kv in rest) if rest else ""
            print("    {0x%04X, 0x%04X},%s" % (k, v, note))
        print("};")
        return
    if args.ranges:
        # equal blocks: A range [first, next A address) with constant delta; merged when
        # neighbouring blocks have the same delta
        segs = []
        for tag, i1, i2, j1, j2 in sm.get_opcodes():
            if tag != "equal":
                continue
            lo = a[i1][0]
            hi = a[i2][0] if i2 < len(a) else 0x10000
            d = (b[j1][0] - lo) & 0xFFFF
            if segs and segs[-1][2] == d and segs[-1][1] >= lo - 0x10:
                segs[-1][1] = hi
            else:
                segs.append([lo, hi, d])
        for lo, hi, d in segs:
            print("    {0x%04X, 0x%04X, 0x%04X}," % (lo, hi, d))
        return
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
