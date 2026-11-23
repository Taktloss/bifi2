# Raum 16 „Requisite“ (Modul `2485`)

Raumtabelle: Art 1, Aktionstabelle `3446:05B0` (4 Einträge), Handler `2485:00D0`,
Dialogereignisse `2485:02C8`, ANI-Ereignis `2485:0255`. Alle Nummern hexadezimal.
Port: `src/engine/m2485.cpp`. Test: `tests/re/test_room16_vs_original.py`.

## Variablen
| Var | Bedeutung (aus dem Code) |
|---|---|
| `2BBB` | Gegenstand 0x12 an Figur 0x92 gegeben: 0x92 ist weg, 0x93 sichtbar |
| `2BBD` | erstes Gespräch mit 0x92 geführt |
| `2BCE` | Zustand Figur 0x93: 0 neu, 1–3 Gesprächsstufen, 4 wartet auf Gegenstand 0x2B, 5 erledigt, 6 (mit Gegenstand 0x1B beim Betreten) |
Raumlokal: `2EEE`/`2EF0` (0x93 bzw. 0x92 spricht mit), `2EF2`/`2EF4` (Sequenz neu/zuletzt),
`2EF6` Objekt 0x92 (beim Abgang), `2EFA` Ebene 0x93, `2EFE` Gruppe 0x92, `2F02` Pausenzustand
(−1 Dialog angehalten, 1 ANI-Ereignis kam zuerst), `2F04` 0x92 läuft hinaus.

## Betreten (`2485:00D0`)
1. `room_enter`, `200E = 200C`, `room_setup(200C, 200A)`, `2F04 = 0`.
2. `2BBB = 1`: mit Gegenstand 0x1B `2BCE = 6`. Gruppe 0x92 verstecken,
   `2EFA = layer_set_frame(0x93, 1)`. Nach `2BCE`: 0 → `2BCE = 1`, Sequenz 0, Baum 6; 6 → Sequenz 4;
   sonst Sequenz 0.
3. Sonst `2EFE = layer_group_show(0x92)`, Sequenz 0; `layer_set_frame(0x93, 1)`.
4. `room_show`, `200A = 0`. Schleife: Eingabe; läuft 0x92 hinaus (`2F04`), nach Knoten von `2EF6`:
   0xBB9 → Spielfigur `walk_stop(…, 1)`, 0x92 zu 0xBBA, Sprite 0x6F Sequenz 1; 0xBBA → zu 0xBBB,
   Sprite 0x6F Sequenz 0; 0xBBB → Raumwechsel `200C = 1`, `200A = 8`. `game_frame` bis `200A ≠ 0`.

## Aktionen
| Handler | Verb, Objekt | Wirkung |
|---|---|---|
| `000B` | geben 0x12 an 0x92 | Baum 4, `2BBB = 1` |
| `0020` | sprechen 0x92 | erstes Mal: `panel_lock`, Baum 0, `2BBD = 1`; sonst `rnd_range(1, 2)` |
| `0056` | sprechen 0x93 | nach `2BCE` (Tabelle `00B3`): 0 → Rückgabe 0 (Standard); 1/2 → Baum 7/8; 3 → Baum 9, `2BCE = 4`; 4 → mit Gegenstand 0x2B Baum 0xB und `2BCE = 5`, sonst Baum 0xA; 5 → Baum 0xC; > 5 → Baum 0xD |
| `00BF` | benutzen 0x12 | Verb wird „geben“ (`2D48 = 2D38 = 9`), Rückgabe 6 |
Rückgabe sonst 10.

## ANI-Ereignis (`2485:0255`)
- 100: Geräusch nach `rnd_range(0, 5)` aus 0x1C, 2, 0xA, 0xB, 0xC, 0xD (Tabelle `02BC`), dann wie 101.
- 101: ist `2F02 < 0` (Dialog wartet): `dlg_slot_resume(0)`, `2F02 = 0`; sonst `2F02 = 1`.

## Dialogereignisse (`2485:02C8`, Sprungtabelle `057C`; `a` = Wert, `slot` = drittes Argument)
- Typ 0: `2EF0 = a & 2` (gesetzt: 0x92 Sequenz 0); `2EEE = a & 4` – gesetzt und `2BCE` weder 0 noch 6:
  0x93 Sequenz 0, sonst `2EEE = 0`. Dann `2EF2 = 2EF4 = −1`.
- Typ 4 (Werte `056C`): 0x14 → Gegenstand 0x13, Geräusch 0x26; 0x31 → Gegenstand 0x29;
  0x32 / 0x33 → Gegenstand 0x12 / 0x2B abgeben.
- Typ 5, 6: spricht 0x92 mit: Sequenz 0, `2EF0 = 0`; sonst spricht 0x93 mit: Sequenz 0, `2EEE = 0`.
- Typ 7 (Werte `053C`): 0xA → `panel_unlock`; 0xB → Abgang 0x92 (`panel_lock`, `2F04 = 1`,
  `2EF6 = room_find_object(0x92)`, `2EF0 = 0`, Gruppe verstecken, auf Knoten 0xBB8 setzen, zu
  0xBB9 laufen, Spielfigur `walk_stop(…, 2)`); 0xC / 0x15 → `2EF2 = 3`; 0xD → `2EF2 = 4`,
  Geräusch 0x1C, `2F02 = 0`; 0xF → `2EF2 = 5`, `2F02 = 0`; 0xE / 0x10 → war das ANI-Ereignis schon
  da (`2F02 > 0`): `2F02 = 0`, sonst `dlg_slot_pause(slot)`, `2F02 = −1`; 0x14 → Spielfigur läuft
  zu 0x93 (Richtung 0); 0x16 / 0x17 → Spielfigur `walk_stop(…, 3 / 0)`; 0x50 → `2EF2 = 0`.
- Typ 8: spricht 0x92 mit und `2EF4 = 4`: nichts; sonst `2EF2 = a + 1` für `a ≤ 0`, sonst 2.
- Typ 9: ändert sich `2EF2`: bei 0x92 bzw. 0x93 `2EF4 = 2EF2` und Sequenz setzen; ohne Sprecher
  nur `2EF4 = 2EF2`.
