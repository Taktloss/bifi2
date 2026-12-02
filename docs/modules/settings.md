# Einstellungsmenü (F12, nicht original)

Ersatz für das Setup-Programm `PSMCFG4.EXE` (AUFTRAG Phase 5: Setup durch Konfigurationsdatei
und Einstellungsmenü ersetzen; Bauweise vom Nutzer bestätigt 2026-12-02: Taste im Spiel).
Port: `src/platform/settings_menu.cpp`, eingebunden in `run_frontend` (`src/platform/frontend.cpp`).

## Bedienung
- **F12** öffnet und schließt das Menü (das Original belegt nur F1–F10; F10 beendet im
  Debug-Modus das Spiel, debugflags.md). Esc schließt ebenfalls.
- Pfeil hoch/runter wählt, links/rechts ändert, Enter/Leertaste schaltet bzw. führt aus. Maus:
  Linksklick auf eine Zeile wie Enter, Rechtsklick einen Schritt zurück. Keine Auswahl beim
  Überfahren (das Verlassen des relativen Mausmodus versetzt den Zeiger).
- Solange das Menü offen ist, gibt das Frontend kein Bild frei (`frame_tick`): Logik und
  virtuelle Zeit stehen, das letzte Bild bleibt unter dem Menü. Beim Schließen werden losgelassene
  Tasten und Maustasten an das Spiel weitergereicht (kein hängender Knopf).
- Schrift: eingebaute 8×8-Schrift von SDL (`SDL_RenderDebugText`, nur ASCII; Umlaute als ae/oe/ue).

## Einträge und Ablage
| Eintrag | Werte | Ablage | wirkt |
|---|---|---|---|
| Soundkarte | keine, SB 1.x, SB 2.0, SB Pro, SB 16 mono, SB 16 stereo, SB-kompatibel | „keine“: `bifi2.cfg` `sound = 0` (wie `--no-sound`); sonst `PSMCFG4.DAT` +22h Kartentyp 0–5 | nächster Start |
| Musik (FM) | an/aus | `PSMCFG4.DAT` +16h (`DS:1D16`, MUS-Modul laden) | nächster Start |
| Digitalton | an/aus | `PSMCFG4.DAT` +1Ah (`DS:1D1A`, DMA-Modul laden) | nächster Start |
| Mausgeschwindigkeit | 0,25–4 | `bifi2.cfg` `mouse_scale` | sofort |
| Vollbild | an/aus | `bifi2.cfg` `fullscreen` | sofort |
| Fenstergröße | 1–6 × 320×240 | `bifi2.cfg` `scale` | sofort |
| Datenordner | Ordnerdialog, muss `BIFI.PAK` enthalten | `bifi2.cfg` `data_dir` | nächster Start |

`PSMCFG4.DAT` (Aufbau: [STRUCTURES.md](../STRUCTURES.md)) liegt im Benutzerordner und wird
vom Port beim ersten Start angelegt (SB16 stereo, Werte wie vom Original-Setup geschrieben,
`runner.cpp` `ensure_psmcfg`); das Menü ändert nur die drei Felder oben. Fehlt die Datei noch,
sind Musik/Digitalton nicht änderbar. Die Ports (`+18h` 388h, `+1Ch` 220h) bleiben fest – die
nachgebildete Karte liegt immer dort. Kommandozeile (`--no-sound`, `--card`, `--mouse-scale`)
gilt nur für den Lauf und überschreibt die Einstellungen.

Geprüft (2026-12-02, Xvfb + xdotool): Menü öffnet/schließt, Werte landen in `bifi2.cfg` und
`PSMCFG4.DAT`; mit Musik aus bleibt die FM-Ausgabe beim nächsten Start stumm (WAV-Spitze 0
statt 13944 nach 15 s Intro).
