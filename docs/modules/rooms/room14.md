# Raum 14 „Dino Zoo“ (Modul `2407`)

Raumtabelle: Art 1, Aktionstabelle `3446:04E0` (5 Einträge), Handler `2407:00E5`,
Dialogereignisse `2407:02C0`, ANI-Ereignis `2407:0205`. Alle Nummern hexadezimal.
Port: `src/engine/m2407.cpp`. Test: `tests/re/test_room14_vs_original.py`.

## Variablen
| Var | Bedeutung (aus dem Code) |
|---|---|
| `2BB5` | Ablauf beim Betreten: 0 Baum 0; 1/2 Slot-1-Baum `2BB5` (zählt hoch); 3 Slot-1-Baum 3; 4 nach dem Wurf (Gruppe 0x15 Sequenz 0); 5 Gegenstand 0x15 genommen |
| `2BD9` | Gesprächsknoten 0x28 erreicht (Antwort von 0x90 hängt von Gegenstand 0x1F ab) |
Raumlokal: `2EC0` (Slot, dessen Ereignisse übergangen werden), `2EC2`/`2EC4` (Sequenz 0x8F
zuletzt/neu), `2EC6` (0x8F spricht: 0xA–0xD Stimmung), `2EC8`/`2ECA` (Sequenz 0x90 zuletzt/neu),
`2ECC` (0x90 spricht: 0xE–0x10), `2ECE` Sprite 0x8F, `2ED2` Sprite 0x90, `2ED6`/`2EDA`/`2EDE`
Gruppen 0x1E/0xF0/0x15.

## Betreten (`2407:00E5`)
1. `room_enter`, `200E = 200C`, `room_setup(200C, 200A)`.
2. Gruppen 0x15, 0xF0, 0x1E verstecken (Zeiger nach `2EDE`, `2EDA`, `2ED6`); Sprites 0x90
   (`2ED2`) und 0x8F (`2ECE`) Sequenz 0.
3. Nach `2BB5` (Tabelle `01FB`): 0 → Baum 0, `2BB5++`; 1, 2 → `dlg_say_slot1(2BB5++, 0)`;
   3 → `dlg_say_slot1(3, 0)`; 4 → Gruppe 0x15 Sequenz 0, dann Gruppe 0x42 zeigen; > 4 → Gruppe 0x42 zeigen.
4. `room_show`, `200A = 0`, gemeinsame Raumschleife.

## Aktionen
| Handler | Verb, Objekt | Wirkung |
|---|---|---|
| `000F` | sprechen 0x8F | Baum 5 bei `2BB5 > 3`, sonst 4 |
| `002D` | sprechen 0x90 | `2BD9 = 0` → Baum 8; sonst Baum 7 (mit Gegenstand 0x1F) bzw. 6 |
| `005B` | nehmen 0x15 | `2BB5 = 5`, Rückgabe 0 (Standard) |
| `00AE` | werfen 0x1E | `2D4A = 0xFA0`, Spielfigur zu Knoten 0xFA0 (Richtung 0), Rückruf `2D66 = 2407:0067`, Rückgabe 9 |
| `00D7` | benutzen 0x1E (Abfrage, Maske 0002) | Verb wird „werfen“ (`2D38 = 0xB`), Rückgabe 5 |
| `0067` | Rückruf, Argument 0 | `2D46 = (2D46 & FE0F) | 10`; läuft ein Dialog (`dlg_active_speakers`): `dlg_slot_end(1)`; Baum 9, `panel_lock`, Rückruf löschen, `2BB5 = 4`. Rückgabe 0 |
Rückgabe sonst 10.

## ANI-Ereignis (`2407:0205`, Tabelle `02B8`)
- 100: `panel_unlock`, Geräusche 0xA und 0xC.
- 101: Gruppen 0x42 und 0x15 zeigen, Geräusche 0x1C, 0xE, 0xB, Gruppe 0x15 Sequenz 1.
- 102: Gruppe 0x1E verstecken.
- 103: Gruppe 0x1E zeigen (Sequenz 0), 0xF0 verstecken, Geräusch 0xA, Spielfigur ausblenden
  (`DS:1770 |= 1`, `sprite_mark_dirty`).

## Dialogereignisse (`2407:02C0`, Sprungtabelle `0539`; `a` = Wert, `slot` = drittes Argument)
- Typ 0: `slot = 2EC0` → `2EC0 = −1`. `2EC2 = 2EC4 = −1`; `2EC6 = 0xA` bei `a & 2`, sonst 0;
  `2EC8 = 2ECA = −1`; `2ECC = 0xE` bei `a & 4`, sonst 0.
- Typ 4: 0xF → Gegenstand 0x1F; 0x28 → `2BD9 = 1`; 0x29 → Gegenstand 0x1F abgeben.
- Typ 5, 6: `slot = 2EC0` → `2EC0 = −1`. Spricht 0x90: Sequenz 0; spricht 0x8F: Sequenz 0.
- Typ 7 (Werte `0505`): 0xA–0xD → `2EC6 = a`; 0xE, 0x10 → `2ECC = a`; 0xF → `2ECA = 3`, `2ECC = a`;
  0x11 → Spielfigur wieder zeigen (`sprite_mark_dirty`, `DS:1770 &= FE`), Gegenstand 0x1E abgeben,
  Gruppe 0xF0 zeigen, Sequenz 0; 0x50 → `2EC0 = slot`.
- Typ 9 (`s = a`; ist `slot = 2EC0`: `2EC0 = −1`, `s = 0`):
  - 0x8F: bei `s = 1` je nach `2EC6` (0xA–0xD, Tabelle `0531`) `2EC4` = 1 / 4 / 3 (dazu `2EC2 = −1`) / 2,
    sonst `2EC4 = 0` (nur wenn `2EC6` in 0xA–0xD). Ändert sich `2EC4`: Sequenz setzen.
  - 0x90: bei `s = 2` nach `2ECC`: 0xE → `2ECA = 1`; 0xF → `2ECA = 5`, wenn `2EC8 = 2ECA`;
    0x10 → `2ECA = 2`. Sonst: 0xE → 0; 0xF → 4 (gleiche Bedingung); 0x10 → 2. Ändert sich `2ECA`:
    Sequenz setzen.
- Typ 1–3, 8: nichts.
