# Eingabe und Mauszeiger – XP01 `2819`, XP00 `1888`

Assembler-Modul. Verwaltet Maus (INT 33h), Tastatur (eigene INT-9-Handler), einen selbst
gezeichneten Mauszeiger (Mode 13h, direkt in A000) mit Animation, eine Liste von
Hotspot-Zonen und eine Ereignisstruktur. Namen: `re/symbols/xp01.names.txt` (Abschnitt 2819).
Listing: `tools/re/segdis.py … 2819 --size 15C0 --ghidra <funcs> --auto --sweep`.

## Ablauf
- `input_init` (`0C80`): Maus vorhanden, wenn der INT-33h-Vektor ≠ 0 und Funktion 0 ≠ 0
  liefert; dann Funktion 2 (Treiberzeiger aus) und 0Bh (Mickeys verwerfen). Ergebnis in
  `DS:0394`.
- Abfrage im **Timer-Slot 0 mit 50 Hz** (`input_timer_slot`, `0D10`, siehe
  [timer.md](timer.md)). Parameter = Anzahl angefallener Slot-Ereignisse, aufsummiert in
  `DS:03B8` und `DS:0466`.
- `input_get_event` (`01B0`) / `input_peek_event` (`01A2`) liefern einen Zeiger auf die
  Ereignisstruktur `DS:19A6`.

## Mausbewegung (`mouse_read_accel`, `0D79`)
Je Abfrage: INT 33h/0Bh → Mickeys zu `DS:0482` (x) / `DS:0484` (y) addieren; INT 33h/05h
(BX=0) → Tastenbits in `DS:0475` odern. Danach je Achse (y zuerst):
```
f = |d| * DS:0478 + f_alt/2 ; Überlauf oder f >= 0x1000 -> f = 0x1000   (f_alt: DS:0480 bzw. 047E)
wenn f >= 0x100: d = (f * d) >> 8, gerundet über das höchste verworfene Bit
q = d / Teiler (idiv, DS:047C für y, DS:047A für x); Rest bleibt in d
wenn q != 0: d = 0; pos += q; begrenzen auf [DS:03AC, DS:03B0] bzw. [DS:03AA, DS:03AE]
```
Position: `DS:0486` (x), `DS:0488` (y); mit Hotspot-Versatz `DS:03A2/03A4` in `DS:048A/048C`.
Beobachtet (DOSBox-X, `peek 350A:0478`): Startwerte x=160, y=100; Faktor `DS:0478` = 0x20,
Teiler `DS:047A` = `DS:047C` = 0x14 (20). Die Werte werden vermutlich von der Option
„Maus normal/…“ gesetzt (UNVERIFIED).

## Maustreiber: Mickeys je Fensterpixel
Das Spiel ruft nur INT 33h 00h, 02h, 0Bh und 05h auf (XP01 `2819:0C9C…0D9A`, `159A…15A4`;
XP00 `1888:0BAC…0CAA`, `14AA…14B4`), ändert also weder Mickey-Verhältnis (0Fh) noch
Empfindlichkeit (1Ah). Maßgeblich ist damit der Treiber. DOSBox-X (Quelltext
`src/ints/mouse.cpp`, `Mouse_CursorMoved`): `d = rel · pixelPerMickey` (8/8 bzw. 8/16), bei
`|rel| > 1` zusätzlich `· senv` mit `senv = s²/3600 + 1/3` (Empfindlichkeit `s` = 50 nach dem
Zurücksetzen, `senv ≈ 1,028`); Mickeys `+= d · mickeysPerPixel` (8/8 bzw. 16/8), Nachkomma
aufgelaufen, ganzzahliger Teil abgeschnitten. In beiden Achsen also etwa 1 Mickey je Pixel
Mausbewegung im Fenster, unabhängig von der Fenstergröße (`sensitivity=100` in der
Konfiguration). Echte Mäuse lieferten je nach Auflösung andere Werte; der Port folgt DOSBox-X.

## Tastatur
Zwei austauschbare INT-9-Handler (Vektor per INT 21h/25h, daher im Hardware-Scan unsichtbar):
1. **Spieltasten** (`050A`): aktiv, wenn `CS:04C2` ≠ 0. Scancode & 7Fh < 60h wird über die
   Tabelle `CS:0462` (gefüllt von `kbd_set_keymap` aus 12 Scancodes) auf Taste 1..12
   abgebildet; Zustand gedrückt/losgelassen in `CS:0456+n-1`; die Taste wird geschluckt
   (EOI, kein BIOS). Nutzung: Cursorsteuerung per Tastatur (`kbd_cursor_keys`, 8 Richtungen
   + 2 Maustasten, Beschleunigung `DS:0468/046A/046C`).
2. **Gepuffert** (`0720`): blockt Pause (E1h), Strg+Rollen/Pause (45h/46h) und
   Strg+Alt+Entf; ruft den BIOS-Handler und überträgt danach den BIOS-Puffer
   (`0040:001A/001C`) in einen eigenen Ring aus 32 Wörtern (`CS:06D0`, Kopf `CS:0710`,
   Ende `CS:0712`). Abfrage: `kbd_get`, `kbd_wait`, `kbd_peek`.

Übersetzung (`key_translate`, `08A1`) in (Klasse AH, Code AL), u. a.:
ESC→(1,0), Enter→(1,1), Strg+Enter→(1,2), Rück→(1,3), Entf→(1,4), Tab→(1,5);
Steuerzeichen→(7, Zeichen−1); druckbar→(0, Zeichen); F1–F10→(3, n); weitere über
Tabellen `CS:0850`/`CS:0882` (Details UNVERIFIED, beim Portieren aus dem Listing übernehmen).
Eine frei belegbare Zuordnungstabelle (`DS:19A0` Anzahl, `DS:19A2` Zeiger) hat Vorrang.

## Zonen (Hotspots)
Einfach verkettete Liste, Kopf `DS:0496` (far). Eintrag: `+0` next (far), `+4` Flags
(Bit 0 aktiv, Bit 1 Hotspot-relativ), `+6` Cursorform je Taste (Byte lo/hi), `+8` x, `+A` y,
`+C` Breite, `+E` Höhe. Treffertest in `input_zones_and_anim` (`0E9B`); getroffene Zone in
`DS:049A`, Cursorform `DS:03C6` = (Form−1)·32 + 80h.

## Mauszeiger
Formen: 32-Byte-Definitionen ab Zeiger `DS:0454` (Spielformen, Index ≥ 80h) bzw. `DS:03D4`
(eingebaute Formen). Felder u. a. `+8` Animationsflags, `+A` Startbild, `+C`/`+E`/`+10`
Bildbereich/Dauer. Bildwahl über Sprungtabelle `CS:1176`: fest, wechselnd, Tabelle oder
**zufällig** (`cursor_anim_random`, `1198`):
```
DX:AX = 0x3E5 * s ; AX = AX + 0x3F1 + DX (+ Übertrag) ; s = AX ; Bild = s % n + erstes
```
Zustand `DS:19BC` – zweiter Zufallsgenerator neben `rnd_range` (`303D:0024`); für bitgenaue
Abläufe getrennt nachbilden.
Zeichnen: Hintergrund aus A000 in einen von zwei Puffern sichern (`DS:045A/045E`, Wechsel
über `DS:0458 ^= 4`), Form mit Farbe 0 transparent zeichnen, beim Bewegen überlappend
wiederherstellen (`cursor_move_overlap`, Clip-Helfer `13F5…1546`).

## Ereignisstruktur `DS:19A6`
| Offset | Inhalt |
|---|---|
| 19A6 | Typ (Klick/Taste, aus Tastenbits und Zonenflags; Werte UNVERIFIED) |
| 19A8 | Umschalttasten (BIOS `0040:0017` & 1Fh) |
| 19A9 | Maustasten (Bits 0–1) |
| 19AA | Tasten-/Ereigniscode |
| 19AC–19B2 | Cursor x, y, Hotspot-x, Hotspot-y |
| 19B4/19B6 | Position relativ zur Zone |
| 19B8 | getroffene Zone (far) |

## Portierung (`src/engine/m2819.cpp`, Stand 2026-10-24)
Vollständig portiert und per Differenztest (`tests/re/test_m2819_vs_original.py`, ganzer
Speicher inkl. A000, echte IRQ-1-Aufrufe über die IVT, INT-33h-Modell) ohne Abweichung geprüft.
Die near-Routinen geben Werte in Registern und Flags weiter und sind befehlsgenau übertragen.
Ergebnisse aus dem Listing:
- `input_tick` (`0D32`) verzweigt auf die **Flags des Aufrufers** (`xchg`/`mov` setzen keine):
  aus dem Timer-Slot `ZF = (DS:03B6 == 0)`, aus `cursor_show`/`cursor_unfreeze`
  `ZF = !(DS:03B6 & 1)`. ZF = 1 → nur Maus lesen und Zonen prüfen, kein Zeichnen.
- `DS:03B6` (Zeigerzustand): Bit 0 sichtbar, Bit 15 eingefroren (Timer zeichnet nicht),
  `FFFFh` während eigener Zeichenvorgänge (Sperre gegen den IRQ).
- Leerlaufzähler `DS:0464` (Startwert `DS:0462` = 20 Ticks): ohne Ereignisabfrage erscheint
  die eingebaute Wartezeigerform 40h; Anforderungen anderer Formen werden solange in
  `DS:03C8` vorgemerkt.
- Zonen mit Flag Bit 1 (hotspot-relativ) treffen nur, wenn `x + w` bzw. `y + h` über 16 Bit
  überlaufen (Breite/Höhe als negative Werte), und vergleichen y mit der **Zeigerposition**
  `DS:0488`, nicht mit dem Hotspot (Eigenheit des Originals, nachgebildet).
- `cursor_set_pos` aktualisiert bei unsichtbarem Zeiger `DS:048A/048C` (Hotspot-Position)
  nicht (nachgebildet).
- `zone_remove` (`0210`) hängt die Zone trotz des Namens **vorn ein**; `0A67` fügt vor, `0A8E`
  nach einem Knoten ein (Namen in der Symboltabelle beibehalten, Beschreibung korrigiert).
- Zufallsrahmen (`11CF`): neuer Zustand von `DS:19BC`, bei **ungerader Parität** des
  niederwertigen Bytes zwei Bilder zurück (sonst unverändert).
- Graue Pfeiltasten: das BIOS speichert sie als `Scancode:E0h`; da das Spiel den BIOS-Puffer
  direkt liest (nicht über INT 16h), landen sie im Ziffernblock-Zweig von `key_translate` und
  ergeben `(9, 14)`, während die Ziffernblock-Pfeile (`Scancode:00h`) Klasse 2 liefern. Die
  Plattformschicht muss die BIOS-Wörter daher wie ein AT-BIOS mit MF2-Tastatur erzeugen.
