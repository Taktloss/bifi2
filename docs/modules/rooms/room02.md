# Räume 2 und 3 – Übergangsszenen (Module `209A`, `20A7`)

Kurze Szenen ohne Aktionen und Dialoge; die Animation der Ebene 0xF0 meldet über ANI-Ereignisse,
wann es weitergeht. Alle Nummern hexadezimal. Port: `src/engine/m209a.cpp`.
Tests: `tests/re/test_room02_vs_original.py`, `test_room03_vs_original.py`.

Beide rufen `room_setup(200C, 200A)` **ohne** vorher `200E = 200C` zu setzen; `200E` ist beim
Aufbau also noch der vorherige Raum und wird erst nach `room_show` überschrieben.

## Raum 2 (`209A`)
- Betreten (`0001`): 0xF0 Sequenz 1, wenn man aus Raum 0x1A kommt, sonst 0. `2BCE < 2` → 2.
  Panel sperren, `cursor_disable`, `room_show`, Standardschleife.
- ANI (`0097`, Tabelle `00D2`): 0x64 → Raum 0x1A, Eingang 0x7A; 0x65 → Raum 3, Eingang 0x7F;
  0x66/0x67 → Geräusch 0x2E.

## Raum 3 (`20A7`)
- Betreten (`000A`): `si = (200E = 2)`; Sprite von `layer_set_frame(0xF0, −1)` merken. Aus Raum 2:
  Spielfigur ausblenden (Byte `1770 |= 2`, `sprite_mark_dirty`), Sprite Sequenz 1. Sonst
  `2D4A = 0x7F`, Spielfigur zu 0x7F (Richtung 0). Panel sperren, `cursor_disable`, `room_show`.
- Schleife: nicht aus Raum 2 und Spielfigur auf `2D4A` → `2D4A = 0`, ausblenden, Sequenz 0.
- ANI (`0106`, Tabelle `0156`): 0x64 → Raum 2, Eingang 0x7F; 0x65 → 0xF0 verstecken, Spielfigur
  wieder zeigen (`1770 &= ~2`), `exit_walk_start(0x71)`; 0x66/0x67 → Geräusch 0x2E.

## Prüfstand
ANI-Ereignisse per Differenztest; Betreten nur per Codelesen (UNVERIFIED gegen das Original).
