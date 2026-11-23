# Rolltext (XP01 `1284`)

Nur von Raum 26 (Modul `267B`) benutzt. Port: `src/engine/m1284.cpp`, Test
`tests/re/test_room26_vs_original.py`. Texte: Zeigertabelle `DS:0BCE` (NULL-terminiert,
Länge per `wstrlen`); das erste Zeichen jeder Zeile ist ein Formatcode (Tabelle `1284:027A`).

## Aufbau (`roll_build`, `1284:015E`)
Zeilentabelle (`DS:1D2E`, je 8 Byte `{int x, int y, char far *text}`, Ende: text = NULL).
Startwert y = 0x35; je Code:
| Code | sichtbar | Vorschub y | Farbe beim Zeichnen |
|---|---|---|---|
| `c` | ja, zentriert | 0x0E | 0x66 |
| `n` | ja, zentriert | 0x10 | 0x76 |
| `p` | ja, zentriert | 0x14 | 0x74 |
| `.` | nein | 4 | – |
| `/` | nein | 8 | – |
| `*`, `+`, `-` | nein | 0 (Pausenmarke, s. u.) | – |
| sonst | nein | 0x10 | – |
Zentrierung: `x = 0x67 + (0x72 − text_width(text+1)) / 2`; unsichtbare Zeilen x = −1.
Rückgabe: y nach der letzten Zeile (Gesamthöhe).

## Rollen (`roll_seek`, `1284:0001`) und Zeichnen (`roll_draw`, `1284:0079`)
- `roll_seek(pos)`: rückt die erste Zeile vor, solange die nächste Zeile `y ≤ pos` hat;
  liefert die Summe der Pausen der dabei überschrittenen Marken (`*` 0x50, `+` 0x28,
  `-` 0x14) – der Raum nutzt sie mal 3 als Wartezähler in Takten seines Rückrufs
  ([rooms/room26.md](rooms/room26.md));
  `DS:1D28 = pos`. Ist `pos` kleiner als die erste Zeile, Neustart am Tabellenanfang.
- `roll_draw()`: Clip-Rechteck (`DS:19E4`) vorübergehend auf x 0x67…0xD9, y 0x11…0x46;
  jede sichtbare Zeile bei `y − pos + 0x11` mit `text_draw` (Farbe nach Code,
  Textzeiger + 1), bis y ≥ 0x46; danach altes Clip-Rechteck zurück.
- `roll_free()`: Tabelle freigeben.
