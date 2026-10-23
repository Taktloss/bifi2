# RIB – Kompression

Belege: XP01 `1104:0AE4` (Datei laden), `1104:09C0` (im Speicher entpacken),
`2E84:0000` (Entpacker, Assembler). Referenzimplementierung: `tools/extract/rib.py`,
verifiziert gegen den Originalcode per Emulation (`tests/re/test_rib_vs_original.py`:
CMBMOU, DIALOG, PANELS, PLAYER, PSMDRV byte-identisch).

## Kopf
| Offset | Größe | Inhalt |
|---|---|---|
| 0 | 4 | `"RIB\0"` (Vergleich mit `DS:04BC`, 4 Byte) |
| 4 | 4 | entpackte Größe (uint32 LE) |
| 8 | … | gepackte Daten (Länge = Dateigröße bzw. Eintragsgröße − 8) |

Ohne Kennung gilt die Datei als ungepackt. Sind gepackte und entpackte Größe gleich, wird
nichts getan.

## Verfahren
In-place-Entpacken **rückwärts**: Ziel ist ein Puffer der entpackten Größe, an dessen Anfang
die gepackten Daten liegen. Lesezeiger `s` = letztes gepacktes Byte, Schreibzeiger `d` =
letztes Zielbyte; beide laufen abwärts (DF = 1). Schleife, solange `s < d`; danach steht
der Rest bereits an Ort und Stelle. Pro Schritt wird ein Steuerbyte `c` gelesen:

| `c` | Operation |
|---|---|
| `00–0F` | Füllen: Länge `c + 4`, Wert = nächstes Byte |
| `10–1F` | Füllen: Länge `((c & 0F) << 8 \| b) + 20`, Wert = nächstes Byte |
| `20–2F` | Literal: `(c & 0F) + 1` Bytes kopieren |
| `30–3F` | Literal: `((c & 0F) << 8 \| b) + 17` Bytes |
| `40` | Literal: Länge = 16-Bit-Wort |
| `41` | Kopie: Distanz = Wort, Länge = Wort |
| `42` | Kopie: Distanz = Wort, Länge = Byte + 17 |
| `43–4F` | Kopie: Länge `(c & 0F) + 1`, Distanz = `b1 << 8 \| b2` |
| `50–5F` | Kopie: Distanz `((c & 0F) << 8 \| b1) + 2`, Länge `b2 + 14` |
| `60–FF` | Kopie: Länge `(c >> 4) − 2`, Distanz `((c & 0F) << 8 \| b) + 2` |

„Kopie“ liest ab `d + Distanz` (bereits geschriebene, höher liegende Daten), ebenfalls
abwärts, Byte für Byte (Überlappung erlaubt). Wörter werden wegen der Rückwärtsrichtung aus
den beiden Bytes unterhalb des Steuerbytes gebildet (`lodsw` nach `dec si`):
`Wort = buf[s−1] | buf[s] << 8`, danach `s −= 2`.

Die Originalroutine normalisiert zusätzlich Segment:Offset (Puffer > 64 KB möglich, z. B.
BFROOM-Einträge bis ~104 KB); das ist für die Semantik ohne Belang.
