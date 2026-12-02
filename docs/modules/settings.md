# Einrichtung und Einstellungen (nicht original)

Ersatz für das Setup-Programm `PSMCFG4.EXE` (AUFTRAG Phase 5: Setup durch Konfigurationsdatei
und Einstellungsmenü ersetzen). Bauweise vom Nutzer bestätigt (2026-12-02): Einrichtungsbildschirm
beim ersten Start und auf Wunsch, Oberfläche mit Dear ImGui, dazu Grafikoptionen (Seitenverhältnis,
Skalierung, Filter, Scanlines, Bildrate/VSync), Tastenbelegung und Gamepad.

Port: `src/platform/setup_ui.*` (Oberfläche), `src/platform/display.*` (Darstellung des
Spielbilds), `src/platform/input_map.*` (Tasten- und Gamepadbelegung), `src/platform/config.*`
(`bifi2.cfg`), eingebunden in `main.cpp` und `run_frontend` (`src/platform/frontend.cpp`).
Dear ImGui liegt unverändert in `third_party/imgui/` (MIT, `VERSION.txt`).

## Wann die Einrichtung erscheint
- **Vor dem Spiel** (Knöpfe „Spielen“ und „Beenden“): beim ersten Start (`bifi2.cfg` ohne
  `setup_done = 1`), wenn im gemerkten Ordner keine `BIFI.PAK` liegt, wenn die Daten nicht zur
  bekannten Fassung passen, und mit `--setup`. „Spielen“ geht erst, wenn der Datenordner gültig
  ist. Mit `--data ORDNER` und ohne `--setup` startet das Spiel direkt.
- **Im Spiel** mit **F12** (oder der Gamepad-Taste „Einstellungen“, Standard Back/View):
  dieselben Registerkarten über dem angehaltenen Bild, Knöpfe „Zurück zum Spiel“ und „Spiel
  beenden“. Solange sie offen ist, gibt das Frontend kein Bild frei (`frame_tick`): Logik und
  virtuelle Zeit stehen. Esc oder F12 schließt. Beim Schließen werden losgelassene Tasten und
  Maustasten an das Spiel weitergereicht (kein hängender Knopf).
- Ohne Fenster (`--shot`) gibt es keine Oberfläche; der Datenordner kommt dann aus `--data`,
  der Konfiguration oder dem Ordnerdialog wie bisher.

## Registerkarten
| Karte | Eintrag | Werte | Ablage | wirkt |
|---|---|---|---|---|
| Spieldaten | Datenordner | Ordnerdialog; Anzeige: `BIFI.PAK` gefunden, Fassung erkannt (Größe und CRC-32 aller Dateien, `data/manifest.cpp`) | `data_dir` | sofort vor dem Spiel, im Spiel ab nächstem Start |
| | Benutzerordner | Pfad (Spielstand, `PSMCFG4.DAT`, `bifi2.cfg`), Knopf „Ordner öffnen“ | – | – |
| Grafik | Vollbild | an/aus (Vollbild auf dem Desktop) | `fullscreen` | sofort |
| | Fenstergröße | 1–6 × 320×240 | `scale` | sofort |
| | Seitenverhältnis | 4:3 wie am Röhrenmonitor (Pixel 5:6, Standard) / quadratische Pixel (16:10) | `aspect` | sofort |
| | Ganzzahlig skalieren | an/aus (größtes ganzzahliges Vielfaches, Rest schwarz) | `integer_scale` | sofort |
| | Filter | scharf (nächster Nachbar, Standard) / weich (bilinear) / scharf-weich (erst ganzzahlig vergrößert, dann bilinear) | `filter` | sofort |
| | Scanlines | 0–100 % (Abdunkeln der unteren Hälfte jeder Bildzeile; 0 = aus) | `scanlines` | sofort |
| | Bildrate | 60 (Standard), 70, 75, 120, 144 Hz oder „Monitor (VSync)“ | `frame_rate` (0 = Monitor) | vor dem Spiel sofort, im Spiel ab nächstem Start |
| Ton | Soundkarte | keine, SB 1.x, SB 2.0, SB Pro, SB 16 mono, SB 16 stereo (Standard), SB-kompatibel | `sound`, `card` | ab Spielstart |
| | Musik (FM), Digitalton | an/aus | `music`, `digital` | ab Spielstart |
| Steuerung | Mausgeschwindigkeit | 0,25–4 | `mouse_scale` | sofort |
| | Tastenbelegung | Liste „Taste → wirkt als“: zusätzliche Belegungen, Ziel ist eine PC-Taste | `key` (je Zeile eine) | sofort |
| | Gamepad | an/aus, Stickgeschwindigkeit, Belegung je Taste | `pad`, `pad_speed`, `pad.<taste>` | sofort |

Ton: Das Original liest Kartentyp, Musik und Digitalton aus `PSMCFG4.DAT` (+22h, +16h, +1Ah,
[STRUCTURES.md](../STRUCTURES.md)). Der Port legt die Datei beim ersten Spielstart an
(`runner.cpp` `ensure_psmcfg`, Kopf aus dem Programmabbild) und setzt bei jedem Start die drei
Felder aus `bifi2.cfg` als Überlagerung (`RunOptions::card/music/digital`, wie bisher `--card`).
Steht die Datei schon da, schreibt die Einrichtung die drei Felder auch hinein, damit sie zum
Original passt. Ports (`+18h` 388h, `+1Ch` 220h) bleiben fest: Die nachgebildete Karte liegt immer
dort. `--no-sound` und `--card` gelten nur für den Lauf.

Bildrate: Sie legt nur fest, wie oft die virtuelle Zeit für ein Bild angehalten und das Bild
gezeigt wird. Die Spiellogik rechnet `dt` aus der virtuellen PIT-Zeit
([frameloop.md](frameloop.md)), und die Stellen, die auf den Bildstrahl warten
(`vga_wait_vretrace`, XP00 `19D4:0132`, XP01 `2B72:0130`: Überblendungen und Bildbänder im
Intro, Übergänge in XP01 `1B7E`, `1D84`, `1DE4`, `1F48`, `173C`), warten auf einen eigenen
virtuellen VGA-Rücklauf mit 70,086 Hz (`Machine::wait_vretrace`, Modus 13h: 25,175 MHz /
(800 × 449)), unabhängig vom Bildtakt.
- Gemessen am Original (2026-12-03, `tools/dbx/retrace.py`, Logpoint am `retf` von XP00
  `19D4:0141` mit der BIOS-Uhr `0040:006C`, `re/private/obs/retrace1`, `retrace2`): Das Intro
  bis zum Hauptmenü hat 460 Rücklauf-Wartestellen, bei `cycles=3000` wie bei `30000`. In
  dichten Folgen (132, 132, 196 Aufrufe) 70,15, 70,15 und 69,61 Rückläufe je Sekunde bei
  `cycles=30000` (Auflösung der BIOS-Uhr ≈ ±1 %); bei `cycles=3000` 66–68 je Sekunde, dort
  dauert die Arbeit zwischen zwei Wartestellen manchmal länger als ein Rücklauf.
- Vorher (bis 2026-12-02) wartete der Port bis zur nächsten Bildgrenze: Bei 60 Hz liefen diese
  Stellen ≈ 14 % langsamer als das Original, bei 144 Hz doppelt so schnell (Hauptmenü nach
  ≈ 12 s bzw. ≈ 8 s). Seit der Umstellung ist der Durchspieltest in allen Zuständen gleich,
  nur rund 17 s virtuelle Zeit kürzer (`durchspiel.expect` neu).
„Monitor (VSync)“ nimmt die gerundete Bildwiederholrate des Bildschirms, auf dem das Fenster
liegt, und lässt das Frontend vom VSync takten (kein eigenes Warten). Schlägt VSync fehl,
taktet das Frontend selbst mit 60 Hz.

## Darstellung (`display.cpp`)
- Quelle 320×200 (VGA-Abbild mit DAC, 6 → 8 Bit wie bisher), Zielrechteck mittig im Fenster.
- Zielgröße: Seitenverhältnis 4:3 = 320×240 Einheiten, sonst 320×200. Ganzzahlig: Faktor
  `s = ⌊min(W/320, H/Höhe)⌋` (mindestens 1); bei 4:3 ist die Höhe `200·s·6/5` (Zeilen dann nur bei
  Vielfachen von 5 gleich hoch). Sonst größte Fläche, die passt.
- Scharf-weich: Spielbild mit nächstem Nachbarn auf `320·⌈Zielbreite/320⌉ × 200·⌈Zielhöhe/200⌉`
  vergrößern (Hilfstextur), dann bilinear aufs Ziel.
- Scanlines: je Quellzeile ein schwarzes Rechteck über die untere Zeilenhälfte mit Deckkraft
  `scanlines %`.

## Eingabe (`input_map.cpp`)
- **Tastenbelegung:** Eintrag `key = Quelle > Ziel` (SDL-Tastennamen, z. B. `key = Q > Escape`).
  Eine belegte Taste wirkt **nur** als Ziel; alle übrigen Tasten wirken wie bisher (PC-Scancode
  nach `pc_scancode`). F12 öffnet immer die Einstellungen und ist nicht belegbar.
- **Gamepad** (SDL-Gamepad-API, erstes angeschlossenes Gerät): linker Stick bewegt die Maus
  (Totzone 20 %, quadratische Kennlinie, `pad_speed` Pixel je Bild bei Vollausschlag,
  Grundwert 8 bei 60 Hz, auf die Bildrate umgerechnet), dann wie eine Hostmaus mit
  `mouse_scale`. Tasten `pad.<name> = Aktion` mit den SDL-Namen (`a`, `b`, `x`, `y`, `back`,
  `start`, `leftshoulder`, `rightshoulder`, `dpup`, `dpdown`, `dpleft`, `dpright`,
  `leftstick`, `rightstick`) und den Aktionen `none`, `mouse_left`, `mouse_right`, `settings`,
  `key:<SDL-Tastenname>`. Standard: `a` Linksklick, `b` Rechtsklick, `start` Esc
  (Optionsmenü), `back` Einstellungen.
- In der Einrichtung bedient das Gamepad die Oberfläche (ImGui-Navigation), Maus und Tastatur
  ebenso; die Spielmaus ist dann frei (kein relativer Modus).

## Konfigurationsdatei `bifi2.cfg`
Zeilen `schlüssel = wert` im SDL-Benutzerordner (README). Unbekannte oder kaputte Werte
fallen auf den Standard zurück; Werte werden auf ihren Bereich begrenzt. Neu: `setup_done`,
`aspect` (0 = 4:3, 1 = quadratisch), `integer_scale`, `filter` (0 scharf, 1 weich,
2 scharf-weich), `scanlines` (0–100), `frame_rate` (0, 60, 70, 75, 120, 144), `card` (0–5),
`music`, `digital`, `pad`, `pad_speed`, `pad.*`, `key` (mehrfach).

## Geprüft
2026-12-02 unter Xvfb (xdotool, Bildschirmfotos): erster Start mit leerem Benutzerordner zeigt
die Einrichtung, „Spielen“ gesperrt bis zum gültigen Ordner; mit `--data … --setup` Fassung
erkannt, „Spielen“ startet das Intro; F12 im Spiel zeigt die Einstellungen über dem
angehaltenen Bild, Esc kehrt zurück; `bifi2.cfg` wird geschrieben; Tastenbelegung hinzufügen
(Taste drücken) und Ziel wählen; alle vier Darstellungsarten (4:3, quadratisch ganzzahlig,
weich, scharf-weich mit Scanlines); Bildrate 144 Hz und Monitor (VSync); nach der Umstellung des Rücklaufs erscheint das
Hauptmenü bei 60 und 144 Hz zur gleichen Zeit.
UNVERIFIED: Gamepad (kein Gerät am Prüfrechner), Ordnerdialog aus der Einrichtung (Xvfb ohne
Portal), hohe Pixeldichte (HiDPI), Windows.
