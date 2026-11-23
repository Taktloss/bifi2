# Raum 27 „Öliens“ (Modul `26A0`)

Raumtabelle: Art 1, Aktionstabelle `3446:0A00` (6 Einträge), Handler `26A0:00E9`,
Dialogereignisse `26A0:0271`, ANI-Ereignis `26A0:025C`. Alle Nummern hexadezimal.
Port: `src/engine/m26a0.cpp`. Test: `tests/re/test_room27_vs_original.py`.
`26A0:0000…000B` gehört noch zum vorigen Modul.

## Variablen
| Var | Bedeutung (aus dem Code) |
|---|---|
| `2BCC` | Fortschritt (gemeinsam mit Raum 28): 0 erster Besuch, 1 Figur 0xA1 da, 2 (aus Raum 28) → Wechsel zu 0xF2, 3, 4 alle weg |
| `2BB8` | beim ersten Besuch gesetzt |
| `2BD3` | Knopf 0xF0 schon einmal gedrückt (Tür 0x7B zu) |
Raumlokal: `2F72`/`2F74` (Sequenz zuletzt/neu), `2F76` (Sprecher 2 beteiligt), `2F78` Gruppe der
sprechenden Figur (0xA1 oder 0xF2, sonst 0).

## Betreten (`26A0:00E9`, Tabelle `0254`)
1. `room_enter`, `200E = 200C`, `room_setup(200C, 200A)`. Eingang ≠ 0x7B: Ebene 0x7B Bild 1.
   Ist `DS:1F3A = 0x7B` (offene Sequenz der Tür): `1F3A = 0`.
2. Nach `2BCC`:
   - 0: `2BB8 = 1`, `2BCC = 1`, Gruppen 0xF1 und 0xF2 verstecken, `2F78 = layer_group_show(0xA1)`,
     `verb_set_target(0xA1, 3, 0)`.
   - 1: `2F78 = layer_group_show(0xA1)`, `dlg_say_slot1(rnd_range(1, 4), 0)`.
   - 2: `2BCC = 3`, 0xA1 verstecken, 0xF1 zeigen, `2F78 = layer_group_show(0xF2)`,
     `speaker_set_object(1, 0, 2F78)`, Knoten 1000 und 1001 sperren, `verb_set_target(0xF2, 3, 9)`.
   - 3: `2BCC = 4`, 0xF2 verstecken, `2F78 = 0`.
3. `room_show`, `200A = 0`, gemeinsame Raumschleife.

## Aktionen
| Handler | Verb, Objekt | Wirkung |
|---|---|---|
| `000C` | sprechen 0xA1 | `rnd_range(5, 8)` |
| `0027` | sprechen 0xF2 | `rnd_range(0xA, 0xC)` |
| `0042` | drücken 0xF0 | Tür 0x7B offen: Sprite 0x7B Sequenz 2. Sonst erstes Mal (`2BD3 = 0`) Baum 0x12 und `2BD3 = 1`, danach Sprite 0x7B Sequenz 1 |
| `0084` | benutzen 0xF0 (Abfrage) | Verb wird „drücken“ (`2D38 = 0xD`), Rückgabe 5 |
| `0092` | öffnen 0x7B | zu: Baum 0x13 (`2BD3 = 1`) bzw. −2, Rückruf `2D66` löschen, Rückgabe 10; offen: Rückgabe 0 |
| `00C9` | schließen 0x7B | offen: Baum 0x13, Rückgabe 10; sonst 0 |
Rückgabe sonst 10.

## ANI-Ereignis (`26A0:025C`)
100: Geräusch 0x24.

## Dialogereignisse (`26A0:0271`, Sprungtabelle `0365`)
- Typ 0: `2F76 = a & 2`; gesetzt: `2F74 = 1`, `2F72 = −1`; sonst bei `2F78 ≠ 0` Sequenz 0.
- Typ 4: 0x25 → `2F72 = −1`, Gegenstand 0x26.
- Typ 5, 6: ist `2F76 ≠ 0`: Sequenz 0.
- Typ 7: 0xA / 0xC → `2F74 = 2F72 = 3 / 4`, Sequenz setzen; 0xB → Sprite 0x7B Sequenz 1,
  Spielfigur `walk_stop(…, 3)`.
- Typ 8: `2F74 = 2` bei `a = 1`, sonst 1.
- Typ 9: ist `2F76 ≠ 0`, `2F74 ≠ 2F72` und `2F72 ≠ 4`: `2F72 = 2F74`, Sequenz setzen.
