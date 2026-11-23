# Raum 26 „Vorführraum“ (Modul `267B`)

Raumtabelle: Art 1, Aktionstabelle `3446:099E` (5 Einträge), Handler `267B:0085`,
Dialogereignisse `267B:01FE`, kein ANI-Handler, Sequenz-/Objekt-Rückruf (+40 → `DS:2D1C`)
`267B:015B`. Alle Nummern hexadezimal.
Port: `src/engine/m267b.cpp` (Rolltext: [../textroll.md](../textroll.md), `m1284.cpp`).
Test: `tests/re/test_room26_vs_original.py`.

## Variablen
| Var | Bedeutung (aus dem Code) |
|---|---|
| `2BAD` | (aus Raum 9) Voraussetzung: Film eingelegt |
| `2BCB` | Gerät 0x9F ausgetauscht (Knoten 0x24: Gruppe 0x9F weg, 0xF0 da) |
Raumlokal: `2F6C` Wartezähler, `2F6E` Gesamthöhe des Rolltexts, `2F70` Rollposition.

## Betreten (`267B:0085`)
1. `room_enter`, `200E = 200C`, `room_setup(200C, 200A)`.
2. `2BAD = 1` und `2BCB = 0`: Ebene 0x9F Bild 1.
3. `2F6E = roll_build()`; `DS:2D34 = 3446:099A`; Pseudo-Figur `3446:0960` einhängen
   (`actor_relink`), `2F70 = 2F6C = 0`, Bit 1 von `3446:0962` löschen; `roll_seek(0)`;
   Bereich x 0x67, y 0x11, 0x72 × 0x35 als schmutzig markieren.
4. `room_show`, `200A = 0`, Schleife wie üblich; danach `actor_detach(3446:0960)`, `roll_free`,
   dann `ani_save_state`, `room_leave`, `room_unload`.

## Rückruf `267B:015B` (Sprite, Phase)
- Phase ≠ 0 (Zeichnen): ist `2F70 ≤ 2F6E` und das Textfenster schmutzig (`dirty_test`):
  `roll_draw`, Fenster wieder markieren.
- Phase 0 (Takt): läuft der Wartezähler (`2F6C ≠ 0`): herunterzählen; erreicht er 0, Geräusch
  0xA (`2F70 > 1`) bzw. 9. Dann `2F70++`, `2F6C = 3 · roll_seek(2F70)`, Fenster markieren; am Ende
  (`2F70 ≥ 2F6E`) Geräusch 0xE, `2F70 = 0`, `roll_seek(0)`.

## Aktionen
| Handler | Verb, Objekt | Wirkung |
|---|---|---|
| `0003` | ansehen 0x9F | `2BAD ≥ 1`: Baum 1 (`2BCB = 0`) bzw. 2; sonst Baum 0 |
| `0029` | benutzen 0x1F mit 0x9F (beide Reihenfolgen) | `2BAD ≥ 1`: Baum 3 bzw. 4; sonst Baum 5 |
| `004F` | benutzen 0x9F mit beliebigem Objekt | Baum 7 (`2BAD ≥ 1`) bzw. 6 |
| `006A` | benutzen 0x1F mit beliebigem Objekt | `rnd_range(−0x25, −0x23)` |
Rückgabe 10.

## Dialogereignisse (`267B:01FE`)
- Typ 4, 0x24: Gruppe 0x9F verstecken, 0xF0 zeigen, Geräusch 0x1D zweimal, `2BCB = 1`.
- Typ 7, 0x1E: Geräusch 0x1E zweimal.
