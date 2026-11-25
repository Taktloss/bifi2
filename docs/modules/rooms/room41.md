# Labyrinthzellen 41 und 46 (Module `2776`, `27A9`)

Eigene Module für die beiden Labyrinthzellen mit Rätseln (alle anderen Zellen 40–90: `2746`,
siehe `maze.md`). Alle Nummern hexadezimal. Port: `src/engine/m2776.cpp`. Tests:
`tests/re/test_room41_vs_original.py`, `tests/re/test_room46_vs_original.py`.

## Zelle 41 – Wächter (`2776`)
Aktionen: `0002` Text 3, `0012` Text 9 (beide Rückgabe 10).

**Betreten (`0022`)**: `room_setup`, `action_mark_skippable`, `2F9C = 0`. Erstbesuch
(`2BD0 = 0`): `2FA2 = show(0xF4)`, Sprecher 1 = dieses Objekt, Panel sperren, Sequenz 0,
0xF8 verstecken, `verb_set_target(0xFA0, 0, 2)`, `2BD0 = 1`. Sonst 0xF4 verstecken, 0xF8 zeigen.
Tür: `p = layer_set_frame(0x72, 1)`, `sprite_sync_zone(p)`, Byte `*p = 4` (beim Verlassen 0).
Schleife: bei `2F9C = 3` Wächter (`2F9E`) nach Knoten (`+0x28`): 0xBB9 → weiter zu 0xBBA,
Spielfigur anhalten, Tür Sequenz 1; 0xBBA → Tür Sequenz 0, weiter zu 0xBBB; 0xBBB → vom Graphen
nehmen, `2F9C = 0`, Panel entsperren.

**Dialogereignisse (`01C0`, Tabelle `0325`)**: `2F9C` = Zustand (0 aus, 1 Gespräch, 2 Wächter
spricht, 3 Wächter geht).
- Typ 0: `a & 2` → `2F9C = 1`, `2FA2` Sequenz 0; sonst `2F9C = 0`.
- Typ 1/3: bei `2F9C = 2` Sequenz 1. Typ 2: bei `2F9C = 2` Sequenz 0. Typ 4–6: nichts.
- Typ 7 (Tabelle `031B`, a − 0xA): 0xA `2D4A = 0xF8`, Spielfigur nach 0xF8 (Richtung 0);
  0xB Panel entsperren, `walk_to_node(0)`, Sequenz 1; 0xC Spielfigur anhalten, Sequenz 0;
  0xD `2F9C = 2`, `2D4A = 0xFA0`, Spielfigur nach 0xFA0 (3), 0xF4 → 0xF8, `2FA2 = show(0xF6)`
  als Sprecher 1, Sequenz 1; 0xE `2F9C = 3`, Panel sperren, Spielfigur anhalten, 0xF6
  verstecken, `2F9E = room_find_object(0xFE)` als Sprecher 1 (`speaker_set_object2`), auf
  Graph 1 Knoten 0xBB8 setzen, Lauf nach 0xBB9.

## Zelle 46 – Gitter (`27A9`)
- `0005` (Durchgang 0x73): `2BD6 = 1` → Sprite 0x73 Sequenz 1, `1F3A = 0x73`, `2D6C = 2`,
  Rückgabe 0xC; sonst `2D3E = 0`, `2D66 = NULL`, Rückgabe 0.
- `004A` (0xF9): ohne Gegenstand 0x1B Text 0xA; mit und `2BD6 = 0` → `2BD6 = 1`, 0xF9
  Sequenz 1, Text 0xB; sonst Text 0xC. Rückgabe 10.

**Betreten (`008F`)**: 0xF9 Sequenz `2BD6 = 1 ? 1 : 0`; Durchgang wie Tür in Zelle 41 (Byte 4);
Eingang 0x73 → `layer_set_frame(0x73, −1)`, `1F3A = 0x73`. `2FA6 = 0`. Schleife: `2FA6 ≠ 0`
und `1CF6 > 0x32` (vorzeichenlos) → `2FA6−−`, `1CF6 = rnd_range(0, 0x1E)`, Geräusch
`rnd_range(5, 7)`.

**Dialogereignis (`0192`)**: nur Typ 7: a = 0x1E → `2FA6 = 0xA`, Geräusch 5,
`1CF6 = rnd_range(0, 0x1E)`; a = 0x1F → Geräusch 0x19.

## Prüfstand
Aktionen und Dialogereignisse per Differenztest (Zelle 41: 404 Fälle, Zelle 46: 301 Fälle,
0 Abweichungen; vollständig abgedeckt). Betreten-Funktionen nur per Codelesen (UNVERIFIED gegen
das Original); Engine-Lauf zeigt beide Zellen korrekt.
