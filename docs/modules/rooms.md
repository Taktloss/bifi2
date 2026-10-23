# Räume und Raummodule (XP01)

Erzeugt aus der Raumtabelle `3181:0000` (Format: [STRUCTURES.md](../STRUCTURES.md)),
Skript `re/private` (lokal). Spalten: Raum, Art, Name (aus dem Spiel, Kennung), Raumhandler
(+2C), Aktionstabelle (+34) mit Anzahl Einträge, Dialogereignis-Handler (+38);
Offsets relativ zu `3181:0007 + n·0x44`.
Labyrinthzellen 40–90 (Art 4) nutzen bis auf 41 und 46 alle `2746:0226`/`3446:0BA4`.

| Raum | Art | Name | Handler | Aktionen | Handler 2 |
|---|---|---|---|---|---|
| 1 | 5 | Kaffee | `207A:0020` | – | `207A:01AA` |
| 2 | 7 |  | `209A:0001` | – | – |
| 3 | 7 |  | `20A7:000A` | – | – |
| 4 | 1 | Pforte | `20BC:0196` | `3446:0000` (11) | `20BC:030C` |
| 5 | 1 | Vorzimmer | `2117:02A6` | `3446:00B0` (19) | `2117:050A` |
| 6 | 7 |  | `2187:0005` | – | – |
| 7 | 1 | Rambowsky | `21B0:0223` | `3446:01D0` (27) | `21B0:06B4` |
| 8 | 1 | Jones 1 | `2258:0005` | – | `2258:035E` |
| 9 | 1 | Jones 2 | `22C1:0162` | `3446:03BA` (8) | `22C1:060B` |
| 10 | 1 | Enterhaken - Brücke | `2340:0018` | `3446:04A0` (1) | `2340:012A` |
| 11 | 1 | Enterhaken - Maschinenraum | `2379:0015` | `3446:04C0` (1) | `2379:01CE` |
| 12 | 1 | Bi-Fi | `23CD:0009` | – | `23CD:0172` |
| 13 | 7 |  | `23FA:0008` | – | – |
| 14 | 1 | Dino Zoo | `2407:00E5` | `3446:04E0` (5) | `2407:02C0` |
| 15 | 1 | Technik | `245B:00F1` | `3446:0540` (6) | `245B:019E` |
| 16 | 1 | Requisite | `2485:00D0` | `3446:05B0` (4) | `2485:02C8` |
| 17 | 1 | Denkfabrik | `24DE:0059` | `3446:0600` (5) | `24DE:0133` |
| 18 | 2 | Flur Erdgeschoß | `24F9:00EB` | `3446:0660` (9) | – |
| 19 | 2 | Flur 1. Stock | `24F9:00EB` | – | – |
| 20 | 1 | Tontechnik | `2523:00C0` | `3446:06F0` (3) | `2523:01DA` |
| 21 | 1 | SFX | `254F:00BD` | `3446:0730` (2) | `254F:0146` |
| 22 | 1 | Maske | `256B:02A5` | `3446:0760` (15) | `256B:0379` |
| 23 | 1 | Kantine | `25A5:0093` | `3446:0840` (2) | `25A5:0254` |
| 24 | 1 | Schlönstadt's Büro | `25EB:00B8` | `3446:0870` (4) | `25EB:0243` |
| 25 | 1 | VIP-Lounge | `2624:0157` | `3446:08C0` (10) | `2624:032D` |
| 26 | 1 | Vorführraum | `267B:0085` | `3446:099E` (5) | `267B:01FE` |
| 27 | 1 | Öliens | `26A0:00E9` | `3446:0A00` (6) | `26A0:0271` |
| 28 | 1 | Öliens-Halle | `26D7:00AA` | `3446:0A70` (6) | `26D7:0130` |
| 29 | 1 | 08-15 | `26EB:0058` | `3446:0AE0` (4) | `26EB:014B` |
| 30 | 2 | Flur 7. Stock | `24F9:00EB` | – | – |
| 31 | 2 | Flur 2. Stock | `24F9:00EB` | – | – |
| 32 | 2 | Flur 3. Stock | `24F9:00EB` | – | – |
| 33 | 2 | Flur 4. Stock | `24F9:00EB` | – | – |
| 34 | 2 | Flur 5. Stock | `24F9:00EB` | – | – |
| 35 | 2 | Flur 6. Stock | `24F9:00EB` | – | – |
| 36 | 2 | Lift | `2715:0095` | `3446:0B30` (3) | – |
| 39 | 7 |  | `272B:0009` | – | – |
| 41 | 4 | Schlönstadt's Gefängnis | `2776:0022` | `3446:0BE0` (2) | `2776:01C0` |
| 46 | 4 |  | `27A9:008F` | `3446:0C10` (2) | `27A9:0192` |
| 91 | 6 |  | `1EE6:0523` | – | – |

Raumhandler und Aktionshandler sind die eigentliche Spiellogik (Phase 4, `GAMELOGIC.md`).
Art-Werte: 1 = Raum, 2 = Flur (gemeinsamer Handler `24F9`), 4 = Labyrinthzelle,
5 = Kaffee (Startszene?), 7 = Zwischensequenz ohne Namen (UNVERIFIED).

## Labyrinth (Räume 40–90, Modul `2746`)
Belege: `2746:0226` (Raumhandler), `01FE`/`00F6`/`00A4` (Entfernungen), `0188` (Richtungen),
`0016` (Aktion „Hinweis“).
- Zellen laden die Raumdaten von Eintrag 38 (`room_load`: Art 4 → BFROOM-Eintrag 26h;
  Flure Art 2 → 25h).
- Beim ersten Betreten (Marker `3446:0B70 = 0x58`) wird ein Wegweiser berechnet:
  `3446:0B70…0BA2` (je Raum 40–90 ein Byte) mit 0xFE füllen, Raum 41
  („Schlönstadt's Gefängnis“) = 1, dann rekursive Ausbreitung über die Ausgänge 0–3 jeder
  Zelle (Raumtabelle +12): Nachbar erhält `d+1`, wenn sein Wert größer ist
  (`2746:00A4`, Reihenfolge Ausgang 0,1,2,3, Tiefensuche).
- Danach (`2746:0188`, Räume 90 abwärts bis 40) je Zelle den **ersten** Ausgang
  (0–3, 4 = keiner) suchen, der zu einer Zelle mit Wert `d−1` führt, und das Feld damit
  überschreiben (über einen Stackpuffer; kopiert werden 0x34 Byte, eines mehr als
  beschrieben, `2746:01E5`: das nicht initialisierte Byte landet in `3446:0BA3` –
  Original-Bug-Kandidat, Auswirkung UNVERIFIED). Ergebnis: Richtung zum Gefängnis je Zelle.
- Aktion (`2746:0016`): spricht Dialogbaum `DS:18AC[Richtung]` und markiert bei
  Ausgang 6Eh–71h über `1FE3:088A` (UNVERIFIED Wirkung).
- Raum 79 (0x4F) beim ersten Besuch (`DS:2BCF = 0`): Figur läuft automatisch zu Objekt
  0x40 mit Verb 1 (`2746:024B`).
