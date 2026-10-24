# PSMP2L.DAT – Musik- und Geräuscharchiv („PSMLST PSM 2.00“)

Belege: XP01 `1E5C:0009 p2l_open` (Kopf, Tabellen), `1E5C:0210 p2l_get_a` (Geräusch),
`1E5C:028F p2l_get_c` (Musikstück zusammensetzen), `1E5C:056C p2l_load_entry`
(Lesen + ggf. RIB-Entpacken). Datei: RIB-gepackt ([rib.md](rib.md)), danach wie unten.
Prüfung der Verweise per Skript (2026-10-23): alle Offsets zeigen auf die erwarteten
Kennungen.

## Kopf (0x34 Byte, nach `DS:1EF2`)
```
+00  "PSMLST PSM 2.00\0"          16 Byte, Vergleich mit DS:164C
+10  3 × { uint32 offset; uint32 anzahl; uint32 bytes }   Tabellen A, B, C
```
| Tabelle | Eintrag | Inhalt | `anzahl` | Bytes |
|---|---|---|---|---|
| A (`DS:1EE6`) | 12 Byte: `offset, gespeichert, entpackt` | Samples `"SM8\0"` | 50 | 0x3A8 = 78 Einträge |
| B (`DS:1EEE`) | 12 Byte: wie A | Patterndaten `"PLX\0"` (meist RIB-gepackt) | 0 | 0x90 = 12 Einträge |
| C (`DS:1EEA`) | 16 Byte: `gesamt, offset, gespeichert, entpackt` | Musikstücke `"MTCVTS P…"` | 12 | 0xC0 |

`anzahl` begrenzt nur den **direkten** Zugriff (`p2l_get_a`: Index < 50, sonst Abbruch mit
Meldung `DS:0AD8`). Musikstücke greifen ohne diese Prüfung auf Samples 50–77 zu.
Ist `gespeichert < entpackt`, ist der Eintrag RIB-gepackt.

## Musikstück zusammensetzen (`p2l_get_c`)
1. Puffer der Größe `gesamt` (bzw. vom Aufrufer, Größe wird geprüft).
2. Stückkopf (Eintrag C) laden. Kopf `+34` = Index in Tabelle B → Patterndaten direkt
   dahinter laden; das Feld wird auf 0 gesetzt.
3. Kopf `+14 + 4·i` (i = 0–7) = Sample-Index in Tabelle A oder −1. Jedes Sample wird
   angehängt, das Feld durch den Offset des Samples im Puffer ersetzt (−1 → 0).
4. Offsets laufen in einer 32-Bit-Zählung mit (`1000:02F2`, Far-Zeiger-Normalisierung).

Ohne Musik (`DS:1F28 = 0`) liefern die Funktionen 0; ohne Samples (`DS:1F26 = 0`)
liefert `p2l_get_song` über `1E5C:049A` **nur den PLX-Teil**: Stückkopf in einen
temporären Puffer laden, `+34` lesen, Puffer freigeben, Eintrag B laden (Größenprüfung
gegen `max` wie bei B).

Weitere Eigenheiten (per Differenztest `tests/re/test_p2l_vs_original.py` bestätigt):
- Tabelle B hat `anzahl = 0` → `p2l_get_b` bricht bei eingeschalteter Musik **immer** mit
  `DS:0AD8` ab; PLX-Daten kommen nur über Musikstücke.
- Gelesen wird in Stücken zu 0x6400 Byte; der Zielzeiger läuft per Huge-Addition
  (`1000:02F2`, Turbo C `PADA@`) normalisiert weiter.
- `p2l_close` gibt die drei Tabellen frei (`307D:0840`), setzt die Zeiger aber nicht zurück.

## Stückkopf „MTCVTS“ (Tabelle C, geprüft an allen 12 Einträgen)
```
+00  "MTCVTS PSM 2.00\0"   16 Byte
+10  uint32  Offset des PLX-Teils (rel. Stückanfang; = Größe des Kopfteils)
+14  int32[8] Sample-Index in Tabelle A (50…77) oder −1; nach p2l_get_c Offset bzw. 0
+34  uint32  Index in Tabelle B (PLX); p2l_get_c setzt 0, snd_play_music danach −1
+38  "MDH\0"  Sample-Teil bis zum PLX-Teil, Format: ../modules/sound.md (MDH)
```
`snd_play_music` (`1104:069C`): Zeigt das Argument direkt auf `"PLX"`, wird nur der
FM-Teil gespielt. Sonst beim ersten Mal (`+34` = 0) `reloc_offsets_nz(stück, stück+10, 9)`
(Offsets `+10…+33` → far Zeiger, 0 bleibt NULL) und `+34 = −1`; dann, falls digitale
Ausgabe aktiv (`DS:02B0`), DMA-Einsprung 21 (`2975:0445`) mit `(stück+14, stück+38)`,
danach MUS-Einsprung 5 mit dem PLX-Zeiger `+10` und Einsprung 10 mit `mode`
(Wiederholungen). Musik ganz aus: `DS:02AC = 0` oder `DS:02B2 = 0`.

Patternformat „PLX“ (OPL-Spuren, 9 Kanäle): [../modules/sound.md](../modules/sound.md#stückkopf-teil-plx-0cb4-0e3b),
Prüfwerkzeug `tools/extract/plx.py`. Format „MDH“: [../modules/sound.md](../modules/sound.md#dma-modul-als-musik-rückruf-sample-teil-mdh). Sampleformat „SM8“: offen.
