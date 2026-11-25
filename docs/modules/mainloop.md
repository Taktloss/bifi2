# Hauptprogramm `xp01_main` (XP01 `1060:000A`)

Port: `Xp01::xp01_main` u. a. in `src/engine/m1060.cpp`; Start im Programm mit `bifi2 --engine`.
Test: `tests/re/test_m1060_main_vs_original.py` (Raumauswahl, Hilfsroutinen). `xp01_main` selbst
läuft nur im Engine-Lauf (Raumhandler, Endlosschleife).

## Ablauf
1. Option `3` der Kommandozeile (`cmdline_option(3181:0000, 3)`): Wert 8…18h → `DS:02BA`.
2. `sys_init`, Soundtreiber `0x44A(3Ch)`, `game_init_resources`, `panels_load`.
3. Speicherprobe: `xalloc` 32000h (Digitalton), 25800h (Musik) bzw. 23000h, sofort `mem_free2`.
4. `#MemStat` (`DS:1F38 & 8`): `DS:1EDC = 27Fh − mem_max_free/1024 − DS:006F/64`, `DS:1EDA = 0`;
   liegt `DS:023A` (XP01STAT.DMP) vor, überschreiben dessen erste zwei Wörter beide Werte.
5. `DS:200E = −1`, `DS:200A = 0`, `savegame_load_all`; Rückpuffer `*DS:1D24` = 320×200
   (Pixel ab +8), `surf_set`, `surf_clear(0)`, `panel_init`; `DS:200E = −1`; `options_menu`.
6. Hauptschleife, solange `DS:200C ≥ 0`:
   - Raum ≥ 5Ch oder Art (`3181:0007 + 44h·n + 7`) = 0 → `main_special_state` (`04BF`).
   - sonst (`DS:1F38 & 4000h` → `timer_set_base_rate(FFFFh)`) Handler `+33h` aufrufen; danach
     `DS:200C = DS:200E` → `main_room_repeat` (`054A`), `DS:200C = −3` → `main_room_back` (`05A3`).
7. `cfg_write`; mit `#MemStat` XP01STAT.DMP schreiben (beide Wörter, Texte `DS:0247/0255/0261/026D`,
   Werte über `utoa_static`/`itoa_static` und `dos_write_line`, Name des Raums `+37h`).
8. `fatal_exit(NULL)` = normales Programmende.

## Raumauswahl
- `main_special_state` (`04BF`, far): ab `DS:200C` den ersten Raum der Art 1–5 suchen (Tabelle
  `0540`). Art 5 → dieser Raum, `DS:200A = 0`. Art 1–3 → dieser Raum, `DS:200A` = erster
  Ausgang (`+09`) von `DS:200E`. Art 4 und andere werden übersprungen. Hinter der Tabelle: der
  erste Raum unter `DS:200C` mit Art 1–3, sonst `DS:200C` selbst.
- `main_room_repeat` (`054A`, near): Ausgang `DS:200A` (über 2000 → −2000) unter den 15 Ausgängen
  von `DS:200E` suchen; Treffer → `DS:200C` = Ziel (`+19h`).
- `main_room_back` (`05A3`, near): `DS:200A` = erster Ausgang von `DS:200E`.

## Abweichungen
- `main_room_repeat` mit `DS:200A ≤ 0`: das Original vergleicht mit dem CX, das der Raumhandler
  hinterlässt (nicht initialisiert). Der Port nimmt FFFFh (passt zu keinem Byte). UNVERIFIED,
  welche Werte im Spiel vorkommen.
- `#MemStat` erst nachträglich gesetzt: das Original schreibt dann ein nicht initialisiertes DI;
  der Port nimmt 0.
- `timer_set_base_rate` gibt im Port 0 zurück (UNVERIFIED, kein Aufrufer nutzt den Wert).
