#!/usr/bin/env python3
"""Zugriffe auf die Spielvariablen DS:2B98…2BE5 (XP01) mit umgebender Funktion auflisten.

Aufruf: tools/re/gamevars.py [--md] [VAR ...]   (VAR als Index 00…4D, Standard: alle)
  --md: Übersichtstabelle für docs/modules/gamevars.md statt Einzelzugriffen.
Quelle: segdis-Listings re/private/asm/xp01/*.sd.asm, Namen re/symbols/xp01.names.txt.
Ausgabe je Zugriff: Adresse, Funktion, Art (R lesen, W schreiben mit Wert, RW, P Adresse
übergeben), Befehl. Nur direkte Adressierung wird erkannt.
"""
import bisect
import glob
import os
import re
import sys

ROOT = os.path.join(os.path.dirname(__file__), "../..")
ASM = os.path.join(ROOT, "re/private/asm/xp01")
NAMES = os.path.join(ROOT, "re/symbols/xp01.names.txt")
VAR_LO, VAR_HI = 0x2B98, 0x2BE5
LINE = re.compile(r"^([0-9A-F]{4}):([0-9A-F]{4})\s+[0-9a-f]+\s+(.*)$")
WRITE_OPS = ("mov", "inc", "dec", "add", "sub", "or", "and", "xor", "not", "neg")


def load_names():
    funcs = {}
    for line in open(NAMES, encoding="utf-8"):
        m = re.match(r"^([0-9A-F]{4}):([0-9A-F]{4})\s+(\S+)", line)
        if m:
            funcs.setdefault(m.group(1), []).append((int(m.group(2), 16), m.group(3)))
    for v in funcs.values():
        v.sort()
    return funcs


def owner(funcs, seg, off):
    lst = funcs.get(seg, [])
    i = bisect.bisect_right([o for o, _ in lst], off) - 1
    return lst[i][1] if i >= 0 else "%s:?" % seg


def summary(hits):
    """Je Variable: Räume/Funktionen, geschriebene Werte, verglichene Werte, Zähler-Nutzung."""
    print("| Var | DS | Schreiber (Werte) | Leser (Vergleiche) | Art |")
    print("|---|---|---|---|---|")
    for idx in range(VAR_HI - VAR_LO + 1):
        rows = hits.get(idx, [])
        wr, rd, cmp_, kinds = set(), set(), set(), set()
        for fn, kind, ins in rows:
            short = fn.split("_act")[0].split("_main")[0].split("_dialog")[0]
            if kind.startswith("W=") or kind.startswith("RW"):
                wr.add("%s=%s" % (short, kind[2:] if kind.startswith("W=") else kind[3:]))
            elif kind == "P":
                if fn.startswith("savegame_"):
                    continue  # Kopie des ganzen Blocks
                if "19B6:15DB" in ins or "19B6:164D" in ins:
                    kinds.add("Dialogzähler")
                    wr.add(short + " (Zähler)")
                else:
                    kinds.add("Zeiger")
                    wr.add(short + " (Zeiger)")
            else:
                rd.add(short)
                m = re.search(r"cmp byte ptr \[0x[0-9a-f]+\], (\S+)", ins)
                if m:
                    cmp_.add(m.group(1))
                if "test" in ins:
                    kinds.add("Bits")
        if not rows:
            kinds.add("kein direkter Zugriff")
        print("| %02X | `%04X` | %s | %s%s | %s |" % (
            idx, VAR_LO + idx, ", ".join(sorted(wr)) or "–", ", ".join(sorted(rd)) or "–",
            " (%s)" % ", ".join(sorted(cmp_)) if cmp_ else "", ", ".join(sorted(kinds))))


def next_call(path, seg, off):
    """Befehl des nächsten Funktionsaufrufs nach seg:off (für übergebene Adressen)."""
    seen = False
    for line in open(path, encoding="utf-8", errors="replace"):
        m = LINE.match(line.strip())
        if not m:
            continue
        if not seen:
            seen = m.group(1) == seg and int(m.group(2), 16) == off
            continue
        if m.group(3).startswith("lcall") or m.group(3).startswith("call"):
            return m.group(3)
    return ""


def main():
    args = sys.argv[1:]
    md = "--md" in args
    args = [a for a in args if a != "--md"]
    want = {int(a, 16) for a in args} or None
    funcs = load_names()
    hits = {}
    for path in sorted(glob.glob(os.path.join(ASM, "*.sd.asm"))):
        for line in open(path, encoding="utf-8", errors="replace"):
            m = LINE.match(line.strip())
            if not m:
                continue
            seg, off, ins = m.group(1), int(m.group(2), 16), m.group(3)
            op = ins.split()[0]
            for a in re.findall(r"\b0x(2b[89a-f][0-9a-f])\b", ins):
                v = int(a, 16)
                if not VAR_LO <= v <= VAR_HI:
                    continue
                idx = v - VAR_LO
                if want is not None and idx not in want:
                    continue
                mem = "[0x%s]" % a in ins
                if not mem:
                    kind = "P"
                else:
                    dst = ins.split(None, 1)[1].split(",")[0] if " " in ins else ""
                    if op in WRITE_OPS and "[0x%s]" % a in dst:
                        if op == "mov":
                            val = ins.rsplit(",", 1)[1].strip()
                            kind = "W=" + val
                        else:
                            kind = "RW " + op
                    else:
                        kind = "R"
                width = "w" if "word ptr" in ins else "b"
                fn = owner(funcs, seg, off)
                if md:
                    if kind == "P":
                        ins = next_call(path, seg, off)
                    hits.setdefault(idx, []).append((fn, kind, ins))
                    continue
                hits.setdefault(idx, []).append(
                    "%s:%04X  %-30s %-10s %s %s" % (seg, off, fn, kind, width, ins))
    if md:
        summary(hits)
        return
    for idx in sorted(hits):
        print("== %02X DS:%04X" % (idx, VAR_LO + idx))
        for h in hits[idx]:
            print("   " + h)


if __name__ == "__main__":
    main()
