# Raum 15 „Technik“ (Modul `245B`)

Raumtabelle: Art 1, Aktionstabelle `3446:0540` (6 Einträge), Handler `245B:00F1`,
Dialogereignisse `245B:019E`, kein ANI-Handler. Alle Nummern hexadezimal.
Port: `src/engine/m245b.cpp`. Test: `tests/re/test_room15_vs_original.py`.

## Variablen
| Var | Bedeutung (aus dem Code) |
|---|---|
| `2BB6` | Zustand Figur 0x91: 0/1 erste Stufe, 2/3 nach Gegenstand 0x16 (Knoten 0x13), 4 nach Dialog-Steuercode 0xA (Figur weg, Raumwechsel), 5 nach Ansehen von 0x40 |
| `2BBA` | Gegenstand 0x20 schon einmal ohne 0x16 gezeigt |
Raumlokal: `2EE2`/`2EE4` (Sequenz zuletzt/neu), `2EE6` (Sprecher 2 beteiligt), `2EE8` Gruppe 0x91,
`2EEC` Sequenzbasis (3 oder 0).

## Betreten (`245B:00F1`, Tabelle `0192`)
`room_enter`, `200E = 200C`, `room_setup(200C, 200A)`. Nach `2BB6`: 0/1 → `2EEC = 3`; 2/3 →
`2EEC = 0`; beide: `2EE8 = layer_group_show(0x91)`, Sequenz `2EEC`. 4/5 → Gruppe 0x91 verstecken.
Größere Werte: weder noch. Dann `room_show`, `200A = 0`, gemeinsame Raumschleife.

## Aktionen
| Handler | Verb, Objekt | Wirkung |
|---|---|---|
| `000D` | geben 0x20 an 0x91 | mit Gegenstand 0x16: Baum 8 (`2BBA = 0`) bzw. 9, Geräusch 0xA, Gegenstand 0x20 abgeben. Sonst erstes Mal Baum 4, Geräusch 0xA, `2BBA = 1`; danach Baum 5 |
| `006E` | sprechen 0x91; geben 0x16 an 0x91 | mit Gegenstand 0x20: wie `000D` (naher Aufruf). Sonst nach `2BB6` (Tabelle `00B8`): 0 → `2BB6 = 1`, Baum 1; 1 → Baum 2; 2 → `2BB6 = 3`, Baum 1; 3 → Baum 2 |
| `00C0` | benutzen 0x20, 0x16 | Verb wird „geben“ (`2D48 = 2D38 = 9`), Rückgabe 6 |
| `00D1` | ansehen 0x40 | `2BB6 = 4`: Baum 0xA, `2BB6 = 5`, Rückgabe 10; sonst Rückgabe 0 |
Rückgabe sonst 10.

## Dialogereignisse (`245B:019E`, Sprungtabelle `0297`)
- Typ 0: `2EE2 = −1`, `2EE6 = a & 2`; gesetzt: Sequenz `2EEC`.
- Typ 4: 0x10 / 0x11 → Gegenstand 3 / 5; 0x13 → Gegenstand 0x16 abgeben, `2BB6 = 2`, `2EEC = 0`,
  `2EE4 = 2EE2 = 2`, Sequenz 2.
- Typ 5, 6: ist `2EE6 ≠ 0`: Sequenz `2EEC`. Dann `2EE6 = 0`, `2EE4 = 2EE2 = −1`.
- Typ 7: 0xA → Raumwechsel `200C = 1`, `200A = 7`, `2BB6 = 4`.
- Typ 8: ist `2EE6 ≠ 0`: `2EE4 = a + 2EEC + 1`.
- Typ 9: ist `2EE6 ≠ 0` und `2EE2 ≠ 2EE4`: `2EE2 = 2EE4`, Sequenz `2EE4`.
