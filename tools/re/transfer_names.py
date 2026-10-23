#!/usr/bin/env python3
"""Namen über exakte Funktionsübereinstimmung (funcmatch-Ausgabe) von einem Programm aufs andere übertragen.
Aufruf: tools/re/transfer_names.py MATCHFILE QUELL.names.txt > ZIEL.names.txt
MATCHFILE = Ausgabe von funcmatch.py ZIEL ... QUELLE ... (Spalte 1 = Ziel, letzte = Quelle)."""
import re, sys
names = {}
for line in open(sys.argv[2], encoding="utf-8"):
    if line.startswith("#") or not line.strip():
        continue
    body, _, com = line.partition("#")
    p = body.split(None, 2)
    if len(p) >= 2:
        names[p[0].upper()] = (p[1], p[2].strip() if len(p) > 2 else "", com.strip())
print("# Automatisch übertragen aus %s (exakte Befehlsfolge, tools/re/transfer_names.py)" % sys.argv[2])
print("# ---- Module (aus XP01 übertragen)")
for line in open(sys.argv[1]):
    m = re.match(r"([0-9A-F]{4}:[0-9A-F]{4})\s+\d+\s+\S+\s+exakt\s+([0-9A-F]{4}:[0-9A-F]{4})", line)
    if m and m.group(2) in names:
        n, proto, com = names[m.group(2)]
        print("%s  %-22s %s  # = XP01 %s%s" % (m.group(1), n, proto, m.group(2), ("; " + com) if com else ""))
