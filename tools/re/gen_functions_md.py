#!/usr/bin/env python3
"""docs/FUNCTIONS.md aus den Namensdateien re/symbols/<prog>.names.txt erzeugen.

Modulüberschriften kommen aus Kommentarzeilen der Form '# ---- Modul SSSS: Titel'.
Aufruf: tools/re/gen_functions_md.py > docs/FUNCTIONS.md
"""
import os
import re

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
PROGS = ["xp01", "xp00", "psmcfg4"]


def parse(path):
    modules = []
    cur = None
    for line in open(path, encoding="utf-8"):
        m = re.match(r"#\s*-+\s*(Modul[e]?\s+.*)", line)
        if m:
            cur = {"title": m.group(1).strip(), "notes": [], "rows": []}
            modules.append(cur)
            continue
        if line.startswith("#"):
            if cur is not None and not cur["rows"]:
                cur["notes"].append(line[1:].strip())
            continue
        if not line.strip() or cur is None:
            continue
        body, _, comment = line.partition("#")
        parts = body.split(None, 2)
        if len(parts) < 2:
            continue
        addr, name = parts[0], parts[1]
        proto = parts[2].strip() if len(parts) > 2 else ""
        cur["rows"].append((addr, name, proto, comment.strip()))
    return modules


def esc(s):
    return s.replace("|", "\\|")


def main():
    out = ["# Funktionen (generiert aus `re/symbols/*.names.txt`)", "",
           "Nicht von Hand bearbeiten: `tools/re/gen_functions_md.py > docs/FUNCTIONS.md`.",
           "Adressen: Ghidra-Konvention (Ladebasis 1000), siehe `docs/BINARY.md`.", ""]
    for prog in PROGS:
        path = os.path.join(ROOT, "re", "symbols", prog + ".names.txt")
        if not os.path.exists(path):
            continue
        mods = parse(path)
        total = sum(len(m["rows"]) for m in mods)
        out += ["## %s (%d Einträge)" % (prog.upper(), total), ""]
        for m in mods:
            out += ["### " + m["title"], ""]
            for n in m["notes"]:
                out.append(n)
            if m["notes"]:
                out.append("")
            out += ["| Adresse | Name | Prototyp | Bemerkung |", "|---|---|---|---|"]
            for addr, name, proto, comment in m["rows"]:
                out.append("| `%s` | `%s` | %s | %s |" % (
                    addr, name.lstrip("@"), "`%s`" % esc(proto) if proto else "", esc(comment)))
            out.append("")
    print("\n".join(out))


if __name__ == "__main__":
    main()
