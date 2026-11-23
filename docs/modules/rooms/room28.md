# Raum 28 „Öliens-Halle“ (Modul `26D7`)

Raumtabelle: Art 1, Aktionstabelle `3446:0A70` (6 Einträge), Handler `26D7:00AA`,
Dialogereignisse `26D7:0130`, kein ANI-Handler. Alle Nummern hexadezimal.
Port: `src/engine/m26d7.cpp`. Test: `tests/re/test_room28_vs_original.py`.

## Variablen
| Var | Bedeutung (aus dem Code) |
|---|---|
| `2BCC` | Fortschritt 0xA0: 2 nach Gegenstand 5 (Ebene 0xF0 Bild 0) |
| `2BD2` | Raum über Ausgang 0x72 betreten (Antwort beim Ansehen von 0x72) |

## Betreten (`26D7:00AA`)
`room_enter`, `200E = 200C`, `room_setup(200C, 200A)`. Ist danach `200A = 0x72` (Eingang 0x72):
`2BD2 = 1`, `2D4A = 0xFA0`, Spielfigur läuft zu Knoten 0xFA0 (Richtung 1); sonst Ebene 0x72 Bild 1.
`room_show`, `200A = 0`, gemeinsame Raumschleife.

## Aktionen
| Handler | Verb, Objekt | Wirkung |
|---|---|---|
| `0009` | benutzen 5 mit 0xA0 | `2BCC = 2`, Ebene 0xF0 Bild 0, Gegenstand 5 abgeben, Baum 2 |
| `0033` | benutzen −5 bzw. 0xD mit 0xA0 | `2BCC ≥ 2`: `rnd_range(−0x20, −0x1E)`; sonst Baum 3 |
| `0059` | ansehen 0x72 | Baum 0 (`2BD2 = 0`) bzw. 1 |
| `0074` | Verb 0, Maske 0001, 0x72 | `2D38 = 1` (ansehen), Rückgabe 1 |
| `0082` | benutzen 0xA0 | `2BCC ≥ 2`: `rnd_range(−0x20, −0x1E)`; sonst `rnd_range(−0x22, −0x21)` |
Rückgabe sonst 10. Negative Bäume sind globale Bäume (`~n`).

## Dialogereignisse (`26D7:0130`)
Nur Typ 7, Wert 0x1E: Geräusch 0x1C.
