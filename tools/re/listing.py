#!/usr/bin/env python3
"""Kommentiertes Disassembly eines XP01-Bereichs für die Raumanalyse.

listing.py SEG:OFF ANZAHL  (SEG = Ghidra-Segment, z. B. 207A:0000 120)
Ausgabe je Zeile: "OOOO  Befehl" (Offset im Ghidra-Segment); Fernaufrufe tragen
"; SSSS:OOOO Name" aus re/symbols/xp01.names.txt, Nahaufrufe ebenso im eigenen Segment.
Grundlage ist tools/re/mz.py (Image-Segmente = Ghidra − 1000h)."""
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
EXE = os.path.join(ROOT, "re/private/unpacked/xp01.unp.exe")


def names():
    n = {}
    for l in open(os.path.join(ROOT, "re/symbols/xp01.names.txt")):
        m = re.match(r"([0-9A-F]{4}):([0-9A-F]{4})\s+(\S+)", l)
        if m:
            n[(int(m.group(1), 16), int(m.group(2), 16))] = m.group(3)
    return n


def main():
    seg, off = (int(x, 16) for x in sys.argv[1].split(":"))
    count = sys.argv[2] if len(sys.argv) > 2 else "200"
    out = subprocess.run([sys.executable, os.path.join(ROOT, "tools/re/mz.py"), "dis", EXE,
                          "%04X:%04X" % (seg - 0x1000, off), count], capture_output=True, text=True, check=True).stdout
    nm = names()
    for l in out.splitlines():
        m = re.match(r"^[0-9A-F]{4}:([0-9A-F]{4})\s+\S+\s+(.*)$", l)
        if not m:
            continue
        text = m.group(2).strip()
        t = None
        c = re.search(r"lcall 0x([0-9a-f]+), (?:0x)?([0-9a-f]+)", text)
        if c:
            t = (int(c.group(1), 16) + 0x1000, int(c.group(2), 16))
        c = re.search(r"(?:^|\s)call 0x([0-9a-f]+)$", text)
        if c:
            t = (seg, int(c.group(1), 16))
        if t:
            text += " ; %04X:%04X %s" % (t[0], t[1], nm.get(t, "?"))
        print("%s  %s" % (m.group(1), text))


if __name__ == "__main__":
    main()
