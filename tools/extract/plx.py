#!/usr/bin/env python3
"""PLX-Musikstücke (Tabelle B) und MDH-Sampleteile (Tabelle C) aus PSMP2L.DAT prüfen.

Nachbildung des Spurinterpreters des MUS-Moduls (PSMDRV.DAT Modul 5, Timer-Handler 0A71,
Ereignisse 0890) und des MDH-Lesers im DMA-Modul (Modul 3, 27F2).
Doku: docs/modules/sound.md, docs/formats/psmp2l.md.

Aufruf: tools/extract/plx.py PSMP2L.bin [--dump N]
  PSMP2L.bin = entpackte Datei (rib.py). Ohne --dump: Statistik je Stück.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
import rib  # noqa: E402

CHANNELS = 9  # CS:0582 = 8 (UNVERIFIED für alle Kartentypen)


def load(d, o, stored, unpacked):
    blob = d[o:o + stored]
    if blob[:4] == rib.MAGIC:
        return rib.unpack_file(blob)
    if stored < unpacked:
        return rib.unpack_inplace(blob, unpacked)
    return blob


def entries(d):
    off, cnt, size = struct.unpack_from("<III", d, 0x10 + 12)  # Tabelle B
    for i in range(size // 12):
        yield i, load(d, *struct.unpack_from("<III", d, off + 12 * i))


def songs(d):
    """Tabelle C: Stückköpfe „MTCVTS“ (Eintrag {gesamt, offset, gespeichert, entpackt})."""
    off, cnt, size = struct.unpack_from("<III", d, 0x10 + 24)
    for i in range(size // 16):
        yield i, load(d, *struct.unpack_from("<III", d, off + 16 * i + 4))


def walk_mdh(m):
    """MDH-Block lesen wie DMA 27F2: liefert (Samplezahl, Endzeile, Auslösungen, Fehler)."""
    assert m[:4] == b"MDH\0", m[:4]
    si, n = struct.unpack_from("<HH", m, 6)
    t, trig = 1, 0  # Start: Rückruf 2 liefert Wartezeit 1
    while True:
        if si >= len(m):
            return n, t, trig, "Datenende ohne Endebefehl"
        e = m[si]
        si += 1
        if e & 0x80:
            if e & 0x40:
                t += ((e & 0x3F) << 8) | m[si]
                si += 1
            else:
                t += (e << 1) & 0x7E
            continue
        if e & 0x40:
            t += 1
        x = e & 0x3F
        if x == 0x20:
            c = m[si]
            return n, t, trig, None if c == 0 and si + 1 == len(m) else "Befehl %d an %X" % (c, si)
        if x > 0x20 or (x >> 2) >= n:
            return n, t, trig, "Ereignis %02X" % e
        trig += 1


def walk(song, dump=False):
    """Alle Spuren lesen; liefert (Kanäle, Zeilen je Kanal, Ereigniszähler, Fehler)."""
    assert song[:4] == b"PLX\0", song[:4]
    div, tempo = song[4], struct.unpack_from("<H", song, 5)[0]
    tracks = struct.unpack_from("<%dH" % CHANNELS, song, 7)
    stats = {"div": div, "tempo": tempo, "rows": [], "ev": {}, "err": [], "instr": set()}
    for k, t in enumerate(tracks):
        if not t:
            stats["rows"].append(None)
            continue
        si, row = t, 0
        while True:
            if si >= len(song):
                stats["err"].append((k, "Spur läuft über Datenende"))
                break
            e = song[si]
            si += 1
            if e == 0:
                break
            if e != 0x80:
                ok = True
                if e & 1:
                    ins = struct.unpack_from("<H", song, si)[0]
                    stats["instr"].add(ins)
                    si += 2
                if e & 2:
                    si += 1
                if e & 8:
                    si += 1
                elif e & 0x10:
                    si += 2
                rest = e & 0xC0
                if rest == 0x40:
                    si += 2
                elif rest:
                    ok = False
                stats["ev"][e] = stats["ev"].get(e, 0) + 1
                if not ok:
                    stats["err"].append((k, "Ereignis %02X → Spurende" % e))
                    break
            if dump:
                print("  k%d z%5d  %02X" % (k, row, e))
            row += song[si]
            si += 1
        stats["rows"].append(row)
    return stats


def main():
    d = open(sys.argv[1], "rb").read()
    want = int(sys.argv[3]) if len(sys.argv) > 3 and sys.argv[2] == "--dump" else None
    for i, song in entries(d):
        if want is not None and i != want:
            continue
        s = walk(song, dump=want is not None)
        bad = [x for x in s["instr"] if x + 12 > len(song)]
        print("Stück %2d: %6d Byte, Teiler %d, Tempo %5d, Zeilen %s, Instrumente %d%s%s" % (
            i, len(song), s["div"], s["tempo"],
            " ".join("-" if r is None else str(r) for r in s["rows"]), len(s["instr"]),
            ", Instrument außerhalb!" if bad else "",
            "".join(", k%d: %s" % e for e in s["err"])))
        if want is None:
            print("          Ereignisse: " + " ".join(
                "%02X×%d" % kv for kv in sorted(s["ev"].items())))
    if want is None:
        for i, h in songs(d):
            n, t, trig, err = walk_mdh(h[0x38:])
            print("MDH %2d: PLX %d, %d Samples, Ende Zeile %d, %d Auslösungen%s" % (
                i, struct.unpack_from("<I", h, 0x34)[0], n, t, trig, ", " + err if err else ""))


if __name__ == "__main__":
    main()
