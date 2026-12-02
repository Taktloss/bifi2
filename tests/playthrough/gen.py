#!/usr/bin/env python3
"""Schrittliste → Eingabeskript für bifi2 --input (Durchspieltest).

Aufruf: tests/playthrough/gen.py SCHRITTE AUSGABE [--shots ORDNER]

Schrittliste: je Zeile ein oder mehrere Schritte, getrennt durch ';', '#' leitet Kommentare ein.
Schritte (Befehle des Eingabeskripts, siehe docs/modules/runner.md):
  click CODE|iN, choose N, key HEX, zones, peek A, down/up/moveto … – unverändert, je +0,3 s
  w          wait (bis das Spiel Eingaben annimmt); mit --shots zusätzlich ein Bild je wait
  pause S    nächsten Schritt S Sekunden später
  save       Optionsmenü (Esc), Speichern, Ja
  reload     Optionsmenü (Esc), Laden, Ja
Das Skript beginnt mit „Neues Spiel“ im Hauptmenü von XP00 und „Zum Spiel“ im Optionsmenü,
mit dem XP01 startet.
"""
import sys


def main():
    args = sys.argv[1:]
    shots = None
    if "--shots" in args:
        i = args.index("--shots")
        shots = args[i + 1]
        del args[i:i + 2]
    if len(args) != 2:
        sys.exit(__doc__)
    src, dst = args
    lines = [l.split("#")[0].strip() for l in open(src, encoding="utf-8")]
    # XP00-Hauptmenü: „Neues Spiel“ anklicken (Mausposition), dann im Optionsmenü „Zum Spiel“.
    out = ["17.0 moveto 160 160", "18.5 down 0", "18.6 up 0", "32 click 8"]
    t = 33.0
    k = 0
    menu = {"save": ("key 1", "click 5", "click 1"), "reload": ("key 1", "click 6", "click 1")}
    for line in lines:
        for st in (s.strip() for s in line.split(";")):
            if not st:
                continue
            if st.startswith("pause "):
                t += float(st.split()[1])
            elif st in menu:
                for x in menu[st]:
                    out.append("%.2f %s" % (t, x))
                    t += 2.0
                t += 1.0
            elif st == "w":
                out.append("%.2f wait" % t)
                if shots:
                    k += 1
                    out.append("%.2f shot %s/w%03d.bmp" % (t, shots, k))
                t += 0.01
            else:
                out.append("%.2f %s" % (t, st))
                t += 0.3
    with open(dst, "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")


if __name__ == "__main__":
    main()
