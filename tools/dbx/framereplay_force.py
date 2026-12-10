#!/usr/bin/env python3
"""Bilder finden, in denen die Eingabe-Zeitscheibe des Originals vor der Bildlogik lief
(docs/TESTING.md, Abschnitt 5).

Aufruf: tools/dbx/framereplay_force.py OUT [--bin build-release/bifi2] [--data ORDNER] [--max 200] [--resume]
        [--batch] [--timeout SEKUNDEN]

Spielt OUT/frames.bin wiederholt nach. Meldet der Port ein Bild „Bild N (Zeitscheibe): …“ mit
Unterschieden, kommt N in die Liste BIFI_FRAMELOG_FORCE (dort läuft die Zeitscheibe des Ports
am Bildanfang mit den Werten des Originals), und es wird neu nachgespielt, bis kein neues Bild
mehr dazukommt. Bilder, bei denen das Vorziehen den Unterschied nicht beseitigt, bleiben
nicht in der Liste. Ergebnis: OUT/force.txt (eine Zeile, durch Kommas getrennt), dazu die
Ausgabe des letzten Laufs in OUT/replay.txt. Mit --resume beginnt die Liste mit OUT/force.txt
(nach einem Abbruch an --max).

--batch (für lange Aufzeichnungen): je Lauf kommen alle neuen Zeitscheiben-Bilder auf einmal in
die Liste; ein Bild der Liste, das weiter einen Unterschied zeigt, fliegt raus und wird nicht
wieder versucht – vorher noch einmal mit allen Zeitscheiben des Originals in diesem Bild vor der
Bildlogik (Eintrag N:9 statt N; nötig, wenn erst ein späterer Lauf die Maus bewegte oder die
Taste las). Wiederholt, bis sich die Liste nicht mehr ändert (höchstens --max Läufe).
Ein Lauf, der länger als --timeout dauert (Hänger nach auseinandergelaufenem Heap), wird
abgebrochen; seine Ausgabe bis dahin zählt.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile

LINE = re.compile(r"^Bild (\d+)( \(Zeitscheibe\))?: (\d+) Bytes")


def replay(a, out, force, user):
    env = dict(os.environ, XDG_DATA_HOME=user, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy",
               BIFI_FRAMELOG=os.path.join(out, "frames.bin"), BIFI_FRAMELOG_FORCE=",".join(map(str, force)))
    shot = os.path.join(user, "end.bmp")
    # Spielstand eines früheren Laufs (save im Durchspiel) entfernen: Das Original startet ohne.
    for root, _, files in os.walk(user):
        for n in files:
            if n.upper().startswith("SAVEGAME."):
                os.remove(os.path.join(root, n))
    log = os.path.join(user, "replay.log")
    with open(log, "w") as f:
        p = subprocess.Popen([a.bin, "--data", a.data, "--engine", "--shot", shot, "--frame", "end"], env=env,
                             stdout=f, stderr=subprocess.STDOUT)
        try:
            p.wait(timeout=a.timeout)
        except subprocess.TimeoutExpired:
            p.kill()
            p.wait()
    text = open(log, errors="replace").read()
    if p.returncode and p.returncode < 0:
        text += "Abbruch nach %d s (Zeitgrenze)\n" % a.timeout
    diffs = []
    for line in text.splitlines():
        m = LINE.match(line)
        if m:
            diffs.append((int(m.group(1)), bool(m.group(2))))
    return text, diffs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("--bin", default="build-release/bifi2")
    ap.add_argument("--data", default="Bi-Fi 2 - Action in Hollywood")
    ap.add_argument("--max", type=int, default=200)
    ap.add_argument("--resume", action="store_true", help="mit der Liste aus OUT/force.txt beginnen")
    ap.add_argument("--batch", action="store_true", help="alle neuen Bilder je Lauf auf einmal")
    ap.add_argument("--timeout", type=int, default=3600, help="Zeitgrenze je Lauf in Sekunden")
    a = ap.parse_args()
    out = os.path.abspath(a.out)
    with tempfile.TemporaryDirectory() as tmp:
        user = os.path.join(tmp, "user")
        os.makedirs(os.path.join(user, "bifi2", "bifi2"))
        shutil.copy(os.path.join(out, "c", "PSMCFG4.DAT"), os.path.join(user, "bifi2", "bifi2"))
        force, tried, runs = [], set(), {}
        if a.resume and os.path.exists(os.path.join(out, "force.txt")):
            force = [v for v in open(os.path.join(out, "force.txt")).read().strip().split(",") if v]
            runs = {int(v.split(":")[0]): int(v.split(":")[1]) if ":" in v else 1 for v in force}
            force = sorted(runs) if not a.batch else force
            tried = set(force)
        # Ein Lauf je Kandidat: Hilft das Vorziehen, ist der Testlauf die neue Grundlage; sonst
        # bleibt die alte (die Unterschiede vor dem Kandidaten hängen nicht von ihm ab).
        def entries():  # N oder N:k (k Zeitscheiben des Originals vor der Bildlogik)
            return [str(n) if k == 1 else "%d:%d" % (n, k) for n, k in sorted(runs.items())]
        if a.batch:
            tried = set(runs)
            force = entries()
        text, diffs = replay(a, out, sorted(force) if not a.batch else force, user)
        for i in range(a.max if a.batch else 0):
            bad = {n for n, slot in diffs if n in runs}
            new = [n for n, slot in diffs if slot and n not in runs and n not in tried]
            # erst alle Zeitscheiben des Bildes vorziehen (N:9), dann aufgeben
            more = {n for n in bad if runs[n] == 1}
            print("Lauf %d: %d Bilder mit Unterschieden, Liste %d, neu %d, alle Läufe %d, raus %d%s" % (
                i + 1, len(diffs), len(runs), len(new), len(more), len(bad - more),
                " (Zeitgrenze)" if "Zeitgrenze" in text else ""), flush=True)
            if not new and not bad:
                break
            tried |= set(new) | bad
            for n in bad - more:
                del runs[n]
            for n in more:
                runs[n] = 9
            for n in new:
                runs[n] = 1
            force = entries()
            open(os.path.join(out, "force.txt"), "w").write(",".join(force) + "\n")
            text, diffs = replay(a, out, force, user)
        for i in range(0 if a.batch else a.max):
            cand = next((n for n, slot in diffs if slot and n not in tried), None)
            print("Lauf %d: %d Bilder mit Unterschieden, Liste %d, neu %s" % (i + 1, len(diffs), len(force), cand))
            if cand is None:
                break
            tried.add(cand)
            # Hilft das Vorziehen nicht (Unterschied bleibt im selben Bild), fliegt es wieder raus.
            test, tdiffs = replay(a, out, sorted(force + [cand]), user)
            if any(n == cand for n, _ in tdiffs):
                print("  Bild %d: Vorziehen hilft nicht" % cand)
                continue
            force.append(cand)
            text, diffs = test, tdiffs
        if a.batch:
            force = entries()
        open(os.path.join(out, "force.txt"), "w").write(",".join(map(str, force if a.batch else sorted(force))) + "\n")
        open(os.path.join(out, "replay.txt"), "w").write(text)
        print(text.splitlines()[-1] if text else "")
        print("force.txt:", ",".join(map(str, force if a.batch else sorted(force))))


if __name__ == "__main__":
    sys.exit(main())
