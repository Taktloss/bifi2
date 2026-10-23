# Kleinere Ressourcendateien (RESOURCE\*.DAT)

Alle Dateien sind RIB-gepackt ([rib.md](rib.md)) und danach eine Speichergruppe
(`uint32 offset[n]; 0; uint32 size[n]`, siehe [fgroup.md](fgroup.md)). Bilder sind Sprites
([sprite.md](sprite.md)). Paletteneinträge haben 98 Byte = Teilpalette
`start, count, count×RGB(6 Bit)` (32 Farben). Prüfung: `tools/extract/export_png.py` (gibt
lokal PNGs aus; die dekodierten Raumbilder, Cursor, Leiste und Figur sind optisch korrekt,
geprüft am 2026-10-23).

| Datei | Einträge | Inhalt | Lader |
|---|---|---|---|
| CMBMOU.DAT | 16 | 0: Teilpalette; 1–14: Mauszeiger (Typ 2, 10×13 … 18×20); 15: Schriftsatz (s. u.) | XP01 `2819` Cursor |
| PANELS.DAT | 41 | 0: Bedienleiste 320×60 (Typ 0); 1: Teilpalette; 2–40: Inventarsymbole 24×22 (Typ 0) | `173C:0007 panels_load` |
| PLAYER.DAT | 27 | Spielfigur 24×42 (Typ 2), Laufphasen; Farben aus der Raumpalette | `1B73:0003 player_load` |
| PRGVER.DAT | – | Versionstext (verschlüsselt, s. u.) | `1104:10F1 version_check` |
| DIALOG.DAT | 3 | 0, 1: Texttabellen (Sprechblasen-Texte, s. u.); 2: Block mit Kennung „AN“ (ANI, UNVERIFIED) | `1060:02CF` |

Zuordnung Inventarsymbol ↔ Gegenstandsnummer: UNVERIFIED (vermutlich Eintrag 2 + Nummer).

## Dialogbäume (DIALOG.DAT 0/1, Raumteil DLG)
Belege: XP01 `180C:0932` (Knoten abarbeiten), `180C:008C` (Sprecher sammeln), `180C:086D`
(Text vorbereiten), `180C:069D` (Sprechblase + Anzeigedauer), `180C:01B6` (Steuercodes).

Tabelle = Speichergruppe (`uint32 offset[n]; 0; uint32 size[n]`, relativ zum
Tabellenanfang). Jeder Eintrag ist ein Dialogbaum oder der Platzhalter `"NULLPTR"` (leerer
Platz, 7–9 Byte). Prüfung über alle Räume und DIALOG.DAT 0/1 (Skript, 2026-10-23): 451 Bäume,
2525 Knoten, alle Text- und Folgeverweise im Baum gültig; die übrigen 51 Einträge sind
Platzhalter.

```
+0  "II"
+2  uint16 n                    Anzahl Knoten
+4  n × Knoten (8 Byte):
      +0 uint16 flags
      +2 uint16 ereignis        ≠ 0: DS:1764 = Wert, Rückruf DS:1EAC(4, Wert, slot)
      +4 uint16 text            Offset relativ zum Baum, 0 = kein Text
      +6 uint16 weiter          Offset einer Folgeliste relativ zum Baum, 0 = Ende
Folgeliste: uint16 k; uint16 knoten_index[k]   (Knoten = Baum + 4 + 8·index)
Texte: Codepage 437, Ende \0
```
Knoten-`flags`:
- Bits 0–3 = Sprecher: 0 = Auswahlknoten (Spieler wählt aus der Folgeliste), 1 = Spielfigur,
  n ≥ 2 = Sprecher n−1 (Sprechertabelle `DS:1DD0`, 6 Byte je Eintrag). Aufruf mit
  erzwungenem Sprecher setzt die Bits auf 1 (`180C:0980`).
- Bit 15 = verbraucht: Option wird nicht mehr angeboten. Der Wert `0x1FF0` markiert sich
  beim Abspielen selbst als verbraucht (`180C:0D0F`, `0E8C`).
- Bits 12/13 mit Kennung `(flags & 0x0FF0) >> 4`: `0x2000` = beim Abspielen
  `DS:2BEA[id] = 1` setzen (`180C:0885`); `0x1000` = Option ausblenden und als verbraucht
  markieren, wenn `DS:2BEA[id]` gesetzt ist (`180C:0AA3`).
- Auswahlknoten: gültige Optionen werden in `DS:1D62[]` gesammelt (Anzahl `DS:1EC6`).
  Bei genau einer Option wird sie ohne Menü genommen, bei keiner endet der Dialog.

Die Merker `DS:2BEA…` (bis zu 256 Byte) liegen **außerhalb** des gespeicherten Bereichs
`DS:2B98…2BE5` (vgl. [savegame.md](savegame.md)) und werden nirgends sonst geschrieben
(Suche über alle XP01-Listings). Damit gehen sie beim Laden aus einer neuen Sitzung verloren.
UNVERIFIED, ob das im Spiel sichtbar ist (Original-Bug-Kandidat, im Port nachbilden).

Steuercodes im Text (`180C:01B6`, Sprungtabelle `180C:0288`):
| Byte | Bedeutung |
|---|---|
| 00, 0D | Ende des Textes bzw. der Sprechblase |
| 01 x | ein Parameterbyte, beim Zählen/Messen übersprungen (Bedeutung UNVERIFIED, Auswertung in `1D22`) |
| 02 n | Einfügen: beim Aufbereiten (`1E17:002D`) durch Zeichenkette n der Tabelle `DS:1768` (far-Zeiger) ersetzt; belegt ist nur n = 0 → `DS:17D0` (ein Name) |
| 03 01 | nur Spielfigur: Flag `DS:1E32 |= 1`, `DS:1EC2 = 0` |
| 03 02 | nur Spielfigur: Flag `DS:1E32 |= 2` |
| 03 03 / 03 04 | Lesegeschwindigkeit +1 / −1 (für die Anzeigedauer, s. u.) |
| 03 n (n > 4) | `DS:1766 = n`, Rückruf `DS:1EAC(7, n, slot)` |
| sonst | übersprungen |

`\n` = Zeilenumbruch in der Sprechblase; `\r` = nächste Sprechblase desselben Knotens.

### Anzeigedauer einer Sprechblase (`180C:069D`)
`n1` = Rückgabe von `bubble_layout` (`1D22:0082`), `n2` = Rückgabe von `180C:0666`
(auf 1000 begrenzt). Beide zählen die Zeichen der Sprechblase bis `\r` einschließlich der
Zeilenumbrüche, minus 1 (`1D22:0082`: Σ Zeichen je Zeile + Anzahl Zeilen − 1;
`180C:0666`: dasselbe mit `text_measure`), sind also normalerweise gleich. `g` =
Geschwindigkeit aus den Steuercodes 03 03/03 04. Optionen `DS:175C…1762` (aus SAVEGAME.CFG):
```
d = [175C] + [175E]·n1 + ([1760]·n2 >> 5)      (16 Bit, imul, arithmetisch)
d = (g > −8) ? (d·(g+8)) >> 3 : [175C]
d = clamp(d, [175C], [1762])
```
Standardwerte (DGROUP, ohne SAVEGAME.CFG): `175C` = 120, `175E` = 8, `1760` = 10,
`1762` = 1000. Ist im Slot `+0x24` ein fester Wert gesetzt, gilt dieser. `d` landet in Slot `+0x00`
(`DS:1E18 + 0x4A·slot`) und wird von `dialog_update` (`180C:1109`) heruntergezählt
(Einheit UNVERIFIED, vermutlich dt-Ticks). Sprechblasen-Slots: `DS:1E18`, 0x4A Byte je
Slot, Slot 0 = Spielfigur.

## PRGVER.DAT
Belege: `XP01 1104:10F1` (aufgerufen aus der Initialisierung `1104:006E`).
Mit dem Schalter `/VERSION` (`DS:0644`) lädt das Programm die Datei, entschlüsselt sie
und schreibt sie auf die Standardfehlerausgabe (Handle 2); danach Programmende mit
Meldung `DS:04C0`. Entschlüsselung, in place, `prev = 0`:
```
für i = 0 … n−1:  c = b[i];  b[i] ^= (prev + i) & 0xFF;  prev = c
```
(`prev` ist das **verschlüsselte** Vorgängerbyte.) Geprüft: ergibt einen lesbaren Text
mit Projektname, Version 1.02 vom 09.05.1994 und den Größen von XP00/XP01/PSMCFG4.

## Schriftsatz (CMBMOU.DAT Eintrag 15)
Belege: Schriftzustand `2EA0:0F6A…0F73` (Zeiger in `DS:19E0`, gesetzt in `1104:03AA…041E`),
Text zeichnen `2EA0:0F8F`, Textbreite `2EA0:100D`, Zeichenbreite `2EA0:1062`,
Umfärben `2EA0:1175`. Prüfung: Probetext gerendert, Glyphen korrekt (lokal, 2026-10-24).
```
+0  uint16  Gesamtgröße (11820)
+2  uint16  erstes Zeichen (0x20)
+4  uint16  Anzahl Zeichen (194, also bis 0xE1, CP437 inkl. Umlaute)
+6  uint16  7   → Schriftzustand +0 (UNVERIFIED: Grundlinie/Abstand)
+8  uint16  12  → Schriftzustand +2 (Zeilenhöhe, UNVERIFIED)
+A  Anzahl × Glyph (8 Byte):
      +0 uint8  vorhanden (0 = Zeichen wird übersprungen)
      +1 uint8  aktuell eingefärbter Farbversatz (Laufzeit, Datei 0)
      +2 uint16 Breite
      +4 uint16 Höhe (UNVERIFIED Verwendung)
      +6 uint16 Offset des Glyph-Sprites relativ zu +A
```
Glyphen sind Sprites vom Typ 1 mit den Werten 0 (Rand) und 1 (Füllung). Schriftzustand
(`2EA0:0F6A`): `+4` Farbe (Standard 0x7E), `+5` Zeichenabstand (signed, Standard −1),
`+6` far Schriftsatz. Beim Zeichnen wird ein Glyph, dessen gespeicherter Versatz (+1) nicht
der aktuellen Farbe entspricht, **in den Daten** umgefärbt: zu jedem nicht transparenten
Pixel wird `(Farbe − alter Versatz)` addiert, dann `+1 = Farbe`. Rand also Farbe,
Füllung Farbe + 1. Vorschub = Spritebreite + Abstand; Textbreite = Σ Breiten +
Abstand·(n−1) (nur vorhandene Zeichen im Bereich werden gezählt).
