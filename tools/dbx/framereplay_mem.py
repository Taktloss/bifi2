#!/usr/bin/env python3
"""Speicher- und Pixelvergleich an den Speicherabbildern einer Bildaufzeichnung
(docs/TESTING.md, Abschnitt 5).

Aufruf: tools/dbx/framereplay_mem.py OUT [--bin build-release/bifi2] [--data ORDNER] [--keep DIR]

OUT ist ein Ordner von framelog.py, aufgenommen mit `--snap N …` (OUT/snapN.bin: 1 MB
DOS-Speicher am Anfang von Bild N). Der Port spielt OUT/frames.bin nach (mit OUT/force.txt,
falls vorhanden) und schreibt an denselben Bildern sein Abbild (BIFI_FRAMELOG_SNAP). Verglichen
werden je Bild:
  Puffer   Bildpuffer der Engine (far-Zeiger DS:1D24, Pixel ab +8, 320×200) – das ganze Bild
           ohne Mauszeiger; muss gleich sein.
  VGA      A000:0000, 64000 Byte. Im Original weicht VGA nur im Kästchen um den Mauszeiger
           (DS:19AC/19AE) vom Puffer ab. Unterschiede werden eingeteilt in: Zeiger des
           Originals (im Kästchen), Zeigerreste des Ports (dort weicht VGA des Ports vom eigenen
           Puffer ab) und Rest (muss 0 sein).
  Palette  DAC (256 × RGB, 6 Bit) hinter dem 1-MB-Abbild, falls beide Seiten sie haben
           (DOSBox-X-Patch seit 2026-12-08, Port: BIFI_FRAMELOG_SNAP); muss gleich sein.
  Speicher 0824:0000 (Programmabbild) bis 9FFF:000F ohne DGROUP (die übernimmt der Port jedes
           Bild vom Original). Bekannte, gewollte Abweichungen (KNOWN) werden einzeln gezählt;
           alles andere ist ein Befund.
"""
import argparse
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile

PSP = 0x0814
IMAGE = (PSP + 0x10) * 16            # lineare Adresse von Ghidra 1000:0000
DS = (PSP + 0x10 + 0x250A) * 16      # DGROUP (Ghidra 350A)
DGROUP_SIZE = 0x3030
VGA = 0xA0000


def g(seg, off):
    """Ghidra-Adresse SSSS:OOOO (XP01, entpackt) → lineare Adresse im Abbild."""
    return IMAGE + (seg - 0x1000) * 16 + off


# Bekannte Abweichungen: (Name, Anfang, Ende) – lineare Adressen, Ende exklusiv. Belege in
# docs/TESTING.md Abschnitt 5 (Speichervergleich).
def known(arena):
    return [
        ("Startup: gesicherte DS/Vektoren (1000:01C6, 0377)", g(0x1000, 0x01C0), g(0x1000, 0x0380)),
        ("Eingabe: gesicherter INT-9-Vektor (2819:0450)", g(0x2819, 0x0450), g(0x2819, 0x0454)),
        ("Tontreiber-Sprungtabelle (2975:030C)", g(0x2975, 0x0300), g(0x2975, 0x0350)),
        ("Timerkern 29C8 (VirtualPit, Vektoren, Selbständerung)", g(0x29C8, 0x0000), g(0x29C8, 0x1800)),
        ("Clip-Zwischenwerte 2EA0:00C2…00D3", g(0x2EA0, 0x00C2), g(0x2EA0, 0x00D4)),
        # Tastaturring: der Port bedient Tasten beim Nachspielen aus der Aufzeichnung (Kennung 0Ah)
        ("Eingabe: Tastaturring 2819:06D0…0713", g(0x2819, 0x06D0), g(0x2819, 0x0714)),
        # savegame_write: BIOS-Ticks 0000:046C (+0A/+0C) und daraus geseedete Prüfsummen (+0E…+13)
        ("Spielstandpuffer: BIOS-Ticks und Prüfsummen 3374:000A…0013", g(0x3374, 0x000A), g(0x3374, 0x0014)),
        # maze_compute_dirs kopiert ein unbelegtes Stapelbyte mit (Original), Raum 91 ist keine Zelle
        ("Labyrinth: unbelegtes Stapelbyte 3446:0BA3", g(0x3446, 0x0BA3), g(0x3446, 0x0BA4)),
        ("Ctrl-Break/Fehler-Hooks, gesicherte Vektoren (2FB8:00F2…0101)", g(0x2FB8, 0x00F0), g(0x2FB8, 0x0110)),
        ("Programmstapel (DGROUP-Ende bis Arena)", DS + DGROUP_SIZE, arena * 16),
        ("DOS: Kettenglied von DOSBox (9FFF:0000, Kennung M, Name SC)", 0x9FFF0, VGA),
    ]


def snaps(out):
    return sorted(int(m.group(1)) for m in (re.match(r"snap(\d+)\.bin$", x) for x in os.listdir(out)) if m)


def run_port(a, out, frames, snapdir, user):
    env = dict(os.environ, XDG_DATA_HOME=user, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy",
               BIFI_FRAMELOG=os.path.join(out, "frames.bin"),
               BIFI_FRAMELOG_SNAP=",".join("%d:%s" % (n, os.path.join(snapdir, "p%d.bin" % n)) for n in frames))
    force = os.path.join(out, "force.txt")
    if os.path.exists(force):
        env["BIFI_FRAMELOG_FORCE"] = open(force).read().strip()
    p = subprocess.run([a.bin, "--data", a.data, "--engine", "--shot", os.path.join(user, "end.bmp"), "--frame", "end"],
                       env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
    return p.stdout


def heap_blocks(m, arena):
    """Blöcke der Arena (docs/modules/heap.md): Liste (Kopfsegment, Größe in Paragraphen)."""
    seg, res = arena, []
    for _ in range(4096):
        tag, size = m[seg * 16 + 0xA], struct.unpack_from("<H", m, seg * 16 + 0xE)[0]
        if tag == 0x55 or size == 0:
            break
        res.append((seg, size))
        seg += size
    return res


def compare(n, o, p, stats, findings):
    arena = struct.unpack_from("<H", o, DS + 0x7D)[0]
    off, seg = struct.unpack_from("<HH", o, DS + 0x1D24)
    buf = seg * 16 + off + 8
    d_buf = sum(1 for i in range(64000) if o[buf + i] != p[buf + i])
    # VGA
    cx, cy = struct.unpack_from("<2h", o, DS + 0x19AC)
    cursor = rest = junk = 0
    for i in range(64000):
        if o[VGA + i] == p[VGA + i]:
            continue
        x, y = i % 320, i // 320
        if o[VGA + i] != o[buf + i] and abs(x - cx) < 32 and abs(y - cy) < 32:
            cursor += 1
        elif p[VGA + i] != p[buf + i]:
            junk += 1
        else:
            rest += 1
    # Speicher außerhalb DGROUP. Zeigerpuffer und Rückruf-Stapel liegen auf dem Heap.
    regions = known(arena)
    for o_ in (0x45A, 0x45E):
        poff, pseg = struct.unpack_from("<HH", o, DS + o_)
        regions.append(("Zeigerpuffer (DS:%04X)" % o_, pseg * 16 + poff, pseg * 16 + poff + 0x17E))
    # Rückruf-Stapel des Timers: sys_init xalloc(7D0h) (docs/modules/sysinit.md Schritt 10),
    # Block mit (7D0h + 15h) >> 4 = 7Eh Paragraphen; der Port nutzt ihn nicht.
    for bseg, bsize in heap_blocks(o, arena):
        if bsize == 0x7E:
            regions.append(("Rückruf-Stapel des Timers (Heapblock %04X)" % bseg, (bseg + 1) * 16,
                            (bseg + bsize) * 16))
            break
    i, end = IMAGE, VGA
    while i < end:
        if DS <= i < DS + DGROUP_SIZE:
            i = DS + DGROUP_SIZE
            continue
        if o[i] != p[i]:
            name = next((r[0] for r in regions if r[1] <= i < r[2]), None)
            if name:
                stats[name] = stats.get(name, 0) + 1
                i = next(r[2] for r in regions if r[0] == name)
                continue
            j = i
            while j < end and j - i < 256 and o[j] != p[j]:
                j += 1
            findings.append((n, i, j))
            i = j
            continue
        i += 1
    pal = None
    if len(o) >= 0x100000 + 768 and len(p) >= 0x100000 + 768:
        pal = sum(1 for i in range(256) if o[0x100000 + 3 * i:0x100000 + 3 * i + 3] != p[0x100000 + 3 * i:0x100000 + 3 * i + 3])
    return d_buf, cursor, junk, rest, pal


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("--bin", default="build-release/bifi2")
    ap.add_argument("--data", default="Bi-Fi 2 - Action in Hollywood")
    ap.add_argument("--keep", help="Abbilder des Ports hier ablegen statt in einem Zeitordner")
    a = ap.parse_args()
    out = os.path.abspath(a.out)
    frames = snaps(out)
    if not frames:
        sys.exit("keine OUT/snapN.bin (framelog.py --snap N)")
    with tempfile.TemporaryDirectory() as tmp:
        user = os.path.join(tmp, "user")
        os.makedirs(os.path.join(user, "bifi2", "bifi2"))
        shutil.copy(os.path.join(out, "c", "PSMCFG4.DAT"), os.path.join(user, "bifi2", "bifi2"))
        snapdir = a.keep or os.path.join(tmp, "snaps")
        os.makedirs(snapdir, exist_ok=True)
        text = run_port(a, out, frames, snapdir, user)
        print(text.splitlines()[-1] if text else "(keine Ausgabe des Ports)")
        stats, findings = {}, []
        buf_bad = vga_same = vga_cursor = 0
        pal_frames = pal_bad = 0
        junk_total = rest_total = 0
        for n in frames:
            pp = os.path.join(snapdir, "p%d.bin" % n)
            if not os.path.exists(pp):
                print("Bild %d: kein Abbild des Ports" % n)
                continue
            o = open(os.path.join(out, "snap%d.bin" % n), "rb").read()
            p = open(pp, "rb").read()
            d_buf, cursor, junk, rest, pal = compare(n, o, p, stats, findings)
            if pal is not None:
                pal_frames += 1
                if pal:
                    pal_bad += 1
                    print("Bild %d: Palette %d Einträge verschieden" % (n, pal))
            if d_buf:
                buf_bad += 1
                print("Bild %d: Bildpuffer %d Pixel verschieden" % (n, d_buf))
            if rest:
                print("Bild %d: VGA %d Pixel verschieden außerhalb des Zeigers" % (n, rest))
            vga_same += not (cursor or junk or rest)
            vga_cursor += bool(cursor or junk) and not rest
            junk_total += junk
            rest_total += rest
        for n, s, e in findings[:40]:
            print("Bild %d: Speicher %05X–%05X verschieden (Ghidra %04X:%04X)" % (
                n, s, e, 0x1000 + (s - IMAGE) // 16, (s - IMAGE) % 16))
        groups = {}
        for n, s, e in findings:
            groups.setdefault((s, e), []).append(n)
        for (s, e), ns in sorted(groups.items(), key=lambda kv: kv[1][0]):
            print("Bereich %05X–%05X (Ghidra %04X:%04X): %d Abbilder, Bild %d…%d" % (
                s, e, 0x1000 + (s - IMAGE) // 16, (s - IMAGE) % 16, len(ns), ns[0], ns[-1]))
        print("%d Abbilder: Bildpuffer verschieden in %d; VGA gleich in %d, nur Zeiger/Zeigerreste in %d "
              "(Zeigerreste des Ports %d Pixel), sonst verschieden %d Pixel" % (
                  len(frames), buf_bad, vga_same, vga_cursor, junk_total, rest_total))
        print("Palette: in %d Abbildern verglichen, verschieden in %d" % (pal_frames, pal_bad))
        print("Speicher: bekannte Abweichungen (Abbilder):",
              "; ".join("%s %d" % kv for kv in sorted(stats.items())) or "keine")
        print("Speicher: andere Abweichungen: %d" % len(findings))
        return 1 if buf_bad or rest_total or findings or pal_bad else 0


if __name__ == "__main__":
    sys.exit(main())
