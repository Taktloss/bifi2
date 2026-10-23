# Kleinere Ressourcendateien (RESOURCE\*.DAT)

Alle Dateien sind RIB-gepackt ([rib.md](rib.md)) und danach eine Speichergruppe
(`uint32 offset[n]; 0; uint32 size[n]`, siehe [fgroup.md](fgroup.md)). Bilder sind Sprites
([sprite.md](sprite.md)). Paletteneinträge haben 98 Byte = Teilpalette
`start, count, count×RGB(6 Bit)` (32 Farben). Prüfung: `tools/extract/export_png.py` (gibt
lokal PNGs aus; die dekodierten Raumbilder, Cursor, Leiste und Figur sind optisch korrekt,
geprüft am 2026-10-23).

| Datei | Einträge | Inhalt | Lader |
|---|---|---|---|
| CMBMOU.DAT | 16 | 0: Teilpalette; 1–14: Mauszeiger (Typ 2, 10×13 … 18×20); 15: UNVERIFIED (11820 Byte, kein Sprite) | XP01 `2819` Cursor |
| PANELS.DAT | 41 | 0: Bedienleiste 320×60 (Typ 0); 1: Teilpalette; 2–40: Inventarsymbole 24×22 (Typ 0) | `173C:0007 panels_load` |
| PLAYER.DAT | 27 | Spielfigur 24×42 (Typ 2), Laufphasen; Farben aus der Raumpalette | `1B73:0003 player_load` |
| DIALOG.DAT | 3 | 0, 1: Texttabellen (Sprechblasen-Texte, s. u.); 2: Block mit Kennung „AN“ (ANI, UNVERIFIED) | `1060:02CF` |

Zuordnung Inventarsymbol ↔ Gegenstandsnummer: UNVERIFIED (vermutlich Eintrag 2 + Nummer).

## Texttabellen (DIALOG.DAT 0/1, Raumteil DLG)
Tabelle: `uint32 offset[n]` relativ zum Tabellenanfang; der erste Offset ist zugleich
4 × Anzahl. Jeder Offset zeigt auf einen Textblock:

```
+0  "II"
+2  uint16 n            Anzahl Zeilen
+4  n × { uint16 sprecher; uint16 0; uint16 text_start; uint16 text_ende }   (relativ zum Block)
…   Texte, Zeichensatz Codepage 437 (0x81 = ü, 0x84 = ä …)
```
In Texten: `\n` = Zeilenumbruch in der Sprechblase, `\r` = Ende einer Sprechblase
(UNVERIFIED: Seitenwechsel), `\0` = Ende. Zwischen den Texten stehen 4 Byte
(`01 00 nn 00`, nn = laufende Nummer), Bedeutung UNVERIFIED. Bei einzelnen Texten in
DIALOG.DAT ist `text_ende` = 0 (bis `\0`).

Raumteil DLG ([room.md](room.md)) beginnt ebenfalls mit einer solchen Offsettabelle
(Raum 1: 18 Blöcke). Sprechernummern 1 = Spielfigur (UNVERIFIED, alle Beobachtungen passen).
Auswertung im Code (`180C`, Dialogmodul) noch zu belegen.
