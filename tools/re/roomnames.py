#!/usr/bin/env python3
"""Namen für Raumhandler und Aktionshandler aus Raumtabelle (3181:0007) und Aktionstabellen
erzeugen (XP01). Ausgabe im Format von re/symbols/*.names.txt auf stdout.

Aufruf: tools/re/roomnames.py re/private/unpacked/xp01.unp.exe [vorhandene.names.txt]
Adressen, die in der optionalen Namensdatei schon benannt sind, werden ausgelassen.
Belege: Raumtabelle docs/STRUCTURES.md, Aktionstabellen docs/modules/actions.md.
"""
import struct
import sys

TABLE_SEG, TABLE_OFF, STRIDE, COUNT = 0x2181, 0x0007, 0x44, 0x5C
GLOBAL_ACTIONS = (0x2336, 0x0130)  # 3336:0130, Registrierung 1060:0326


def main():
    d = open(sys.argv[1], "rb").read()
    img = d[struct.unpack_from("<H", d, 8)[0] * 16:]

    def far(o):
        off, seg = struct.unpack_from("<HH", img, o)
        return seg, off

    names = {}
    used = set()
    known = set()
    if len(sys.argv) > 2:
        for line in open(sys.argv[2], encoding="utf-8"):
            if line[:4].strip() and line[4:5] == ":":
                known.add(line.split()[0].upper())

    def add(seg, off, name, comment):
        key = "%04X:%04X" % (seg + 0x1000, off)
        if key not in known:
            names.setdefault(key, (name, comment))

    def actions(seg, off, prefix, comment):
        a = seg * 16 + off
        i = 0
        while True:
            _, verb, mask, o1, o2, hoff, hseg = struct.unpack_from("<HHHhhHH", img, a + 14 * i)
            if mask == 0:
                break
            o1s = "std" if o1 == -1 else ("g%d" % -o1 if o1 < 0 else "o%d" % o1)
            nm = "%s_v%d_%s" % (prefix, verb, o1s) + ("_o%d" % o2 if o2 > 0 else "")
            if nm in used:
                nm += "_m%X" % mask
            used.add(nm)
            add(hseg, hoff, nm, "%s: Verb %d, Maske %04X, Objekt %d/%d" % (comment, verb, mask, o1, o2))
            i += 1

    shared = {}
    for n in range(COUNT):
        b = TABLE_SEG * 16 + TABLE_OFF + STRIDE * n
        art = struct.unpack_from("<H", img, b)[0]
        if art == 0:
            continue
        for fld, kind in ((0x2C, "main"), (0x38, "dialog_event"), (0x3C, "ani_event"), (0x40, "seq_event")):
            seg, off = far(b + fld)
            if seg or off:
                shared.setdefault((seg, off, kind), []).append(n)
        seg, off = far(b + 0x34)
        if seg or off:
            shared.setdefault((seg, off, "actions"), []).append(n)

    for (seg, off, kind), rooms in sorted(shared.items(), key=lambda x: x[1][0]):
        r = rooms[0]
        tag = "room%02d" % r if len(rooms) == 1 else "rooms%02d" % r
        cm = "Raum " + ",".join(str(x) for x in rooms[:8]) + ("…" if len(rooms) > 8 else "")
        if kind == "actions":
            actions(seg, off, tag + "_act", cm)
        else:
            add(seg, off, "%s_%s" % (tag, kind), cm + " (Raumtabelle)")
    actions(*GLOBAL_ACTIONS, "glob_act", "globale Aktionstabelle 3336:0130")

    print("# ---- Raum- und Aktionshandler, erzeugt mit tools/re/roomnames.py")
    for key in sorted(names):
        nm, cm = names[key]
        print("%s  %-28s # %s" % (key, nm, cm))


if __name__ == "__main__":
    main()
