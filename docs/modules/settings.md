# Einrichtung und Einstellungen (nicht original)

Ersatz für das Setup-Programm `PSMCFG4.EXE` (AUFTRAG Phase 5: Setup durch Konfigurationsdatei
und Einstellungsmenü ersetzen). Bauweise vom Nutzer bestätigt (2026-12-02): Einrichtungsbildschirm
beim ersten Start und auf Wunsch, Oberfläche mit Dear ImGui, dazu Grafikoptionen (Seitenverhältnis,
Skalierung, Filter, Scanlines, Bildrate/VSync), Tastenbelegung und Gamepad.

Hauptmenü, eigene Ordnerliste und neues Aussehen: Entscheidung des Nutzers vom 2026-12-29
([Entwurf](../superpowers/specs/2026-12-29-hauptmenue-design.md)).

Port (`src/platform/`): `setup_ui.*` (Seiten), `menu.*` (Zeilen und Bedienung), `menu_look.*`
(Farben, Schriften, gezeichnete Klappe und Filmstreifen), `folder_list.*` (Ordner), `display.*`
(Darstellung des Spielbilds), `upscale.*` (Glättung), `input_map.*` (Tasten- und Gamepadbelegung),
`config.*` (`bifi2.cfg`), eingebunden in `main.cpp` und `run_frontend` (`frontend.cpp`).
Dear ImGui liegt unverändert in `third_party/imgui/` (MIT, `VERSION.txt`) und zeichnet nur; die
Zeilen und die Bedienung sind eigen. Schrift: Noto Sans (OFL, `fonts/OFL.txt`), verkleinert mit
`tools/fonts/make_fonts.sh`.

## Wann das Menü erscheint
- **Vor dem Spiel:** beim Start ohne Optionen, mit `--setup` (gleich auf der Seite „Einrichtung“),
  beim ersten Start (`bifi2.cfg` ohne `setup_done = 1`) und wenn die Daten fehlen oder nicht
  passen. Jede andere Option (`--data`, `--engine`, `--input` …) startet das Spiel direkt.
- Seiten: Hauptmenü (Spielen, Einstellungen, Einrichtung, Beenden), Einstellungen mit vier
  Reitern, Einrichtung, Ordnerliste, Auswahlliste, Taste belegen. Ohne gültige Daten steht statt
  „Spielen“ „Spieldaten wählen“.
- **Nach dem Spiel** geht es zurück ins Hauptmenü, wenn es vorher zu sehen war; jedes „Spielen“
  bekommt eine neue `Machine` und ein neues `Vfs`. Direkt gestartet endet das Programm. Das Fenster
  schließen beendet immer.
- **Im Spiel** mit **F12** (oder der Gamepad-Taste „Einstellungen“, Standard Back/View): dasselbe
  Menü über dem angehaltenen Bild mit Weiterspielen und Spiel beenden (mit Rückfrage). Solange es
  offen ist, gibt das Frontend kein Bild frei (`frame_tick`): Logik und virtuelle Zeit stehen.
- Das Spiel bekommt ein Loslassen nur für Tasten, deren Drücken es auch bekommen hat, und als
  dieselbe Taste (kein hängender Knopf, nichts aus dem Menü). Der Stick wirkt nach dem Menü erst
  wieder, wenn er einmal in der Mitte war.
- Vor dem Spiel immer im Fenster, mindestens 640×480; Vollbild ab „Spielen“ (`Display::set_in_game`).
- Ohne Fenster (`--shot`) gibt es kein Menü; der Datenordner kommt dann aus `--data`, der
  Konfiguration oder dem Ordnerdialog des Systems wie bisher.

## Bedienung
Maus, Tastatur und Gamepad teilen sich eine markierte Zeile; das zuletzt benutzte Gerät bestimmt
sie, eine ruhende Maus nicht. Hoch/runter wechselt nur die Zeile, links/rechts ändert den Wert,
Enter/A nimmt oder öffnet die Auswahlliste, Esc/B/Rechtsklick geht genau eine Seite zurück, Q/E und
LB/RB wechseln den Reiter. Auf der Startseite vor dem Spiel markiert „zurück“ nur „Beenden“.
Maße sind Anteile eines mittigen Kastens zwischen 4:3 und 16:9; in sehr kleinen Fenstern werden die
Zeilen größer und scrollen.

## Einstellungen
| Karte | Eintrag | Werte | Ablage | wirkt |
|---|---|---|---|---|
| Einrichtung | Datenordner | eigene Ordnerliste; Anzeige: `BIFI.PAK` gefunden, Fassung erkannt (Größe und CRC-32 aller Dateien, `data/manifest.cpp`) | `data_dir` | sofort vor dem Spiel, im Spiel ab dem nächsten „Spielen“ |
| | Benutzerordner | Pfad (Spielstand, `PSMCFG4.DAT`, `bifi2.cfg`), öffnet den Ordner | – | – |
| Bild | Vollbild | an/aus (Vollbild auf dem Desktop) | `fullscreen` | sofort |
| | Fenstergröße | 1–6 × 320×240 | `scale` | sofort |
| | Seitenverhältnis | 4:3 wie am Röhrenmonitor (Pixel 5:6, Standard) / quadratische Pixel (16:10) | `aspect` | sofort |
| | Nur ganze Vergrößerung | an/aus (größtes ganzzahliges Vielfaches, Rest schwarz) | `integer_scale` | sofort |
| | Darstellung | gleichmäßige Pixel (2, Standard: erst ganzzahlig vergrößert, dann bilinear) / geglättet (3) / scharf (0, nächster Nachbar) / weich (1, bilinear) | `filter` | sofort |
| | Röhreneffekt | 0–100 %, 0 = aus | `scanlines` | sofort |
| | Bildrate | 60 (Standard), 70, 75, 120, 144 Hz oder „Monitor (VSync)“ | `frame_rate` (0 = Monitor) | vor dem Spiel sofort, im Spiel ab dem nächsten „Spielen“ |
| Ton | Soundkarte | keine, SB 1.x, SB 2.0, SB Pro, SB 16 mono, SB 16 stereo (Standard), SB-kompatibel | `sound`, `card` | ab Spielstart |
| | Musik, Sprache und Geräusche | an/aus | `music`, `digital` | ab Spielstart |
| Maus & Tasten | Mausgeschwindigkeit | 0,25–4 | `mouse_scale` | sofort |
| | Tastenbelegung | Liste „Taste → wirkt als“: zusätzliche Belegungen, Ziel ist eine PC-Taste | `key` (je Zeile eine) | sofort |
| Gamepad | Gamepad | an/aus, Stickgeschwindigkeit, Belegung je Taste | `pad`, `pad_speed`, `pad.<taste>` | sofort |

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
- Gleichmäßige Pixel: Spielbild mit nächstem Nachbarn auf `320·⌈Zielbreite/320⌉ × 200·⌈Zielhöhe/200⌉`
  vergrößern (Hilfstextur), dann bilinear aufs Ziel.
- Geglättet (`upscale.cpp`): Vergrößerung auf 1280×800, dann bilinear aufs Ziel. Für jede Ecke eines
  Pixels entscheiden die Farbunterschiede entlang beider Diagonalen, ob dort eine Kante verläuft
  (Idee: xBR von Hyllian, eigene Umsetzung); der Teil dahinter bekommt die Farbe des Nachbarn.
  Rechnet auf Farbnummern mit einer Tabelle der Farbabstände, unter 2 ms je Bild.
- Röhreneffekt: verkleinertes Spielbild leicht aufaddiert (Leuchten), darüber ein Muster aus dunklen
  Lücken zwischen den Bildzeilen und feinen Farbstreifen (multipliziert). Bei weniger als zwei
  Fensterzeilen je Bildzeile schwächer, damit kein Flimmermuster entsteht. Ohne Shader, läuft mit
  jedem SDL-Renderer.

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
- Das Menü lässt sich immer mit dem Gamepad bedienen, auch wenn es für das Spiel ausgeschaltet ist;
  die Spielmaus ist dann frei (kein relativer Modus).

## Konfigurationsdatei `bifi2.cfg`
Zeilen `schlüssel = wert` im SDL-Benutzerordner (README). Unbekannte oder kaputte Werte
fallen auf den Standard zurück; Werte werden auf ihren Bereich begrenzt. `version = 2` seit dem Hauptmenü: Ältere
Dateien mit `filter = 0` (früherer Standard) werden einmalig auf `filter = 2` umgestellt. Dazu `setup_done`,
`aspect` (0 = 4:3, 1 = quadratisch), `integer_scale`, `filter` (0 scharf, 1 weich,
2 gleichmäßige Pixel, 3 geglättet), `scanlines` (0–100), `frame_rate` (0, 60, 70, 75, 120, 144), `card` (0–5),
`music`, `digital`, `pad`, `pad_speed`, `pad.*`, `key` (mehrfach).

## Geprüft
2026-12-29: `bifi_menu_test` (in `ctest`) bedient das Menü mit nachgemachten SDL-Ereignissen:
Tastatur, Maus und Gamepad, jede Einstellung, Ordnerwahl mit Fehlern, 640×480, 854×480 und
3440×1440; mit `bilder BREITExHÖHE ORDNER` speichert er jede Seite. Dazu das echte Programm unter
Xvfb: Menü → Spielen → F12 → Einstellungen → Spiel beenden → Menü → Spielen → Beenden.
Bild und Ton (`--shot`, `--wav`) an sieben Stellen des Durchspiels bis Bild 30 000 gleich wie vor
dem Hauptmenü. Windows-Fassung unter Wine: Hauptmenü erscheint.
UNVERIFIED: echtes Gamepad, echte Windows-Hardware, HiDPI.

Frühere Einrichtung:
2026-12-02 unter Xvfb (xdotool, Bildschirmfotos): erster Start mit leerem Benutzerordner zeigt
die Einrichtung, „Spielen“ gesperrt bis zum gültigen Ordner; mit `--data … --setup` Fassung
erkannt, „Spielen“ startet das Intro; F12 im Spiel zeigt die Einstellungen über dem
angehaltenen Bild, Esc kehrt zurück; `bifi2.cfg` wird geschrieben; Tastenbelegung hinzufügen
(Taste drücken) und Ziel wählen; alle vier Darstellungsarten (4:3, quadratisch ganzzahlig,
weich, scharf-weich mit Scanlines); Bildrate 144 Hz und Monitor (VSync); nach der Umstellung des Rücklaufs erscheint das
Hauptmenü bei 60 und 144 Hz zur gleichen Zeit.
