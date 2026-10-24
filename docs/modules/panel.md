# Leiste (XP01 173C, 1751) und Schrift (2EA0)

Port: `src/engine/m173c.cpp`, `src/engine/m1751.cpp`, Schrift in `src/engine/m2ea0.cpp`.
Differenztest: `tests/re/test_panel_vs_original.py` (echte Daten aus PANELS.DAT und CMBMOU.DAT,
ganzer Speicher inkl. Rückpuffer und DAC; alle Zweige mit Haltepunkten nachgewiesen).

## Ressourcen (173C:0007 panels_load)
`RESOURCE\PANELS.DAT` (Name DS:0B92) über `res_load`, Offsets mit `reloc_offset_list`
reloziert, Zeiger in DS:2CEA:
- `+0` Leistenbild (Bild {w, h, Pixel}, gezeichnet bei y 8Ch),
- `+4` Palette {Start, Anzahl, RGB…},
- `+8` Tabelle der Gegenstandsbilder (4 Byte je Eintrag).

Die Gegenstandsnummern 1…2Fh werden über die Bytetabelle DS:0546 auf die Bildtabelle
abgebildet (DS:169C + 4·Nr; DS:2D30 zeigt auf DS:169C). Die Palette wird mit `pal_load`
gesetzt (dabei auch die gedimmte Kopie +80h). Daraus entstehen zwei Varianten für die obere
Palettenhälfte ab Start+80h (DS:1D4C, Anzahl DS:1D4A):

| Variante | Zeiger | Rampen (R/G/B) |
|----------|--------|----------------|
| 0 | DS:1D42 | 3/2/2 |
| 1 | DS:1D46 | 1/1/1 |

`panels_palette(v)` (173C:012D) setzt die Variante v nur, wenn sie nicht schon aktiv ist
(DS:0576).

## Zustand (DS:0576…0589)
| Adresse | Bedeutung |
|---------|-----------|
| 0578 | x der Statuszeile |
| 057A | Neuzeichnen: Bit 8 ganze Leiste, Bits 0…7 Fächer (FFh = alle), Bit 9 Statuszeile |
| 057C | Freigabemaske (0 = versteckt) |
| 057E | gedimmt (Bereich y 80h…C7h bekommt Bit 7 → obere Palettenhälfte) |
| 0580 | Dimmen aufheben (vorgemerkt) |
| 0582 | versteckt |
| 0584 | Verstecken aufheben (vorgemerkt) |
| 0586 | ausgesetzt (panel_draw tut nichts) |
| 0588 | Countdown in Bildern; bei 0 werden die vorgemerkten Änderungen übernommen |

Inventar: DS:1662 Anzahl, DS:1663 erstes sichtbares Fach (Vielfaches von 4),
DS:1664… aufsteigend sortierte Gegenstandsnummern. Fach i (0…7) liegt bei
x = B5h + 1Eh·(i & 3), y = 91h (i < 4) bzw. AEh, Größe 18h×16h.

## panel_draw (1751:0067)
Wird jedes Bild aufgerufen. Sie zeichnet die Teile aus DS:057A & 057C in den Rückpuffer
(Deskriptor wie `engine_buffer_reset`, Clip-Unterkante 200) und markiert sie schmutzig.
- Bei DS:057E wird `rect_set_bit7(0, 80h, 140h, 48h)` jedes Mal erneut angewendet, ohne
  Dirty-Markierung.
- Danach DS:057A = 0.

Statuszeile 330B:0132:
- Schwarzer Streifen y 80h…8Bh, Text bei y 80h.
- Farbe (Schriftzustand +4) zu Beginn 74h.
- Steuerzeichen (Tabelle CS:0492): 09h → Farbe 7Ah, 0Ah → 7Ch, 0Dh → 74h.
- Zeichen ohne Breite werden übersprungen.
- Abstand = vorzeichenbehaftetes Byte +5 des Schriftzustands.

`panel_text(s, align)` (1751:0B06):
- Kopiert höchstens FFh Bytes.
- Kürzt von hinten, bis die Breite ≤ 320 ist; Zeichen < 20h zählen dabei nicht.
- Ausrichtung: 0 links, 2 rechts, sonst Mitte (`sar`).
- Gibt den Puffer zurück.

1751:0B93 ist keine eigene Funktion, nur ein totes `jmp` im switch.

## Dimmen/Verstecken
- `panel_mode_set(m)` (057D): dimmen, Palettenvariante 0.
- `panel_reset(m)` (05D6): dimmen und aussetzen, Variante 1.
- `panel_hide(m)` (0635): verstecken, sofort.
- `panel_show(m)` (0655): nach 3 Bildern wieder ungedimmt und sichtbar.

Die genauen Bitoperationen stehen im Port (befehlsgenau).

## Inventar
- `inv_add` (090E): sortiertes Einfügen. Liegt die Position außerhalb der sichtbaren
  8 Fächer, wird zu (Pos − 4) & ~3 geblättert (Pos < 4 → 0) und alles neu gezeichnet.
  Sonst wird ab der Position neu gezeichnet.
- `inv_remove` (099D): Die Einträge rücken vom Ende her bis zum entfernten nach; das frei
  werdende letzte Byte wird 0.
- `inv_replace`, `inv_scroll`, `inv_has`.
- `inv_hit` (089B): Code der Zone DS:19B8 (+10h):
  - 11Eh…125h → Gegenstand im Fach,
  - 101h…113h → ~(Code − 100h),
  - sonst 0,
  - −1, solange die Leiste gedimmt oder versteckt ist.

## panel_hit (1751:0673)
Bildet das aktuelle Ereignis (Typ DS:19A6, Code DS:19AA) auf die Leiste ab. Solange die
Leiste gedimmt oder versteckt ist: −1.

Mausereignisse 5…7 mit Zonencode:
- 100h…113h → der Code.
- 11Eh…125h → Gegenstand im Fach; leeres Fach → verbraucht, −1.
- 115h/116h → blättern um 4 Fächer, verbraucht, −1.

Tastaturereignis (−1):
- Die aktuelle Zone DS:19B8 wird in den 17 Leistenzonen gesucht (Index si, 0 = keine).
- Tasten (Tabelle CS:0845, Sprungziele CS:0867) setzen den Mauszeiger auf die Mitte der
  Zone di (`cursor_set_pos`):
  - `0`/`Q`/`q` → 7,
  - `1`…`8` → Taste − 28h (9…10h),
  - `9`/`W`/`w` → 8,
  - `B`/`b` → si + 1 (≥ 7 → 1),
  - 106h → nächste Gruppe (1 / 7 / 8 / 9).
- Ergebnis −1, das Ereignis gilt als verbraucht.

Ein verbrauchtes Ereignis wird gelöscht (DS:19A6 = DS:19AA = 0).

## Schrift (2EA0)
Schriftzustand CS:0F6A (Zeiger in DS:19E0), gesetzt in `sys_init` (1104:03AA…041B) aus
`RESOURCE\CMBMOU.DAT` (+3Ch Schriftzeiger):
- `+0`/`+2` Werte aus Schrift +6/+8,
- `+4` Farbe (Start 7Eh),
- `+5` Abstand (FFh = −1),
- `+6` Zeiger auf die Schrift.

Schrift:
- `+2` erstes Zeichen (in `text_draw`/`text_width` als Byte gelesen, in `char_width` als Wort),
- `+4` Anzahl,
- ab `+A` Glyphen à 8 Byte {vorhanden, aktuelle Farbe, Breite, …, +6 Bildoffset relativ zu +A}.

`text_draw` färbt ein Glyphenbild vor dem Zeichnen **im Speicher um** (`sprite_recolor`
mit Farbe − gespeicherte Farbe), wenn die gespeicherte Farbe abweicht. Das x rückt um
Bildbreite + Abstand vor.

`sprite_recolor` (1175) läuft durch den Opcodestrom der gepackten Bilder (Sprungtabelle
CS:1092; Opcode im High-Byte):
- 00 Ende.
- 02 nichts.
- 04 ganze Zeile.
- 06/08 {skip, n}.
- 0A {skip, n, …, n}.
- 0C {skip, skip, n}.
- 0E {skip, k, k × {skip, n}}. Dabei wird BH = 0, ein späteres 04 nutzt dann nur das
  Low-Byte der Breite (nachgebildet).
