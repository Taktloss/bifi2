#!/usr/bin/env python3
"""Kompakte Funktionsübersicht aus segdis-Listings (re/private/asm/<prog>/*.sd.asm).

Je Funktion (Einstieg E_/S_ bis zum nächsten Einstieg): Größe, Aufrufe (mit Namen),
Strings (über DGROUP-Stringtabelle), gelesene/geschriebene DS-Globals, ES-Segmentkonstanten,
Interrupts und Port-I/O.

Aufruf: tools/re/funcsum.py xp01 SEG [SEG ...]   (DGROUP-Segment aus --dgroup, Standard 350A)
"""
import argparse
import os
import re
import sys

sys.path.insert(0, os.path.dirname(__file__))
from mz import MZ  # noqa: E402
from strrefs import dgroup_strings, show  # noqa: E402

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
LINE = re.compile(r"^([0-9A-F]{4}):([0-9A-F]{4})  ([0-9a-f]+)\s+(\S+)\s*(.*)$")
MEM = re.compile(r"(?:(byte|word|dword) ptr )?(?:(\w\w):)?\[([^\]]+)\]")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("prog")
    ap.add_argument("segs", nargs="+")
    ap.add_argument("--dgroup", default="350A")
    a = ap.parse_args()

    dg = int(a.dgroup, 16)
    img = MZ(os.path.join(ROOT, "re/private/unpacked/%s.unp.exe" % a.prog)).image
    strs = dgroup_strings(img, (dg - 0x1000) * 16)
    names = {}
    for line in open(os.path.join(ROOT, "re/symbols/%s.names.txt" % a.prog), encoding="utf-8"):
        if line.startswith("#") or not line.strip():
            continue
        p = line.split()
        if ":" in p[0] and len(p) > 1 and p[1].startswith("@"):
            sg, of = p[0].split(":")
            if int(sg, 16) == dg:
                names[int(of, 16)] = p[1][1:]

    for seg in a.segs:
        path = os.path.join(ROOT, "re/private/asm/%s/%s.sd.asm" % (a.prog, seg.upper()))
        funcs = []
        cur = None
        for raw in open(path):
            raw = raw.rstrip("\n")
            if re.match(r"^[ES]_[0-9a-f]{4}:$", raw):
                cur = {"entry": raw[2:6], "lines": []}
                funcs.append(cur)
                continue
            if cur is not None and LINE.match(raw):
                cur["lines"].append(raw)
        for f in funcs:
            calls, sref, rd, wr, segc, misc = [], [], set(), set(), set(), set()
            n = 0
            for raw in f["lines"]:
                m = LINE.match(raw)
                mn, ops = m.group(4), m.group(5)
                if mn == "db":
                    continue
                n += 1
                note = ""
                if "    ;" in ops:
                    ops, note = ops.split("    ;", 1)
                    note = note.strip()
                if mn in ("lcall", "call") and note:
                    calls.append(note.split(" ", 1)[-1] if " " in note else note)
                elif mn in ("lcall", "call") and "ptr" in ops:
                    calls.append("*" + ops)
                elif mn == "call":
                    calls.append("near:" + ops)
                if note.startswith("Segment"):
                    segc.add(note.split()[1])
                if mn == "int":
                    misc.add("INT " + ops)
                if mn in ("in", "out"):
                    misc.add(mn + " " + ops)
                for imm in re.findall(r"\b0x([0-9a-f]+)\b", ops):
                    v = int(imm, 16)
                    if v >= 0x40 and v in strs and "[" not in ops:
                        sref.append(show(strs[v])[:40])
                for mm in MEM.finditer(ops):
                    sr, inner = mm.group(2), mm.group(3)
                    if sr in (None, "ds") and re.fullmatch(r"0x[0-9a-f]+", inner.strip()):
                        v = int(inner, 16)
                        label = names.get(v, "%04X" % v)
                        dst = ops.split(",")[0]
                        (wr if mm.group(0) in dst and mn in ("mov", "inc", "dec", "add", "sub", "or", "and", "xor", "pop", "not", "neg", "xchg") else rd).add(label)
            uniq = []
            for c in calls:
                if c not in uniq:
                    uniq.append(c)
            print("%s:%s n=%d" % (seg.upper(), f["entry"].upper(), n))
            if uniq:
                print("   calls: " + ", ".join(uniq[:24]) + (" …" if len(uniq) > 24 else ""))
            if sref:
                print("   str: " + " | ".join(dict.fromkeys(sref)))
            if wr:
                print("   wr: " + " ".join(sorted(wr)))
            if rd - wr:
                print("   rd: " + " ".join(sorted(rd - wr)))
            if segc:
                print("   seg: " + " ".join(sorted(segc)))
            if misc:
                print("   hw: " + " ".join(sorted(misc)))


if __name__ == "__main__":
    main()
