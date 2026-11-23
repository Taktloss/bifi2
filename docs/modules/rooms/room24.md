# Raum 24 „Schlönstadt's Büro“ (Modul `25EB`)

Raumtabelle: Art 1, Aktionstabelle `3446:0870` (4 Einträge), Handler `25EB:00B8`,
Dialogereignisse `25EB:0243`, ANI-Ereignis `25EB:0226`. Alle Nummern hexadezimal.
Port: `src/engine/m25eb.cpp`. Test: `tests/re/test_room24_vs_original.py`.
`25EB:0000…000E` sind noch Daten des vorigen Moduls (Sprungtabelle), der erste Handler
beginnt bei `000F`.

## Variablen
| Var | Bedeutung (aus dem Code) |
|---|---|
| `2BA6` | Fortschritt (gesetzt in Raum 7 und 23); hier nur `= 2` und `< 2` abgefragt |
| `2BC6` | Auftritt der Figur 0xF0 hat stattgefunden |
| `2BC7` | 1 nach Sprechen mit 0x9A (bei `2BA6 = 2`); 2 (aus Raum 23) → Szene beim Betreten; 3 danach |
| `2BC8` | Objekt 0x9B schon angesehen |
| `2B9E` | Objekt 0x9D angesehen, Gegenstand 0x28 erhalten (auch von Raum 5 gelesen) |
| `2BBF` | beim Auftritt von 0xF0 auf 0 gesetzt |
Raumlokal: `DS:2F48` (Figur 0xF0 läuft hinaus), `2F4A`/`2F4C` (Sequenz von 0xF0 neu/zuletzt),
`2F4E` (Sprecher 2 beteiligt), `2F50` (Objekt 0xF0), `2F54` (Sprite 0xF2), `2F58` (Gruppe 0xF0).

## Betreten (`25EB:00B8`)
1. `room_enter`, `200E = 200C`, `room_setup(200C, 200A)`, `2F48 = 0`, `2F54 = Sprite 0xF2`.
2. Ist `2BA6 = 2` und `2BC6 = 0`: `panel_lock`, `2F58 = layer_group_show(0xF0)`,
   `2F50 = room_find_object(0xF0)`, `verb_set_target(0xFA0, 3, 0)` (obj ≥ 100h: Spielfigur
   läuft zu Knoten 0xFA0, Richtung 3, dann Baum 0), `2BC6 = 1`, `2BBF = 0`.
3. Sonst Gruppe 0xF0 verstecken; ist `2BC7 = 2`: `panel_lock`, Baum 2, Sprite 0xF2
   Sequenz 1, Spielfigur `walk_stop(…, 2)`.
4. `room_show`, `200A = 0`. Schleife: Eingabe; läuft 0xF0 hinaus (`2F48`):
   - Knoten 0xBB9 → Sprite 0x6E Sequenz 1, 0xF0 läuft zu 0xBBA, Spielfigur `walk_stop(…, 1)`.
   - Knoten 0xBBA → Sprite 0x6E Sequenz 2, `panel_unlock`, `2F48 = 0`.
   Dann `game_frame`, bis `200A ≠ 0`; Ende wie üblich (`ani_save_state`, `room_leave`,
   `room_unload`).

## Aktionen
| Handler | Verb, Objekt | Wirkung |
|---|---|---|
| `000F` | sprechen 0x9A, benutzen 0x9A | `2BA6 = 2`: `panel_lock`, Baum 1, `2BC7 = 1`, Sprite 0xF2 Sequenz 1. Sonst Zufallsbaum `rnd_range(7, 0xA)` (`2BA6 < 2`) bzw. `rnd_range(0xB, 0xE)` |
| `0064` | ansehen 0x9B | erstes Mal Baum 3 (`2BC8 = 1`), sonst Baum 4 |
| `008A` | ansehen 0x9D | erstes Mal Baum 5, Gegenstand 0x28, `2B9E = 1`; sonst Baum 6 |
Rückgabe immer 10.

## Dialogereignisse (`25EB:0243`, Sprungtabelle `0383`)
- Typ 0: `2F4E = a & 2`, `2F4C = −1`.
- Typ 4 (Knoten): 0x1F → Raumwechsel `200C = 0x17` (Kantine), `200A = 0xFA0`;
  0x21 → Gegenstand 0x25.
- Typ 5, 6: ist `2BC7 = 2`: `2BC7 = 3`, `panel_unlock`. Immer Sprite 0xF2 Sequenz 0.
- Typ 7: 0xA → `2F4A = 1`; 0xB → `2F4E = 0`, `2F48 = 1`, Gruppe 0xF0 verstecken, 0xF0 auf
  Knoten 0xBB8 setzen (Graph 1, Richtung 1), zu 0xBB9 laufen, `speaker_set_object2(1, 0, 0xF0)`,
  Spielfigur `walk_stop(…, 0)`, `panel_lock`.
- Typ 8: `a = −1` oder 0 → `2F4A = 0`; `a = 1` → `2F4A = 2`.
- Typ 9: ist `2F4E ≠ 0` und `2F4A ≠ 2F4C`: `2F4C = 2F4A`, Gruppe 0xF0 Sequenz `2F4A`.
- Typ 1–3: nichts.

## ANI-Ereignis (`25EB:0226`)
Wert 100: Geräusch 0xE zweimal hintereinander.
