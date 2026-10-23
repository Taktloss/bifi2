# PSMDRV.DAT – nachladbare Soundtreiber (PSM 2.00)

Datei: RIB-gepackt, danach Speichergruppe ([fgroup.md](fgroup.md)) mit 6 Einträgen, jeder
Eintrag nochmals RIB-gepackt ([rib.md](rib.md)). Lokal entpackt nach
`re/private/extract/psmdrv/<n>.bin` (nicht im Repo).

| Eintrag | Kennung | Version | Einsprünge | Größe entpackt | Rolle (Stand) |
|---|---|---|---|---|---|
| 0 | `DTC` | 1.00 | 12 | 2640 | UNVERIFIED (Erkennung/Timer?) |
| 1–4 | `DMA` | 1.02 | 25 | 9840 / 10128 / 11040 / 10208 | Ausgabe digitaler Klänge, je eine Variante pro Kartentyp (Zuordnung UNVERIFIED) |
| 5 | `MUS` | 1.00 | 15 | 4480 | Musikabspieler (Stücke „MTCVTS“, siehe [psmp2l.md](psmp2l.md)) |

## Modulkopf
```
+00  char[4]   Kennung "DTC\0" / "DMA\0" / "MUS\0"
+04  uint16    Version (0x0100, 0x0102)
+06  uint16    Anzahl Einsprünge n
+08  uint16    Anzahl weiterer Einträge (4 bzw. 7) – UNVERIFIED Bedeutung
+0A  uint16    Offset der Kennung "NS" (Ende des Codes / Datenbereich, `2975:007F`)
+0C  …         UNVERIFIED (u. a. Wörter 0x5444/0x4D44/0x4D50)
+18  uint16[n] Offsets der Einsprünge
```
Einbinden (`psm_link_module`, XP01 `2975:0060`): Die ersten 5 Wörter des Modulkopfs
müssen mit dem Stub-Kopf in XP01 übereinstimmen, am Offset `+0A` muss `"NS"` stehen.
Stubtabellen in XP01 (Kennung, Version, Einsprünge, weitere): `2975:0122` SND 1.00/16/6,
`0212` MUS 1.00/15/7, `0302` DTC 1.00/12/4, `03D2` DMA 1.02/25/4. Für SND gibt es in
PSMDRV.DAT kein Modul (Herkunft UNVERIFIED, evtl. ungenutzt). Ist der Modulanfang
nicht an 16 Byte ausgerichtet, wird er verschoben; danach werden die Stubs (je 5 Byte)
zu `jmp far Segment:Offset[i]` umgeschrieben (`2975:00C8`). Entladen setzt die Stubs
zurück auf `2975:0110` (liefert 0).

Für den Port werden diese Treiber nicht ausgeführt; benötigt wird das **Verhalten** des
MUS-Abspielers (Timing, Effekte) und der DMA-Mischung (Lautstärke, Abtastrate).
Analyse in Phase 5 (Disassembly der entpackten Module als 16-Bit-Rohcode).
