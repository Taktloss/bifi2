# Labyrinth, Zellen 40–90 (Modul `2746`)

Überblick und Wegweiser-Verfahren: [../rooms.md](../rooms.md), Abschnitt „Labyrinth“.
Port: `src/engine/m2746.cpp`. Test: `tests/re/test_maze_vs_original.py`. Alle Nummern hexadezimal.

Alle Zellen außer 41 und 46 nutzen Handler `2746:0226` und Aktionstabelle `3446:0BA4`:
| Eintrag | Verb, Objekt | Handler | Wirkung |
|---|---|---|---|
| `0BA4` | 1, 0x1A | `0006` | Baum 3, 10 |
| `0BB2` | 1, 0x1B | `0016` `maze_hint` | Richtung d = `3446:0B48[200E]`; d ≥ 4 → 0. Sonst Baum `DS:18AC[d]`; ist Byte `3181:[200E·44h + d + 9]` 0x6E–0x71, `exit_walk_start` dorthin; 10 |
| `0BC0` | 1, 0x40 | `006E` `maze_enter_prison` | `2BCF ≠ 0` → 0. Sonst Baum 0, Panel freigeben, `2BCF = 1`, `2BCE` mindestens 3, `2D46 &= ~1`; 1 |

## Wegweiser (near-Funktionen)
- `00A4 maze_relax_exit(raum, ausgang, d)`: Nachbar n = Byte `3181:[raum·44h + ausgang + 19h]`;
  liegt n in 0x28–0x5A und ist `T[n] > d + 1`, dann `T[n] = d + 1`, Rückgabe n, sonst 0.
- `00F6 maze_flood(raum)`: Ausgänge 0–3 nacheinander relaxieren (Ergebnis jeweils in `2F9A`), bei
  Erfolg rekursiv weiter.
- `0188 maze_compute_dirs`: für Zellen 0x5A…0x28 den ersten Ausgang mit `T[n] = T[raum] − 1`
  (4 = keiner) in einen Stackpuffer, dann 34h Byte nach `3446:0B70`. Das letzte Byte wird nie
  beschrieben (Original); der Port nimmt, was im Hilfsbereich steht (Wert UNVERIFIED). Es landet in
  `3446:0BA3` (Zelle 0x5B, nicht benutzt).
- `01FE maze_init`: `T[0x28…0x5A] = 0xFE`, `T[0x29] = 1` (Gefängnis), `maze_flood(0x29)`,
  `maze_compute_dirs`.

## Raumhandler `2746:0226`
`room_setup(200C, 200A)` (ohne vorheriges `200E = 200C`). `T[0x28] = 0x58` (statischer Anfangswert)
→ `maze_init`. Zelle 79 (`200C = 0x4F`) beim ersten Besuch (`2BCF = 0`): Panel sperren, Verb-Ziel
vorbelegen (`2D48 = 2D38 = 1`, `2D3C = 0x40`, `2D44 = 3`, `2D3A = 4`, `2D46 = (2D46 & 0x1F0) | 0x11`),
`2D4A = 0x40`, Spielfigur zu 0x40 (Richtung 0) – die Figur geht von selbst zur Gefängnistür.
`room_show`, `200E = 200C`, Standardschleife.

## Dialogereignis Zelle 79 (`2746:02DE`)
Typ 4, Wert 0x12: Gegenstand 0x1A.

## Prüfstand
Aktionen, Dialogereignis und die vier near-Funktionen per Differenztest (zufällig vorbelegte
Tabelle); der Raumhandler nur per Codelesen (UNVERIFIED gegen das Original).
