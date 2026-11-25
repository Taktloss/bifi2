# FGROUP – Containerformat

Belege: XP01 `1104:11A9` (Öffnen, Fehlermeldungen „Datei "%s" ist keine FGROUP!“,
„FDIR-Aufruf auf gepackte Datei“), `1104:1556` (Eintrag laden, „FDIR-Eintrag ist zu groß!“).
Referenzimplementierung: `tools/extract/fgroup.py`.

## Aufbau
```
uint32 offset[n];   // n = Anzahl Offsets != 0 vor dem Abschluss (in den ersten 0x1400 Byte)
uint32 0;           // Abschluss
uint32 size[n];
… Daten …
```
Ist die Datei RIB-gepackt oder liegt kein Abschluss in den ersten 0x1400 Byte, bricht das
Original mit Fehler ab. Für jeden Eintrag werden 8 Byte am Offset gelesen:

| Bedingung | Ergebnis |
|---|---|
| `size < 8` | leer (entpackte Größe 0) |
| beginnt mit `"NULL"` (4 Byte, Text „NULLPTR“) | Null-Eintrag: offset = size = 0 |
| beginnt mit `"RIB\0"` | gepackt ([rib.md](rib.md)): offset += 8, size −= 8, entpackt = Kopf-Wort |
| sonst | ungepackt |

XP00 (`1076:1136/1496`) prüft auf „NULL“ nicht und untersucht nur Einträge > 8 Byte
([xp00.md](../modules/xp00.md#fgroup-10761136-öffnen-1496-laden-161e-schließen)).

## Laufzeitstruktur (Ergebnis von `fgroup_open`)
`+00` Handle, `+02` n, `+04` Dateiname (80 Byte), `+54` far `offset[]`, `+58` far `size[]`,
`+5C` far `unpacked[]`, ab `+60` die drei Tabellen. Die Datei bleibt geöffnet.

## Vorkommen
| Datei | n | Inhalt (Stand Phase 3) |
|---|---:|---|
| `BFROOM.DAT` | 91 | Eintrag 0 = „NULLPTR“, 1–90 RIB-gepackte Raumdaten (beginnen mit `34 00 00 00` – eigene Offsettabelle, Format folgt) |
| `INTROS.DAT` | 9 | Paare Bild/Palette: Bild = `uint16 w, h` + w·h Pixel (320×200), Palette = 98 Byte: `uint8 start, count` + count·3 Byte RGB (6 Bit); Eintrag 8 (90 299 Byte) folgt |

Beispiele INTROS: 0/1 Logo des Entwicklerstudios, 2/3 Logo des Mitentwicklers, 4/5 Titelbild,
6/7 Abschlussbild (Dankestext an den Spieler).
