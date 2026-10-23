#!/usr/bin/env python3
"""Funktionen zweier Programme über normalisierte Befehlsfolgen abgleichen.

Normalisierung: Mnemonics und Register bleiben, Konstanten (Immediates, Displacements,
Sprungziele, Segmentwerte) werden durch Platzhalter ersetzt. Gleiche Folge → sehr
wahrscheinlich dieselbe Quellfunktion (andere Datenadressen/Layout).

Aufruf:
  tools/re/funcmatch.py A.unp.exe A.functions.txt B.unp.exe B.functions.txt [--segments]
Ausgabe: je Funktion von A die passende(n) in B (exakt / Mehrdeutig / keine).
Mit --segments zusätzlich eine Segment-zu-Segment-Übersicht.
"""
import argparse
import collections
import hashlib
import re
import sys

from capstone import Cs, CS_ARCH_X86, CS_MODE_16

sys.path.insert(0, __import__("os").path.dirname(__file__))
from mz import MZ  # noqa: E402

NUM = re.compile(r"\b0x[0-9a-f]+\b|\b\d+\b")


def load_functions(path):
    funcs = []
    for line in open(path, encoding="utf-8"):
        if line.startswith("#") or not line.strip():
            continue
        parts = line.split()
        seg, off = (int(x, 16) for x in parts[0].split(":"))
        funcs.append((seg, off, int(parts[1]), parts[2]))
    return funcs


def signature(md, image, seg, off, size):
    lin = (seg - 0x1000) * 16 + off
    code = bytes(image[lin:lin + size])
    toks = []
    for ins in md.disasm(code, off):
        toks.append(ins.mnemonic + " " + NUM.sub("#", ins.op_str))
    return hashlib.sha1("\n".join(toks).encode()).hexdigest(), len(toks)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("a_exe")
    ap.add_argument("a_funcs")
    ap.add_argument("b_exe")
    ap.add_argument("b_funcs")
    ap.add_argument("--segments", action="store_true")
    ap.add_argument("--min-insns", type=int, default=4)
    a = ap.parse_args()

    md = Cs(CS_ARCH_X86, CS_MODE_16)
    sigs = {}
    for tag, exe, fl in (("A", a.a_exe, a.a_funcs), ("B", a.b_exe, a.b_funcs)):
        img = MZ(exe).image
        sigs[tag] = [(f, *signature(md, img, f[0], f[1], f[2])) for f in load_functions(fl)]

    by_sig = collections.defaultdict(list)
    for f, h, n in sigs["B"]:
        by_sig[h].append(f)

    seg_pairs = collections.Counter()
    seg_total = collections.Counter()
    matched = 0
    for f, h, n in sigs["A"]:
        seg_total[f[0]] += 1
        cands = by_sig.get(h, [])
        if n < a.min_insns:
            status = "kurz"
        elif len(cands) == 1:
            status = "exakt"
            matched += 1
            seg_pairs[(f[0], cands[0][0])] += 1
        elif cands:
            status = "mehrdeutig"
        else:
            status = "-"
        tgt = " ".join("%04X:%04X" % (c[0], c[1]) for c in cands[:4])
        print("%04X:%04X %5d %-24s %-10s %s" % (f[0], f[1], f[2], f[3], status, tgt))

    print("# %d von %d Funktionen exakt zugeordnet" % (matched, len(sigs["A"])))
    if a.segments:
        print("# Segment A -> Segment B (Anzahl exakt passender Funktionen / Funktionen in A)")
        for (sa, sb), c in sorted(seg_pairs.items()):
            print("%04X -> %04X  %3d / %3d" % (sa, sb, c, seg_total[sa]))


if __name__ == "__main__":
    main()
