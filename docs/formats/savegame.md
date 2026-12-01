# Spielstand (SAVEGAME.SAV) und Optionen (SAVEGAME.CFG)

Belege: XP01 `1EE6:023F` (SAV schreiben), `1EE6:0079` (beide laden), `1EE6:0371` (CFG
schreiben), `1EE6:0444` (Zustand packen), `1EE6:0523` (Zustand entpacken), `1EE6:000E`
(CFG-Prüfsumme), `1EE6:05D3` (Mausgeschwindigkeit). Dateien im Programmverzeichnis
(`*`-Präfix im Namen = Programmverzeichnis, `path_make`).

Es gibt **einen** Spielstand (keine Slots). Beide Dateien sind unverschlüsselt, aber mit
Prüfsummen versehen, deren Startwerte aus dem Spiel-Zufallsgenerator stammen.
**Wichtig für den Port:** Speichern und Laden setzen den globalen Zufallsgenerator neu
(`rnd_seed`), beim Speichern mit dem BIOS-Tickzähler (`0040:006C`). Der weitere Spielverlauf
hängt damit vom Speicherzeitpunkt ab; für bitgenaue Tests muss dieser Wert einspeisbar sein.

## SAVEGAME.SAV (0xD15 = 3349 Byte)
Puffer = Far-Segment `3374:0000` (wird vor dem Laden genullt).

| Offset | Typ | Inhalt |
|---|---|---|
| 000 | 8 Byte | `"BiFiSAV\0"` (Wörter 6942 6946 4153 0056) |
| 008 | uint16 | `DS:17E4` (UNVERIFIED Bedeutung, auch in CFG) |
| 00A | uint32 | Seed = BIOS-Ticks beim Speichern |
| 00E | int32 | Summe: `rnd_range(1, 0xFFFE)` (nach `rnd_seed(Seed)`) + Σ vorzeichenbehaftete Wörter 014…D1C (685h Wörter, s. u.) |
| 012 | uint16 | XOR: zweites `rnd_range(1, 0xFFFE)` ^ alle Wörter 014…D1C |
| 014 | 0x4E | `DS:2B98…2BE5` Spielvariablen |
| 062 | 0xB80 | `DS:2018…2B97` Raumzustände (92 × 32 Byte, Raum n bei `2018 + 32n`) |
| BE2 | 8 | `DS:2010…2017` Raumverlauf (Zähler + Raumnummern) |
| BEA | 0x30 | `DS:176E…179D` Spielfigur |
| C1A | 0xFA | `DS:1662…175B` beim Speichern; **beim Laden nur 0x3A Byte** (`1662…169B`) zurück |
| D14 | 1 | 0 |

Prüfung beim Laden: Kennung, Summe und XOR müssen stimmen, sonst Abbruch mit Meldung
`DS:17E6`. Die Summe nutzt `cwd` (Vorzeichenerweiterung) je Wort.
**Original-Eigenheit:** Beide Schleifen (`1EE6:02F1`, `01CB`) laufen über 685h Wörter ab +14h,
also bis +D1Dh – 9 Byte über das Dateiende (D15h) hinaus in den Speicher hinter dem Puffer
`3374:0D15…0D1D`. Datei und Prüfsumme passen also nur zusammen, solange diese 9 Byte zwischen
Speichern und Laden gleich bleiben (der Puffer wird vor dem Laden nur über D15h Byte genullt).
Der Port liest dieselben Bytes (Differenztest mit verändertem Speicher dahinter: beide brechen ab).
Vor dem Speichern (`1EE6:0444`) wird der aktuelle Raum (`DS:200E`) per `1F48:0611`
gesichert und auf den Verlauf gelegt; nach dem Laden (`1EE6:0523`) wird der oberste
Verlaufseintrag zum Zielraum (`DS:200C`), `DS:200A = -1`.
Ablauf beim Laden aus dem Optionsmenü: `savegame_goto_loaded` (`1EE6:050F`) setzt
`DS:200C = 0x5B` (91); der Eintrag 91 der Raumtabelle hat `savegame_restore`
(`1EE6:0523`) als Raumhandler, d. h. das Laden läuft als „Pseudoraum“ über die
Hauptschleife.

Port: `src/engine/m1ee6.cpp` (alle Funktionen des Moduls), Test `tests/re/test_savegame_vs_original.py`.
`savegame_write` (`023F`) und `cfg_checksum` (`000E`) sind near; `savegame_save` setzt `DS:180E`
und `DS:1810` (Spielstand vorhanden) und schreibt sofort. `cfg_write` nur bei `DS:1F2E ≠ 0`.

## Austausch Original ↔ Port (beobachtet 2026-12-01)
DOSBox-X (`re/private/obs/save1`, `save2`) und Port mit demselben Ablauf: Neues Spiel,
„Zum Spiel“, Gespräch mit dem Pförtner bis zum Ende, Esc → „Spielstand speichern“ → Ja.
- Beide Dateien sind 3349 Byte lang. Sie unterscheiden sich nur im Startwert (+0Ah,
  BIOS-Ticks) und in den Prüfsummen (+0Eh…13h); der Spielzustand ab +14h ist bytegleich.
- Der Port lädt den Spielstand des Originals (Optionsmenü → „Spielstand laden“ → Ja): Raum 4,
  gleiches Inventar. Das Original lädt den Spielstand des Ports (Neustart, „Altes Spiel
  fortsetzen“, Laden) ohne Prüfsummenfehler.
- Bilder: Hauptmenü mit Spielstand und Optionsmenü pixelgleich; Raum 4 nach dem Laden bis auf
  18–139 Pixel der animierten Figuren gleich (Zeitversatz, UNVERIFIED wie in xp00.md).
- Befund dabei: Der Port schrieb Startwert 0, weil der BIOS-Tickzähler nur im `VirtualPit`
  stand. Jetzt spiegelt `VirtualPit::set_bios_area` ihn nach `0040:006C`
  (`Machine`), wie das BIOS INT 8; der Port zählt ab 0 beim Start, DOSBox-X ab der Uhrzeit des
  Rechners (Startwert damit verschieden, die Prüfsummen passen jeweils).

## SAVEGAME.CFG (0x1D = 29 Byte)
| Offset | Typ | Inhalt |
|---|---|---|
| 00 | 8 Byte | `"BiFiCFG\0"` |
| 08 | uint16 | `DS:17E4` |
| 0A | uint32 | Seed = BIOS-Ticks beim Schreiben |
| 0E | uint32 | Prüfsumme (s. u.) |
| 12 | uint16 | Mausgeschwindigkeit `DS:17CE` (0–4) |
| 14 | 4 × int16 | Textanzeige `DS:175C…1763`: Mindestdauer, je Zeichen, je Zeichen ·1/32, Höchstdauer (Standard 120, 8, 10, 1000; Formel in [resources.md](resources.md#anzeigedauer-einer-sprechblase-180c069d)) |
| 1C | 1 | 0 |

Prüfsumme (`1EE6:000E`): `rnd_seed(Seed)`; `acc = Seed`; für die 5 Wörter ab Offset 12:
`acc += w` (32 Bit, ohne Vorzeichen), `acc *= 0x3E5` (32 Bit). Ergebnis = `acc`.
(Auch hier wird der Zufallsgenerator neu gesetzt.)

Mausgeschwindigkeit → Teiler (`DS:047A` x, `DS:047C` y, siehe [input.md](../modules/input.md)):
0 → 10/10, 1 → 20/20 („normal“, Standard bei ungültigem Wert), 2 → 40/40, 3 → 20/40, 4 → 40/20.
