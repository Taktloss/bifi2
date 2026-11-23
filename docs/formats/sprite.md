# Bilder (Sprites)

Belege: XP01 `2EA0:0E5F` (zeichnen mit Clipping), `2EA0:0EC3`, `2EA0:0F16` (ohne Clipping),
Zeilenhandler `2EA0:052D…05B4` (Sprungtabelle `CS:0002+Opcode`), Rohbild `2EA0:039B`,
Rohbild transparent `2EA0:04E1`, Umfärben `2EA0:1175`. Referenz: `tools/extract/sprite.py`
(alle 6225 Bilder der Räume dekodieren konsistent, jede gepackte Zeile füllt exakt w Pixel).

## Kopf (8 Byte)
| Offset | Typ | Inhalt |
|---|---|---|
| 0 | uint16 | Breite w |
| 2 | uint16 | Höhe h |
| 4 | uint8 | Typ |
| 5 | 3 Byte | unbenutzt (vom Zeichner übersprungen) |

## Typen
- **0** – roh, deckend: h Zeilen à w Byte.
- **≥ 2** – roh, Farbe 0 transparent.
- **1** – zeilenweise gepackt. Jede Zeile beginnt mit einem Wort `(len, op)`: `len` = Länge der
  restlichen Zeilendaten (nur zum Überspringen beim vertikalen Clipping), `op` = Zeilenart.
  „Lücke“ = transparent (Ziel bleibt), „Pixel“ = Bytes werden kopiert (auch Wert 0).

| op | Zeilenart | weitere Daten |
|---|---|---|
| 00 | Bildende | – |
| 02 | leere Zeile | – |
| 04 | volle Zeile | w Pixel |
| 06 | Pixel, Rest Lücke | `(lücke, n)`, n Pixel |
| 08 | Lücke, Pixel | `(lücke, n)`, n Pixel |
| 0A | Pixel, Lücke, Pixel | `(lücke, n1)`, n1 Pixel, `n2`, n2 Pixel |
| 0C | Lücke, Pixel, Lücke | `lücke1`, `(lücke2, n)`, n Pixel |
| 0E | Lücke, dann k × (Pixel, Lücke) | `(lücke, k)`, k × [`(lücke_danach, n)`, n Pixel] |

`(a, b)` = zwei Bytes in dieser Reihenfolge. Original-Eigenheiten: Breite/Höhe werden in
mehreren Pfaden nur als Byte verarbeitet (`shr bl,1`, `mov bh,…`) – Bilder ≥ 256 Pixel breit
oder hoch sind nicht vorgesehen (keine im Datenbestand der Räume). Bei op 0E wird beim Start
`AH` (High-Byte der Breite) in den Versatz übernommen; für w < 256 ohne Wirkung.

## Zeichenziel
`2EA0:0E24 sprite_set_target(clip_x, clip_y, clip_w, clip_h, pitch, ?, far ziel)` setzt
Cliprechteck und Ziel (Standard: A000, 320×200, Zeile 320 – Daten in `CS:00D4…00E2`).
Zielzustand (`2EA0:0E24 sprite_set_target`): `+D4 x0, +D6 y0, +D8 x1 = x0+w, +DA y1 = y0+h,
+DC Zeilenlänge, +DE` (6. Argument, Bedeutung UNVERIFIED), `+E0` far Ziel. Pixeladresse
`ES:(Ziel.off + y·Zeilenlänge + x)` – 16 Bit, läuft am Segmentende um.

Varianten (per `tests/re/test_m2ea0_vs_original.py` bestätigt):
- `2EA0:0E5F sprite_draw_clip`: Typ 0 deckend, Typ 1 zeilengepackt, Typ ≥ 2 roh mit Farbe 0
  durchsichtig.
- `2EA0:0EC3 sprite_draw_clip_tr`: Typ 0 roh **durchsichtig** (Rückgabe 0), jeder Typ ≥ 1
  zeilengepackt (Rückgabe 1).
- `2EA0:0F16 sprite_draw`: ohne Clipping; Typ 0 deckend (`2EA0:039B`), **jeder** andere Typ
  zeilengepackt.

## Clipping (`2EA0:00F0 clip_compute`) – Original-Eigenheit
Waagrecht: liegt x links vom Clipbereich, wird nur links beschnitten – der rechte Rand wird
**nicht** mehr geprüft (Sprung direkt zur y-Prüfung). Sonst wird rechts beschnitten.
Senkrecht ebenso: oben beschnitten → unten **nicht** geprüft (Rücksprung). Das Bild wird dann
bis zu seiner eigenen Breite/Höhe gezeichnet, linear im Speicher (über den Zeilenrand in die
nächste Zeile). Ganz außerhalb (Rest ≤ 0) → nichts gezeichnet, Rückgabe 1.
Belegt per Emulation: `tests/re/test_sprite_vs_original.py` (6000 Zufallsfälle mit allen
Raumbildern, Port = Original). Rückgabewert von `sprite_draw_clip`: 1 bei Typ 0/1 oder
außerhalb, 0 bei Typ ≥ 2.

## Rohbilder: Bytezähler und 16-Bit-Adressen (`2EA0:039B…0505`)
Typ 0 (deckend) und die durchsichtigen Rohbilder laufen über eigene Zeilenroutinen. Der Port
bildet sie registergenau nach (`src/engine/m2ea0.cpp`). Gepackte Bilder (Typ 1) nutzen weiter
das Modell in `gfx/sprite.cpp`.

Die Routine wird über eine Sprungtabelle nach den Clipflags `CS:00CE` gewählt:
- Tabelle `CS:0082` für deckende Bilder (`02AB…0364`).
- Tabelle `CS:00A2` für durchsichtige Bilder (`03F1…04AA`).
- Flags: 8 links, 10h rechts, 2 oben, 4 unten.

**Original-Eigenheiten:**
- **Breite als Byte:** `mov cl, bl`. Es werden nur `Breite & FFh` Pixel je Zeile gezeichnet,
  das Zeilenende (`BP = Zeilenlänge − Breite`) rechnet aber mit der vollen Breite.
  - Durchsichtig: Bei `Breite & FFh = 0` läuft die Zeile 65536 Pixel lang.
  - Deckend: Bei `Breite & FFh = 0` wird nichts kopiert.
  - Deckend mit Breite 1: Die Zeilenzahl kommt aus `CX = BH`, 0 ergibt 65536 Zeilen.
- **Zeilen als Byte:** `dec bh`. 0 ergibt 256 Zeilen.
- **Adressen:** Ziel- und Quelladressen laufen mit 16 Bit im Segment um. Beim oberen
  Beschnitt wird nur das untere Wort des Produkts `Zeilen · Breite` addiert.
- **Wortzugriff bei FFFFh:** `movsw` schreibt im Emulator (wie in DOSBox) das hohe Byte linear
  dahinter (`Segment·16 + 10000h`). Der Port macht es genauso. `UNVERIFIED:` Verhalten auf echter
  Hardware; ein 286+ löst #GP aus.

Der Fall tritt auf, wenn eine Figur einen ungültigen Bildindex hat, etwa Bild −7 im Wegetest
(Raum 48). Das Original liest dann einen Müllzeiger und zeichnet ein Rohbild der Größe
1542×1798, links und oben beschnitten, mit 5 Pixeln je Zeile.

Belegt mit `tests/re/test_m2ea0_vs_original.py` (synthetische Rohbilder bis 2000×2000, Quelle am
Segmentende): 412 Fälle, 0 Abweichungen.
