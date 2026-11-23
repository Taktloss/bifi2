# Raum 25 „VIP-Lounge“ (Modul `2624`)

Raumtabelle: Art 1, Aktionstabelle `3446:08C0` (10 Einträge), Handler `2624:0157`,
Dialogereignisse `2624:032D`, ANI-Ereignis `2624:0281`. Alle Nummern hexadezimal.
Port: `src/engine/m2624.cpp`. Test: `tests/re/test_room25_vs_original.py`.

## Variablen
| Var | Bedeutung (aus dem Code) |
|---|---|
| `2BC9` | Tür/Figur 0x79 erledigt (Gegenstand 4 benutzt) |
| `2BCA` | Dialogzähler „öffnen 0x79“ (Bäume 0–3) |
| `2BD7` | Begrüßung beim ersten Betreten erfolgt (dabei auch `2BA8 = 1`) |
| `2BD8` | Dialogzähler „benutzen −4 mit 0x79“ (Bäume 0xB–0xE) |
Raumlokal: `2F5C`/`2F5E` (Sequenz neu/zuletzt), `2F60` Sprechmodus (0 keiner, 1 Figur 0x9E,
2 Spielerin, 3 Figur 0xF1, 4/5 Abschluss), `2F62` verzögertes Geräusch (0x1F/0x20),
`2F64` Gruppe 0xF1, `2F68` Sprite 0x9E.

## Betreten (`2624:0157`)
1. `room_enter`, `200E = 200C`, `room_setup(200C, 200A)`, `2F62 = 0`.
2. `2BC9 = 0` und `2BD7 = 0`: `verb_set_target(0x79, −1, 6)`, `2BD7 = 1`, `2BA8 = 1`, Gruppe 0x1C
   verstecken. `2BC9 = 1` ohne Gegenstand 0x1C: Gruppe 0x1C zeigen (Sequenz 0). Sonst verstecken.
3. Sprite 0x40 Sequenz 0, `2F68 = Sprite 0x9E`, Sequenz 0; `DS:1F3A = 0x79` → 0.
4. `room_show`, `200A = 0`. Schleife: Eingabe; steht ein Geräusch an (`2F62 ≠ 0`) und
   `DS:1CF6 > 0x3C`: 0x1F → Geräusche 0xE, 0x14; 0x20 → Geräusch 0xA; `2F62 = 0`.
   `game_frame` bis `200A ≠ 0`; Ende wie üblich.

## Aktionen
| Handler | Verb, Objekt | Wirkung (`2BC9 ≠ 0` = erledigt) |
|---|---|---|
| `0007` | öffnen 0x79 | offen: `walk_stop(…, 2)`, nächster aus Bäumen 0–3 (`2BCA`), Rückruf löschen, 10; erledigt: 0 |
| `004C` | sprechen 0x79 | `rnd_range(7, 0xA)`, 10; erledigt: 0 |
| `0072` | benutzen 4 mit 0x79 | Baum 4, `2BC9 = 1`; erledigt: Baum 5 |
| `0098` | benutzen −4 mit 0x79 | nächster aus 0xB–0xE (`2BD8`); erledigt: Baum 5 |
| `00C7` | benutzen −5 mit 0x79 | `rnd_range(0xF, 0x11)`; erledigt: `walk_stop(…, 0)`, Baum 5 |
| `00FB` | benutzen 0xD mit 0x79 | `rnd_range(0x12, 0x14)`; erledigt: Baum 5 |
| `0121` | sprechen 0x9E | `rnd_range(0x15, 0x18)` |
| `013C` | benutzen 0xD/−4/−5 mit beliebigem Objekt | `rnd_range(−0x25, −0x23)` |
Rückgabe sonst 10.

## ANI-Ereignis (`2624:0281`)
- −1: Geräusche 0x2C, 0x2C, 0xA; Gruppe 0x1C zeigen, Sequenz 1.
- −2: Geräusche 0xE, 0xE, 0xA; Spielfigur `walk_stop(…, 2)`.
- −3: 0x9E Sequenz 0, Sprite 0x40 Sequenz 1, Geräusche 0x2C, 0x2C; Gruppe 0xF1 verstecken.

## Dialogereignisse (`2624:032D`, Sprungtabelle `055F`)
- Typ 0: `a & 2` → `2F60 = 2`, `2F5E = 2F5C = −1`; sonst `a & 4` → `2F60 = 1`, `2F5E = −1`; sonst `2F60 = 0`.
- Typ 5, 6: `2F60 = 1`: 0x9E Sequenz 0.
- Typ 7 (Werte `0543`): 0xA → `2F64 = layer_group_show(0xF1)`, Spielfigur zu Knoten 0xFA0
  (Richtung 1), `2F5C = 3`, Sprite 0x79 Sequenz 1, `2F60 = 3`; 0xB → `2F5C = 2`; 0xC → `2F60 = 4`,
  0xF1 Sequenz 4, 0x9E Sequenz 2; 0xD → `2F60 = 5`, Geräusch 0x2D, 0xF1 Sequenz 5; 0x1E → Geräusch
  0x2A zweimal; 0x1F → Geräusche 0xE, 0xE, 0x14, 0x14, `1CF6 = 0`, `2F62 = 0x1F`; 0x20 → Geräusche
  0xE, 0xE, `1CF6 = 0x1E`, `2F62 = 0x20`.
- Typ 8: `2F60 = 1`: `2F5C = 1` bei `a = 2`, sonst 0; `2F60 = 3`: `2F5C = 1` bei `a = 1`, sonst 0.
- Typ 9: `2F60 = 1` bzw. 3: ändert sich `2F5C`, `2F5E = 2F5C` und Sequenz auf 0x9E bzw. 0xF1.
- Übrige Typen: nichts.
