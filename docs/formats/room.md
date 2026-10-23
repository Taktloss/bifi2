# Räume (BFROOM.DAT)

`BFROOM.DAT` ist eine [FGROUP](fgroup.md) mit 91 Einträgen (Index = Raumnummer aus der
Raumtabelle `3181:0000`, Eintrag 0 = „NULLPTR“). Jeder Eintrag ist RIB-gepackt und enthält
eine **Speicher-Gruppe** mit 6 Teilen (`uint32 offset[6]; 0; uint32 size[6]; Daten`,
Offsets relativ zum Gruppenanfang; Teile, die mit „NULLPTR“ beginnen, fehlen).

| Index | Endung | Inhalt | globaler Zeiger nach dem Laden |
|---|---|---|---|
| 0 | NOD | Knoten/Wegegraph (UNVERIFIED) | `DS:2D10` (+ `DS:1792` = NOD+4, `DS:17C2` = NOD+32h) |
| 1 | ANI | Animationen | `DS:2D18` |
| 2 | OMP | Labyrinth-/Kartenbeschreibung (UNVERIFIED) | `DS:2D08` (über `1C59:002E`) |
| 3 | DLG | Dialoge | `DS:2D00` |
| 4 | MBX | Musik/Sound (UNVERIFIED) | `DS:2D04` |
| 5 | RDO | Raumbild: Kachelebenen, Objekte, Palette | `DS:2CFC` (Kopf) |

Beleg Endungen: Tabelle `XP01 DS:04E3` (Entwicklermodus lädt `RESOURCE.TMP\RDAT\ROOMnn.<ext>`,
`12D5:0002`). Lader: `12D5:01AA` (`fgroup_load` + `memgroup_reloc`). Extraktor:
`tools/extract/room.py`.

Belegung (Auszug): Räume 1–39 normale Räume (meist NOD+ANI+DLG+MBX+RDO), 18/19/30–36 ohne RDO
mit OMP, 37 nur RDO, 40–90 nur OMP (788 bzw. 816 Byte; Labyrinthzellen, Raumtabelle Art 4).

## RDO
Beginnt mit `"RDV1.00\0"`. Der **Kopf liegt am Ende** (letzte 0x24 Byte):

| Offset | Typ | Inhalt | Beispiel Raum 1 |
|---|---|---|---|
| 00 | uint16 | Breite | 320 |
| 02 | uint16 | Höhe | 128 |
| 04 | uint16 | Kachelbreite | 16 |
| 06 | uint16 | Kachelhöhe | 16 |
| 08 | uint16 | Spalten | 20 |
| 0A | uint16 | Zeilen | 8 |
| 0C | uint16 | Anzahl Ebenen | 1 (Raum 5: 3) |
| 0E | uint16 | Anzahl Objekte | 0 (Raum 5: 1) |
| 10 | uint16 | UNVERIFIED (1) | |
| 12 | uint16 | Anzahl Einträge der Ressourcentabelle | 229 |
| 14 | uint32 | Offset Objektfeld (0x30 Byte je Objekt), 0 = keine | |
| 18 | uint32 | Offset Ebenenfeld (0x14 Byte je Ebene) | |
| 1C | uint32 | Offset Ressourcentabelle (uint32-Offsets) | |
| 20 | uint32 | Offset Ressourcentabelle (gleich +1C in allen bisher gesehenen Räumen; Zweck UNVERIFIED) | |

Alle Offsets relativ zum RDO-Anfang; der Lader rechnet sie in Zeiger um (`reloc_offsets_nz`).
Ressourcentabelle: Eintrag 0 = Teilpalette (`start, count, rgb[count]`, 6 Bit), danach
[Bilder](sprite.md).

### Ebene (0x14 Byte)
| Offset | Inhalt |
|---|---|
| 00 | Typ: 1 = Kachelkarte (bestätigt), 2 = UNVERIFIED |
| 02 | UNVERIFIED (0x10) |
| 04 | Offset Karte: Spalten × Zeilen Byte, Kachelindex (0 = leer) |
| 08 | Offset Bildtabelle: uint32-Offsets, Kachelindex k → Eintrag k−1 |
| 0C | Offset UNVERIFIED (Tabelle, 0x20 Byte je Eintrag, Anzahl in +02?) |
| 10 | UNVERIFIED |

Darstellung (`16E3:01E1`): Für jede Zelle mit gesetztem Dirty-Flag (`DS:165C`, Spalten ×
Zeilen Byte, UND-Maske mit dem Kartenbyte) wird das Kachelbild an (Spalte·16, Zeile·16)
gezeichnet; Bilder dürfen größer als eine Kachel sein. Kontrolle: Ebene 0 von Raum 1 ergibt
das Restaurant-Bild der Startszene.

Offen: Objekte (0x30 Byte), Ebenentyp 2, Feld +0C, Flag `+15`/`+01` der 0x20-/0x30-Einträge
(`12D5:02EF`, `12D5:033E`: `+1 = (+15 > 1)`).
