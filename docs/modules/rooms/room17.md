# Raum 17 „Denkfabrik“ (Modul `24DE`)

Raumtabelle: Art 1, Aktionstabelle `3446:0600` (5 Einträge), Handler `24DE:0059`,
Dialogereignisse `24DE:0133`, kein ANI-Handler. Alle Nummern hexadezimal.
Port: `src/engine/m24de.cpp`. Test: `tests/re/test_room17_vs_original.py`.

## Variablen
| Var | Bedeutung (aus dem Code) |
|---|---|
| `2BBE` | Zustand Figur 0x94: 0 abwesend, 1 → beim Betreten Begrüßung (`verb_set_target(0x94, 1, 3)`), 2, 3 (bei `2BA6 = 2`), 4 (bei `2BA6 = 3`: Gruppe 0xF0 sichtbar, 0x94 weg) |
| `2BA6` | Fortschritt aus Raum 23 |
| `2BA7` | 0xF0 angesehen |
Raumlokal: `2F06` (zuletzt gesetzter Wert), `2F08` (Sprecher 2 beteiligt), `2F0A` Gruppe 0x94.

## Betreten (`24DE:0059`)
1. `room_enter`, `200E = 200C`, `room_setup(200C, 200A)`.
2. `2BBE ≠ 4` und `2BA6 = 3`: Gruppe 0xF0 zeigen, `2BBE = 4`. Sonst: `2BBE = 1` →
   `verb_set_target(0x94, 1, 3)`, `2BBE = 2`; `2BBE = 2` und `2BA6 = 2` → `2BBE = 3`.
3. `2BBE` weder 0 noch 4: `2F0A = layer_group_show(0x94)`, Sequenz 0; sonst Gruppe 0x94 verstecken.
4. `room_show`, `200A = 0`, gemeinsame Raumschleife.

## Aktionen
| Handler | Verb, Objekt | Wirkung |
|---|---|---|
| `0000` | sprechen 0x42, 0x43, 0x44 | `rnd_range(0, 2)` |
| `001B` | ansehen 0xF0 | `2BA7 = 1`, Rückgabe 0 (Standardtext) |
| `0027` | sprechen 0x94 | `2BBE = 2` → `rnd_range(4, 6)`; `= 3` → `rnd_range(7, 8)`; sonst nichts |
Rückgabe sonst 10.

## Dialogereignisse (`24DE:0133`, Sprungtabelle `01A1`)
- Typ 0: `2F08 = a & 2`, `2F06 = −1`.
- Typ 5, 6: ist `2F08 ≠ 0`: Sequenz 0, `2F08 = 0`.
- Typ 8: ist `2F08 ≠ 0` und `a ≠ 2F06`: `2F06 = a`, Sequenz `a + 1`.
- Typ > 8 und übrige: nichts.
