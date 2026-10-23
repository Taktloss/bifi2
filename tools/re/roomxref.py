#!/usr/bin/env python3
"""Querverweise der Raummodule aus den segdis-Listings (re/private/asm/xp01/*.sd.asm).

Aufruf: tools/re/roomxref.py [SEG ...]   (Standard: alle Module 1FE3, 2117…27A9)
Ausgabe je Modul: gelesene/geschriebene Spielvariablen (DS:2B98…2BE5 als Index),
Dialogbäume (dlg_say & Co. mit Direktwert), Inventaränderungen (inv_add/remove/replace/has),
Anzahl rnd_range-Aufrufe. Nur Direktwerte werden erkannt; alles andere als „?“.
"""
import glob
import os
import re
import sys

ASM = os.path.join(os.path.dirname(__file__), "../../re/private/asm/xp01")
VAR_LO, VAR_HI = 0x2B98, 0x2BE5
CALLS = {
    "180C:164C": "say", "180C:169E": "sayq", "180C:185C": "say1", "180C:18B5": "say1rnd",
    "1751:090E": "inv+", "1751:099D": "inv-", "1751:0A43": "inv~", "1751:0ACD": "inv?",
}
LINE = re.compile(r"^([0-9A-F]{4}):([0-9A-F]{4})\s+[0-9a-f]+\s+(.*)$")


def parse(seg):
    path = os.path.join(ASM, seg + ".sd.asm")
    rd, wr, calls, rnd = set(), set(), [], 0
    pushes = []
    for line in open(path, encoding="utf-8", errors="replace"):
        m = LINE.match(line.strip())
        if not m:
            continue
        ins = m.group(3)
        for a in re.findall(r"\[0x([0-9a-f]+)\]", ins):
            v = int(a, 16)
            if VAR_LO <= v <= VAR_HI:
                op = ins.split()[0]
                dst = ins.split(None, 1)[1].split(",")[0] if "," in ins else ""
                if op in ("mov", "inc", "dec", "add", "sub", "or", "and", "xor") and "[0x%x]" % v in dst:
                    wr.add(v - VAR_LO)
                    if op != "mov":
                        rd.add(v - VAR_LO)
                else:
                    rd.add(v - VAR_LO)
        pm = re.match(r"push (-?0x[0-9a-f]+|-?\d+)$", ins)
        if pm:
            pushes.append(int(pm.group(1), 0))
        elif ins.startswith("push"):
            pushes.append(None)
        cm = re.search(r"; ([0-9A-F]{4}:[0-9A-F]{4})", ins)
        if ins.startswith("lcall") and cm:
            tgt = cm.group(1)
            if tgt == "303D:0024":
                rnd += 1
            elif tgt in CALLS:
                arg = pushes[-1] if pushes else None
                if tgt == "1751:0A43" and len(pushes) >= 2:
                    arg = (pushes[-1], pushes[-2])
                calls.append((CALLS[tgt], arg))
            pushes = []
        elif ins.startswith(("call", "ret", "jmp", "leave")):
            pushes = []
    return rd, wr, calls, rnd


def fmt(v):
    if v is None:
        return "?"
    if isinstance(v, tuple):
        return "%s→%s" % (fmt(v[0]), fmt(v[1]))
    return "%d" % v if v >= 0 else "~%d" % (~v)


def main():
    segs = sys.argv[1:] or ["1FE3"] + sorted(
        os.path.basename(p)[:4] for p in glob.glob(os.path.join(ASM, "2[1-7]*.sd.asm"))
        if "2117" <= os.path.basename(p)[:4] <= "27A9")
    for seg in segs:
        rd, wr, calls, rnd = parse(seg)
        print("== %s" % seg)
        print("   Var gelesen:     %s" % " ".join("%02X" % v for v in sorted(rd)))
        print("   Var geschrieben: %s" % " ".join("%02X" % v for v in sorted(wr)))
        by = {}
        for k, a in calls:
            by.setdefault(k, []).append(fmt(a))
        for k in sorted(by):
            print("   %-6s %s" % (k, " ".join(by[k])))
        if rnd:
            print("   rnd_range: %d" % rnd)


if __name__ == "__main__":
    main()
