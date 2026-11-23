# Aufzug (Raum 36, Modul `2715`)

Raumtabelle: Art 2, Aktionstabelle `3446:0B30` (3 Einträge), Handler `2715:0095`.
Zusammenspiel mit den Fluren: [corridor.md](corridor.md) (`2F8C`/`2F8E`).
Port: `src/engine/m2715.cpp`. Test: `tests/re/test_lift_vs_original.py`.

## Betreten (`room36_main`, `2715:0095`)
1. Eingang `200A` in 64h…6Dh (Aufzugstür eines Flurs): `2F8E = 200A − 64h` (Stockwerk).
2. `room_enter`, `room_setup(200C, 1)`, `action_mark_skippable` (`2D46 |= 8`).
3. `200E = 200C`, `200A = 0`.
4. Ebenen einrichten:
   - Ebene 64h Bild 1, Anzeige A5h Bild `2F8E`.
   - Gruppe A3h zeigen.
   - Sprite A4h Sequenz `2F8E`.
5. `room_show`, Schleife wie üblich bis `200A ≠ 0`.
6. Danach Gruppe A3h verstecken und `room_leave`. **Erst dann** `ani_save_state` (andere
   Reihenfolge als in den übrigen Räumen).
7. Ist `200A` in 64h…6Dh: `2F8C = 200A − 64h`. Danach `room_unload`.

## Aktionen
| Handler | Wirkung |
|---|---|
| `0007` Verb 13, Gruppe 9 (Knöpfe) | `200A = 2D3C`, `200C = 200E`. Den Knopf unter den Ausgängen von Raum 36 suchen (`3181:0999+i`, i < 10h) → `200C = Zielraum` (`3181:09A9+i`). Ist das Ziel der eigene Raum oder kein Flur (Art ≠ 2): `200C = 200E`, `200A = 0`. Geräusch 5, Rückgabe 1. |
| `0079` Verb 4, Gruppe 9 | Verb 13, Rückgabe 5 |
| `0087` Verb 0, Gruppe 9 | Verb 13, Rückgabe 1 |
| `0164` | ANI-Ereignis: leer |
