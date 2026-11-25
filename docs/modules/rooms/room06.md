# Räume 6, 13 und 39 – Fahrstuhlszenen (Module `2187`, `23FA`, `272B`)

Kurze Szenen ohne Aktionen und Dialoge: Ein Aufzug fährt, Geräusche laufen in Schleife, die
Animationen melden über ANI-Ereignisse. Alle drei rufen `room_setup(200C, 200A)` ohne vorheriges
`200E = 200C` (wie Räume 2/3), danach Panel sperren, `cursor_disable`, `room_show`,
`200E = 200C`, `200A = 0`. Alle Nummern hexadezimal. Port: `src/engine/m2187.cpp`.
Tests: `tests/re/test_room06/13/39_vs_original.py`.

Treiberaufrufe ([../sound.md](../sound.md)): `2975:0436` = DMA-Einsprung 18, hier mit 0 und nur bei
digitaler Ausgabe (`DS:02B0 ≠ 0`; Wirkung UNVERIFIED, `snd_stop_sfx` ruft ihn mit 1);
`2975:044A` = DMA-Einsprung 22, Geräuschlautstärke setzen, liefert den alten Wert.

## Raum 6 (`2187`)
- Betreten: `2D4A = 0x7F`, Spielfigur zu 0x7F (Richtung 0). `2DAA = layer_set_frame(0xF0, −1)`;
  `DS:183E ≠ 0` (Fahrt schon erfolgt): 0xF0 Sequenz 2, 0xF1 Sequenz 1; sonst beide 0.
- Schleife: `183E ≠ 0` und Spielfigur auf `2D4A` → `2D4A = 0`, Spielfigur ausblenden
  (`1770 |= 2`), 0xF0 Sequenz 3. Motorgeräusch nach `2DB2`: 1 (anfahren) / 2 (bremsen) und
  `1CF6 > 0x32`: `2DB0` um 1 erhöhen (bis 0x1E) bzw. senken (bis 0), `1CF6 = rnd_range(2DB0, 2DB0 + 0xA)`,
  Geräusch 0x10.
- ANI (Tabelle `028B`, 0x64–0x6D): 0x64 `2DB2 = 1`, `2DB0 = 0`, `1CF6 = rnd_range(0, 0xA)`, Geräusch 0x10;
  0x65 `2DB2 = 0`, Einsprung 18, Geräusch 0x11; 0x66 Geräusch 0xE, `2DB2 = 2`, `2DB0 = 0x1E`,
  `1CF6 = rnd_range(0x1E, 0x28)`, Geräusch 0x10; 0x67 `2DB2 = 0`; 0x68 0xF0 Sequenz 1;
  0x69 `2DAE = 0`, `2DB2 = 3`, Geräusch 0xF; 0x6A Einsprung 18, `2DB2 = 0`, Geräusch 0xE, `183E = 1`;
  0x6B `2DAE = 0`, `2DB2 = 4`, `1CF6 = rnd_range(1, 0xA)`, Geräusch 0xE; 0x6C Raum 0x27, Eingang 0x7F;
  0x6D `2DAE` erhöhen, Geräusch 0xF bei ungeradem Wert oder (`2DB2 = 4` und Wert mod 4 = 2).

## Raum 13 (`23FA`)
- Betreten: 0xF0 Sequenz 0, `2EBE = 0`, Geräusch 0xF, Standardschleife.
- ANI: 0x64 Einsprung 18, Geräusch 0xE; 0x65 Raum 0x1C, Eingang 0x72; 0x66 Geräusch 0xF, wenn der
  Zähler `2EBE` vor dem Erhöhen nicht durch 4 teilbar ist.

## Raum 39 (`272B`)
- Betreten: 0xF0 und 0xF1 Sequenz 0, `2F96 = 2F98 = 2F92 = 0`, `1CF6 = 0`, Geräusche 0x10, 0xF, `2F94 = 0`.
- Schleife: `1CF6 > 0x32` → `2F98 ≠ 0`: `2F96 −= 2` (solange > 1), sonst `2F96 += 1` (bis 0x1E);
  `1CF6 = rnd_range(0x23, 0x2D)` bei `2F92 ≠ 0`, sonst `rnd_range(2F96, 2F96 + 0xA)`; Geräusch 0x10.
- ANI (Tabelle `01AE`): 0x64 `2F92 = 1`, `2F90` = alte Lautstärke (Einsprung 22 mit 0x64),
  `1CF6 = 0x32`, Geräusch 0xE zweimal; 0x65 Raum 0xD, Eingang 0x7F; 0x66 bei `2F92` Geräusch 0xF
  zweimal, dann `2F94` erhöhen und bei Wert mod 4 ≠ 0 Geräusch 0xF; 0x67 `2F92 = 0`, Geräusch 0xE,
  Lautstärke `2F90` zurück, `2F98 = 1`.

## Prüfstand
ANI-Ereignisse per Differenztest; Betreten und Schleifen nur per Codelesen (UNVERIFIED gegen das Original).
