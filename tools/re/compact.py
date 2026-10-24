#!/usr/bin/env python3
"""segdis-Listing kompakt ausgeben (zum Lesen von Raummodulen): ohne Bytespalte, ohne
Rahmencode (nur mov bp,sp / enter / leave / nop; push bp, pop cx, add sp bleiben sichtbar,
weil sie auch Logik sein können), Funktionsnamen als Überschrift.

Aufruf: tools/re/compact.py SEG [START [END]]   (XP01, hex)
"""
import os
import re
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
SKIP = re.compile(r"^(mov bp, sp|leave|enter |nop)")
LINE = re.compile(r"^([0-9A-F]{4}):([0-9A-F]{4})\s+[0-9a-f]+\s+(.*)$")


def main():
    seg = sys.argv[1].upper()
    start = int(sys.argv[2], 16) if len(sys.argv) > 2 else 0
    end = int(sys.argv[3], 16) if len(sys.argv) > 3 else 0x10000
    names = {}
    for line in open(os.path.join(ROOT, "re/symbols/xp01.names.txt"), encoding="utf-8"):
        m = re.match(r"^%s:([0-9A-F]{4})\s+(\S+)" % seg, line)
        if m:
            names[int(m.group(1), 16)] = m.group(2)
    for line in open(os.path.join(ROOT, "re/private/asm/xp01/%s.sd.asm" % seg), encoding="utf-8"):
        m = LINE.match(line.rstrip())
        if not m:
            if line.startswith("%s:" % seg) and " db " in line:
                off = int(line[5:9], 16)
                if start <= off < end:
                    print("%04X  %s" % (off, line.split("db", 1)[1].strip()[:60]))
            continue
        off, ins = int(m.group(2), 16), m.group(3)
        if not start <= off < end:
            continue
        if off in names:
            print("## %s" % names[off])
        if SKIP.match(ins):
            continue
        ins = re.sub(r"lcall 0x[0-9a-f]+, 0x[0-9a-f]+\s+; ", "call ", ins)
        ins = re.sub(r"word ptr |byte ptr ", lambda t: "w" if t.group(0)[0] == "w" else "b", ins)
        print("%04X  %s" % (off, ins))


if __name__ == "__main__":
    main()
