# Raum 23 „Kantine“ (Modul `25A5`)

Raumtabelle: Art 1, Aktionstabelle `3446:0840` (2 Einträge), Handler `25A5:0093`,
Dialogereignisse `25A5:0254`, kein ANI-Handler (Raumtabelle +3C = 0). Alle Nummern hexadezimal.
Port: `src/engine/m25a5.cpp`. Test: `tests/re/test_room23_vs_original.py`.

## Variablen
| Var | Bedeutung (aus dem Code) |
|---|---|
| `2BA6` | Fortschritt Figur 0x98: 0 → 1 (erstes Gespräch), 1 → 2 (wenn `2BBE ≥ 2`), 3 (Szene aus Raum 24 gelaufen) |
| `2BBE` | (aus anderen Räumen) ab 2 schaltet das Gespräch auf Stufe 2 |
| `2BC7` | 1 (aus Raum 24) → Szene beim Betreten, danach 2 |
| `2BA1` | Figur C aus Raum 5 ist gegangen |
Raumlokal: `2F24` (0x98 läuft hinaus), `2F26`/`2F28`/`2F2A` (neue Sequenzen von 0x98, Sprite 0xF0,
Sprite 0x9A), `2F2C`/`2F2E`/`2F30` (zuletzt gesetzt), `2F32`/`2F34`/`2F36` (Sprecher beteiligt:
Bits 8/4/2 aus Ereignis 0), `2F38` Objekt 0x98, `2F3C` Sprite 0x9A, `2F40` Gruppe 0x98,
`2F44` Sprite 0xF0.

## Betreten (`25A5:0093`)
1. `room_enter`, `200E = 200C`, `room_setup(200C, 200A)`, `2F24 = 0`.
2. `2F44 = Sprite 0xF0`, Sequenz 0; `2F38 = room_find_object(0x98)`.
3. Gruppe 0x98:
   - `2BA6 ≥ 3`: verstecken, `2F40 = 0`.
   - sonst `2F40 = layer_group_show(0x98)`, Sequenz 0. Ist `2BC7 = 1`, dazu: `panel_lock`,
     Spielfigur vom Graphen nehmen (`actor_remove_from_graph`), Baum 0x17, `2BC7 = 2`, `2BA6 = 3`.
4. Zufallsdekoration: `rnd_range(0, 2) > 0` → Gruppe 0xF1 zeigen, sonst verstecken;
   `rnd_range(0, 3) > 2` → Gruppe 0xF2 zeigen (Sequenz 0), sonst verstecken.
5. `2F3C = Sprite 0x9A`, `room_show`, `200A = 0`.
6. Schleife: Eingabe; läuft 0x98 hinaus (`2F24`): Knoten 0xBB9 → Sprite 0x6F Sequenz 1, zu
   0xBBA laufen; Knoten 0xBBA → Raumwechsel `200C = 0x18`, `200A = 0x9A`. `game_frame` bis
   `200A ≠ 0`; Ende wie üblich.

## Aktionen
| Handler | Verb, Objekt | Wirkung |
|---|---|---|
| `0006` | sprechen 0x98 | nach `2BA6`: 0 → `2BA6 = 1`, Baum 0; 1 → bei `2BBE ≥ 2` `2BA6 = 2`, Baum 5, sonst `rnd_range(1, 4)`; 2 → `rnd_range(6, 9)`; sonst nichts |
| `0055` | sprechen 0xF0 | `2BA1 = 0` und weder Gegenstand 0x10 noch 0x22: Baum 0xA; sonst `rnd_range(0x11, 0x12)` |
Rückgabe immer 10.

## Dialogereignisse (`25A5:0254`, Sprungtabelle `045B`)
- Typ 0: `2F36 = a & 2`, `2F34 = a & 4`, `2F32 = a & 8`; `2F2C = 2F2E = 2F30 = −1`.
- Typ 4: 0x1A / 0x1B / 0x1C → Gegenstand 0x21 / 0x10 / 0x22.
- Typ 5, 6: beteiligte Figuren auf Sequenz 0 (0x98 nur, wenn `2F40 ≠ 0`).
- Typ 7: 0xA → `2F26 = 4`; 0xB → `2F26 = 5`; 0xC → `2F36 = 0`, `2F24 = 1`, `panel_lock`,
  Gruppe 0x98 verstecken, `speaker_set_object2(1, 0, 0x98)`, 0x98 auf Knoten 0xBB8 setzen
  (Graph 1, Richtung 1), zu 0xBB9 laufen.
- Typ 8: `2F2A = 0`, `2F28 = 1`, `2F26 = 1`, dann nach `a` (Tabelle `0451`): −1 → `2F26 = 2F28 = 0`;
  1 → `2F26 = 3`; 2 → `2F28 = 2`; 3 → `2F26 = 2`, `2F2A = 1`.
- Typ 9: je beteiligte Figur die neue Sequenz setzen, wenn sie sich geändert hat
  (0x98 über `2F40` ohne Nullprüfung).
