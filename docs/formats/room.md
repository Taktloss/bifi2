# Räume (BFROOM.DAT)

`BFROOM.DAT` ist eine [FGROUP](fgroup.md) mit 91 Einträgen (Index = Raumnummer aus der
Raumtabelle `3181:0000`, Eintrag 0 = „NULLPTR“). Jeder Eintrag ist RIB-gepackt und enthält
eine **Speicher-Gruppe** mit 6 Teilen (`uint32 offset[6]; 0; uint32 size[6]; Daten`,
Offsets relativ zum Gruppenanfang; Teile, die mit „NULLPTR“ beginnen, fehlen).

| Index | Endung | Inhalt | globaler Zeiger nach dem Laden |
|---|---|---|---|
| 0 | NOD | Wegegraphen für Figuren | `DS:2D10` (+ `DS:1792` = NOD+4, `DS:17C2` = NOD+32h) |
| 1 | ANI | Animationen | `DS:2D18` |
| 2 | OMP | Überschreibungen für Raumobjekte, Klickzonen und Wegegraph (s. u.) | `room_load` `12D5:05AA…` |
| 3 | DLG | Dialoge | `DS:2D00` |
| 4 | MBX | Klickzonen (Hotspots) mit Namen und Standardsätzen | `DS:2D04` |
| 5 | RDO | Raumbild: Kachelebenen, Objekte, Palette | `DS:2CFC` (Kopf) |

Beleg Endungen: Tabelle `XP01 DS:04E3` (Entwicklermodus lädt `RESOURCE.TMP\RDAT\ROOMnn.<ext>`,
`12D5:0002`). Lader: `12D5:01AA` (`fgroup_load` + `memgroup_reloc`). Extraktor:
`tools/extract/room.py`.

Belegung (Auszug): Räume 1–39 normale Räume (meist NOD+ANI+DLG+MBX+RDO), 18/19/30–36 ohne RDO
mit OMP, 37 nur RDO, 40–90 nur OMP (788 bzw. 816 Byte; Labyrinthzellen, Raumtabelle Art 4) – die OMP-Teile werden von `room_load` ausgewertet (s. u.).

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
| 00 | Typ: 1 = Kachelkarte (Byte je Zelle), 2 = Wortmaske je Zelle (UND mit der Dirty-Karte); andere: keine Kacheln |
| 02 | UNVERIFIED (0x10) |
| 04 | Offset Karte: Spalten × Zeilen Byte, Kachelindex (0 = leer) |
| 08 | Offset Bildtabelle: uint32-Offsets, Kachelindex k → Eintrag k−1 |
| 0C | Offset UNVERIFIED (Tabelle, 0x20 Byte je Eintrag, Anzahl in +02?) |
| 10 | UNVERIFIED |

Darstellung (`16E3:01E1`, portiert und per `tests/re/test_room_redraw_vs_original.py` für
alle Räume mit Bild bestätigt): Clip unten = Raumhöhe (Sprite-Zustand `+06`). Für jede Zelle mit gesetztem Dirty-Flag (`DS:165C`, Spalten ×
Zeilen Byte, UND-Maske mit dem Kartenbyte) wird das Kachelbild an (Spalte·16, Zeile·16)
gezeichnet; Bilder dürfen größer als eine Kachel sein. Kontrolle: Ebene 0 von Raum 1 ergibt
das Restaurant-Bild der Startszene.

Offen: Objekte (0x30 Byte), Ebenentyp 2, Feld +0C, Flag `+15`/`+01` der 0x20-/0x30-Einträge
(`12D5:02EF`, `12D5:033E`: `+1 = (+15 > 1)`).

## MBX – Klickzonen
Belege: Lader `12D5:03A3` (Zeiger `+0` und je Eintrag 7 Zeiger ab `+12` relozieren,
`10D7:01C9`), Zonenaufbau wie in [input.md](../modules/input.md#zonen-hotspots).

```
+0  uint32 offset Eintragsfeld (immer 8)
+4  uint16 0
+6  uint16 n                 Anzahl Zonen
+8  n × Zone (0x2E Byte)
…   Texte (CP437, \0-terminiert)
```
Zone (= Zonenliste von `2819`, Laufzeitfelder in der Datei 0):
| Offset | Inhalt |
|---|---|
| 00 | far next (Datei: 0) |
| 04 | Flags (Datei: 1 = aktiv) |
| 06 | Cursorform je Taste (Datei: 0) |
| 08/0A/0C/0E | x, y, Breite, Höhe (Bildschirmkoordinaten) |
| 10 | uint16: Low-Byte = Kennung zur Verknüpfung mit RDO-Objekten (`12D5:09C4`); High-Byte UNVERIFIED (Werte C0, C1, C5, 90) |
| 12 | 7 × uint32 Textoffset (0 = keiner) |

Texte: 0 = Name (Statuszeile, `19B6:0A6B`), 1 = ausführlicher Name (UNVERIFIED Verwendung),
2–6 = Standardantworten. Zuordnung belegt über die Standard-Handler der Aktionstabelle
([actions.md](../modules/actions.md)), die den Text der aktuellen Zone `DS:2D5E` lesen:

| Text | Zonenoffset | Verb (`DS:2D38`) | Handler |
|---|---|---|---|
| 2 | +1A | 6 | `1FE3:0733` |
| 3 | +1E | 4 | `1FE3:068F` |
| 4 | +22 | 1 | `1FE3:0404` |
| 5 | +26 | 7 | `1FE3:05F6` |
| 6 | +2A | 2 | `1FE3:0518` |

Fehlt der Text, spricht die Figur einen globalen Dialogbaum (teils zufällig über
`rnd_range`). Verbnummern: [../modules/verbs.md](../modules/verbs.md#verbnummern)
(1 ansehen, 2 nehmen, 4 benutzen, 6 öffnen, 7 schließen).
Prüfung über alle 32 MBX-Dateien: Kopf immer (8, 0), alle 221 Zonen mit Kopf (0, 0, 1, 0),
alle Textoffsets innerhalb der Datei.

## NOD – Wegegraphen
Belege: Relokation `12AF:0000 nod_reloc`, Wegsuche `15DC:0300`, Schrittwahl `15DC:03D1`,
Laufbeginn `15DC:05C8 walk_start`, Knotensuche `15DC:000E`, Figur zuordnen `15DC:0DF0`.
Prüfung über alle 33 NOD-Dateien (Skript, 2026-10-23): alle Kanten verweisen auf gültige
Knoten/Kanten; ein Knoten ohne Kante (Raum 23, Knoten 14, erste Kante −1).

```
+0  uint16 n             Anzahl Graphen
+2  uint16 0             zur Laufzeit: Markierung „reloziert“ (= Segment)
+4  n × Graph (0x2E Byte)
```
Graph (Laufzeitfelder in der Datei teils mit Altwerten):
| Offset | Inhalt |
|---|---|
| 00 | uint16 Anzahl Knoten |
| 02 | uint16 Anzahl Kanten |
| 04 | uint32 Offset Knotenfeld (wird far) |
| 08 | uint32 Offset Kantenfeld (wird far) |
| 0C | far Figur (Laufzeit, `15DC:0E2A`) |
| 10 | Zustand: 0/1 = steht, 2 = läuft (`15DC:0529`) |
| 12 | aktuelle Kante; 14 aktueller Knoten; 16 Zielknoten |
| 18 | Schrittweite = `0x2A000 / (Tempo·Kantenlänge)` (32-Bit-Division `1000:01E2`; Tempo = Byte `+14` der Figur), negativ bei Gegenrichtung |
| 1A | Fortschritt auf der Kante (0 bzw. 0x7FFF bei Gegenrichtung) |
| 1C/20/24 | Startpunkt x/y/z der Kante; 1E/22/26 doppelte Differenz zum Endpunkt |
| 28/2A/2C | aktuelle Position x/y/z während des Laufens (`walk_advance`) |

Knoten (16 Byte): `+0 x, +2 y, +4 z` (Weltkoordinaten), `+6` UNVERIFIED (0–3),
`+8` Kennung (Ziel für `walk_start`; Ausgänge haben die Kennungen 6Eh–77h der
Raumtabelle), `+A` erste Kante, `+C` Vorgängerkante und `+E` Entfernung (beide Laufzeit).

Kante (16 Byte): `+0` Knoten a, `+2` Knoten b, `+4` nächste Kante an a, `+6` nächste Kante
an b (zyklische Listen je Knoten), `+8` Zusatzkosten/Sperre, `+A` Länge, `+C` Flag
(0/1; wählt die Laufrichtung 3/5 statt 4/6 aus, Bedeutung UNVERIFIED), `+E` Ebene der
Tiefensortierung (Figur wird beim Wechsel umgehängt, `15DC:0039`/`0164`).

Wegsuche (`walk_start`, Zustand 0/1): alle Knoten `pred = dist = 0xFFFF`, Zielknoten
`dist = 0`, dann rekursive Relaxation `15DC:0300` vom **Ziel** aus:
`c = dist + (kante.+8 | kante.+A) + 10` (16 Bit ohne Vorzeichen, Überlauf → 0xFFFF);
ist `c < nachbar.dist`, wird `dist`/`pred` gesetzt und rekursiv weitergemacht. Die
Schleife über die Kanten eines Knotens endet, wenn die Liste wieder bei der ersten Kante
ankommt **oder** sich `dist` des Knotens während der Rekursion geändert hat (`15DC:03B0`). Die Figur
folgt danach vom aktuellen Knoten aus jeweils `pred` (`15DC:03D1`). Die Reihenfolge der
Kantenliste bestimmt bei gleichen Kosten den Weg und ist exakt nachzubilden.

Bewegung je Bild (`walk_update` `15DC:0838` → `walk_advance` `12AF:0035`, dt in 1/120 s aus
`world_update`):
```
t = dt * schritt                      (16 Bit vorzeichenbehaftet, imul)
wenn Überlauf oder (t + fortschritt) < 0 (als int16):  Kante zu Ende → 1
fortschritt += t
für k in x, y, z:  P = fortschritt * doppelt_diff_k   (32 Bit vorzeichenbehaftet)
                   pos_k = start_k + (P >> 16) + ((P >> 15) & 1)
```
Fortschritt läuft vorwärts von 0 bis zum Überschreiten von 0x7FFF, rückwärts (negativer
Schritt) von 0x7FFF bis unter 0. Bei Kantenende setzt `walk_update` die Figur exakt auf den
Endknoten (x/y und z nach Figur +4/+6/+E/+10), hängt sie ggf. in die Ebene der neuen Kante
um und wählt mit `walk_next_edge` die nächste Kante; Ergebnis −1 = Ziel erreicht (Figur
+2E = 2, Graph-Zustand 1), ≥ 2 = neue Blickrichtung (`actor_face`). Dauer einer Kante
damit ≈ `0x8000 / schritt` Zeiteinheiten = `Tempo·Länge / 5,25` · 1/120 s (ganzzahlig
gerundet über die Division in `schritt`). Die Sprite-Position folgt bei jedem
Animationsschritt der laufenden Figur (`sprite_anim_step` `13F7:0160` → `actor_sync_step`
`15DC:0AE9`): Graph +28/+2A/+2C → Sprite +4/+6/+E/+10; bei Bild 1 bzw. 4 der Laufphase
(Sprite +9) Schrittgeräusch 0 bzw. 1. Die angezeigte Position ändert sich also nur im
Animationstakt, nicht in jedem Bild.

## OMP – Überschreibungen je Raum (Korrektur 2026-10-24)
**Früher hier falsch als „ungenutzt“ beschrieben.** `room_load` (`12D5:010A`, portiert in
`src/engine/m12d5.cpp`, per `tests/re/test_room_load_vs_original.py` für alle 90 Räume
und Wechsel innerhalb der Arten 2/4/7 ohne Abweichung) lädt zuerst die **Grundgruppe**
(Art 2 → Eintrag 25h, Art 4 → 26h, sonst der Raum selbst; Zeiger `DS:2CF8`) und dann,
falls verschieden, **die eigene Gruppe des Raums** (`DS:2D14`). Liefert `room_kind`
(`1F48:082B`) einen Wert > 0 (vorheriger Raum `DS:200E` hat dieselbe Art 2/4/7), bleibt die
Grundgruppe des vorigen Raums geladen. Art 7: dann −1 = Grundgruppe neu laden, aber ohne
Musik/Samples vorab.

Teil 2 (OMP) der eigenen Gruppe (Zeiger `DS:2D20`) wird so ausgewertet:
```
+00 "OMP\0"
+04 uint16 n        Anzahl Einträge
+06 uint16 flags    Bit 0 (01): Einträge auf die Klickzonen der Grundgruppe anwenden,
                            sonst MBX der eigenen Gruppe übernehmen
                    Bit 2 (04): Raum-Samples NICHT laden   Bit 3 (08): Raummusik NICHT laden
                    Bit 4 (10): auf Animationen anwenden, sonst eigene ANI übernehmen
                    Bit 5 (20): auf Wegegraphen anwenden, sonst eigenen NOD übernehmen
+08…+1F             zur Laufzeit: MBX, NOD, DLG, Musik, DS:2D0C, ANI (Zeiger der Grundgruppe)
+20 n × 0x1C Byte   Einträge
```
Eintrag (0x1C Byte):
| Offset | Inhalt |
|---|---|
| 00 | Kennung: Sprite-Eintrag der Ebenen `+13` (Byte), Zone `+10` (Low-Byte), Wegknoten `+08` (> 0), Animation `+02` (nur Animationen mit `+00 = 0`, ab Index 1) |
| 02 | neue Kennung → Sprite `+13`, Zone `+10` Low-Byte, Knoten `+08`, Animation `+02`; 0xFF beim Sprite: Werte `+02…+0A` aus dem Sprite übernehmen (`+18`, `+1A`, `+19`, `+1C`, `+1E`) |
| 04 | < 0: Sprite `+02 = 0`, Zone Bit 0 von `+04` aus; 0xFF: Sprite `+02 = 3`; sonst Sprite `+09 = Wert`, `+0A = +0C + Wert`, `+02 = 1`; Zone Bit 0 an |
| 06 | Byte → Sprite `+01` |
| 08/0A | Versatz x/y (auf Sprite `+04/+06` bzw. Zone `+08/+0A` addiert) |
| 0C/10/14/18 | far: zugeordnetes Sprite / Zone / Wegknoten / Animation (Laufzeit, je Eintrag höchstens eines je Art) |
Jedes Sprite der Ebenen bekommt danach `+18…+1F = 0`; Art `+12` 7/8/9 wird 0.
Labyrinthzellen (Art 4): die Kennungen der Einträge 0–3 kommen aus den Ausgängen der
Raumtabelle (`3181`, Raum·44h `+09…+0C`); Ausgang 0 → Einträge c, c+4 = 0, c+8 = 7D0h und
`+04 = −1` für alle drei, sonst c+4 = Ausgang + 8Ch, c+8 = Ausgang + 7D0h.

Weitere Ergebnisse von `room_load` (RDO der Grundgruppe): Kopf `DS:2CFC`, Ressourcentabelle
`DS:2D24`, Dirty-Feld `DS:165C` (Spalten × Zeilen Byte, neu angefordert); Sprite-Einträge
der Ebenen und Objekte bekommen `+01 = (+15 > 1)`. NOD: `nod_reloc` (`12AF:0000`, einmalig,
Merker `+02`; Anzahl 0 liefe 65536-mal), `DS:1792 = NOD+4`, `DS:17C2 = NOD+32h`,
`NOD+10h = DS:176E`, bei mehr als einem Graphen `NOD+3Eh = DS:179E`.

## Raum verlassen: `room_unload` (`12D5:0D62`)
Port: `src/engine/m12d5.cpp`. Test: `tests/re/test_room_unload_vs_original.py`. Der Test läuft über alle Räume, je einmal mit einem Folgeraum gleicher und anderer Art, mit und ohne Entwicklermodus. Ergebnis: 170 Fälle ohne Abweichung. 6 Fälle mit Labyrinth/Raum werden übersprungen, weil der Testheap zu klein ist.

- `DS:200E` ist der verlassene Raum, `DS:200C` der Folgeraum.
- Haben beide dieselbe Art, gilt eine Teilfreigabe:
  - Art 2 oder 4: Die **Behalten-Maske** ist das Wort `+06` des OMP-Satzes `DS:2D20`. Das sind dieselben Bits wie beim Laden.
  - Art 7: Die Maske ist fest 0Ch, Samples und Musik bleiben.
  - Sonst ist die Maske 0 und alles wird freigegeben.

| Bit | Teil | ohne Bit |
|---|---|---|
| 0 | MBX `DS:2D04` | alle Zonen abmelden (`2819:09B0`, erst 12h-Byte-Einträge ab `+8`, dann die Zonenliste), Cursor neu (`2819:1297`) |
| 5 | NOD `DS:2D10` | – |
| 1 | Objekte `DS:2D00` | – |
| 4 | ANI `DS:2D18` | – |
| 2 | Samples | `snd_stop_sfx`, `room_samples_free` |
| 3 | Musik `DS:2D08` | `snd_stop_music`, Block freigeben |

Die Teile ohne Bit werden behandelt (Freigabe der Blöcke MBX/NOD/Objekte/ANI nur im Entwicklermodus `DS:1F38 & 8000h`, sonst liegen sie in der Gruppe). Danach erhalten ihre Zeiger bei gleicher Art die Werte der Grundgruppe aus dem OMP-Satz (`+08/+0C/+10/+1C`, Musik `+14` nur bei Art 2/4), sonst 0.

Danach unterscheidet sich der Ablauf nach Art:
- **Keine Teilfreigabe:** Dirty-Feld `DS:165C`, die eigene Gruppe (`DS:2D14`, im Entwicklermodus der OMP-Block) und die Grundgruppe `DS:2CF8` werden freigegeben.
- **Art 2/4:** Die Überschreibungen des OMP werden rückgängig gemacht:
  - Sprite: `+18…+1F` zurück nach `+02/+04/+06/+08/+0A`, Kennung `+13` und Position.
  - Zone: Kennung im Low-Byte von `+10`, Position.
  - Wegknoten `+08` und Animation `+02` auf die alte Kennung.
  - Danach wird die eigene Gruppe freigegeben.

**Original-Fehler (Art 7 → 7, z. B. Raum 2 → 3):**
- Der Zeiger auf den OMP-Satz (`[bp-10h]`) wird nur bei Art 2/4 geladen. Bei Art 7 kommen die neuen Werte von `2D04/2D10/2D00/2D18` aus altem Stapelinhalt.
- `room_load` lädt danach bei Art 7 die Grundgruppe neu und überschreibt alle vier Zeiger. Die Werte sind also nicht sichtbar.
- Der Port setzt sie auf 0 (`Xp01::unload_stale_rec`). UNVERIFIED: dass zwischen `room_unload` und `room_load` niemand diese Zeiger liest.

## Animationszustand sichern: `ani_save_state` (`1F48:0611`)
- Schreibt je Sprite-Eintrag der Ebenen ein Byte nach `buf`:
  - Art 0: `1 + (+02 & 1)`.
  - Art 1/5: `+02 = 0` → 1, sonst `+09 + 2`.
  - Andere Arten überspringt die Funktion.
- Rückgabe: Anzahl der geschriebenen Bytes.
- Die Raumhandler rufen sie beim Verlassen mit `DS:2018 + 20h·Raum` auf. `room_enter` gibt die Bytes über `ani_room_bind` zurück.