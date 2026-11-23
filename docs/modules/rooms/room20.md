# Raum 20 „Tontechnik“ (Modul `2523`)

Raumtabelle: Art 1, Aktionstabelle `3446:06F0` (3 Einträge), Handler `2523:00C0`,
Dialogereignisse `2523:01DA`, kein ANI-Handler. Alle Nummern hexadezimal.
Port: `src/engine/m2523.cpp`. Test: `tests/re/test_room20_vs_original.py`.

## Variablen
| Var | Bedeutung (aus dem Code) |
|---|---|
| `2BC0` | Zustand Figur 0x96: 0 abwesend (erscheint, wenn `2BB4 = 1`), 1/2 anwesend, 3 (Dialog-Knoten 0x16) → beim nächsten Betreten 2; 4 = gegangen |
| `2BC1` | Dialogzähler (Bäume 3–6) |
| `2BB4` | (aus anderem Raum) Voraussetzung für das Erscheinen von 0x96 |
Raumlokal: `2F10`/`2F12` (Sequenz zuletzt/neu), `2F14` (Sprecher 2 beteiligt), `2F16` Gruppe 0x96
(0, wenn versteckt).

## Betreten (`2523:00C0`)
1. `room_enter`, `200E = 200C`, `room_setup(200C, 200A)`.
2. Nach `2BC0` (Sprungtabelle `01D2`):
   - 0: nur bei `2BB4 = 1` Gruppe 0x96 zeigen (Sequenz 1) und `2BC0 = 1`, sonst verstecken.
   - 1, 2: Gruppe 0x96 zeigen, Sequenz 1.
   - 3: `2BC0 = 2`, dann wie 1.
   - > 3: Gruppe 0x96 verstecken, `2F16 = 0`.
3. Sprecherpositionen: `speaker_set(2, 0, 0xC8, 0)`, `(3, 0, 0x96, 0)`, `(4, 0, 0xC8, 0)`,
   `(5, 0, 0xFA, 0)`.
4. `room_show`, `200A = 0`, gemeinsame Raumschleife.

## Aktionen
| Handler | Verb, Objekt | Wirkung |
|---|---|---|
| `0053` | sprechen 0x96; geben 0x11 an 0x96 | nach `2BC0`: 1 → Baum 0, Rückruf `DS:2D66 = 2523:0009`; 2 → Baum 1, Rückruf ebenso; 3 → Baum 7; 4 → Baum 8. Rückgabe 10 |
| `00AF` | benutzen 0x11 | Verb wird „geben“ (`2D48 = 2D38 = 9`), Rückgabe 6 |
| `0009` | Rückruf `DS:2D66`, Argument ≠ 0: nichts. Argument 0: ist `2BC0 ≠ 3`: `2BC0 = 4`, Baum 2; sonst `2BC0 = 2`, nächster Baum aus 3, 4, 5, 6 (Zähler `2BC1`). Dann Rückruf löschen. Rückgabe 0 |

## Dialogereignisse (`2523:01DA`, Sprungtabelle `02B1`)
- Typ 0: `2F14 = a & 2`. Gesetzt: `2F12 = 1`, `2F10 = −1`. Sonst Gruppe 0x96 (`2F16`) Sequenz 0,
  auch wenn `2F16 = 0` (Original ohne Nullprüfung).
- Typ 4: 0x15 → Gegenstand 0x11 abgeben; 0x16 → `2BC0 = 3`; 0x17 → Gegenstand 0x20.
- Typ 5, 6: ist `2F14 ≠ 0`: Sequenz 0.
- Typ 7: 0xA → `2F12 = 0`; 0x1E / 0x1F → Geräusch 0x1A / 0x1B.
- Typ 8: `2F12 = 2` bei `a = 1`, sonst 1.
- Typ 9: ist `2F14 ≠ 0` und `2F12 ≠ 2F10`: `2F10 = 2F12`, Sequenz `2F12`.
