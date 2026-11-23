# Raum 21 „SFX“ (Modul `254F`)

Raumtabelle: Art 1, Aktionstabelle `3446:0730` (2 Einträge), Handler `254F:00BD`,
Dialogereignisse `254F:0146`, kein ANI-Handler. Alle Nummern hexadezimal.
Port: `src/engine/m254f.cpp`. Test: `tests/re/test_room21_vs_original.py`.

## Variablen
| Var | Bedeutung (aus dem Code) |
|---|---|
| `2BC2` | Dialogzähler Figur 0x97 |
| `2BC3` | Durchgang frei: Knoten 1000 im Graphen der Spielfigur entsperrt |
Raumlokal: `2F1A` (Sprecher 2 beteiligt), `2F1C` Sprite 0x97.

## Betreten (`254F:00BD`)
`room_enter`, `200E = 200C`, `room_setup(200C, 200A)`; ist `2BC3 = 0`: Knoten 1000 sperren
(`nod_block`). `2F1C = Sprite 0x97`, Sequenz 0. `room_show`, `200A = 0`, gemeinsame Raumschleife.

## Aktionen
| Handler | Verb, Objekt | Wirkung |
|---|---|---|
| `0005` | Ankunft (Verb 0, Maske 0080) | mit Gegenstand 8: `verb_set_target(0x97, 3, 4)`, `2BC3 = 1`, Knoten 1000 frei; sonst `dlg_say_next_obj(0x97, 3, &2BC2, 0, 1, 2, 3)` |
| `0059` | sprechen 0x97 | mit Gegenstand 8: erstes Mal (`2BC3 = 0`) Baum 5, `2BC3 = 1`, Knoten 1000 frei; sonst `rnd_range(6, 9)`. Ohne Gegenstand 8: nächster aus 0xA–0xD (Zähler `2BC2`) |
Rückgabe 10.

## Dialogereignisse (`254F:0146`, Sprungtabelle `01B6`)
- Typ 0: `2F1A = a & 2`.
- Typ 4: 0x18 → `exit_walk_start(0x70)`.
- Typ 5, 6: ist `2F1A ≠ 0`: Sequenz 0; dann `2F1A = 0`.
- Typ 9: ist `2F1A ≠ 0`: Sequenz `a + 1`.
- Typ 1–3, 7, 8: nichts.
