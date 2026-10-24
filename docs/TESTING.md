# Verifikation (Phase 7) – Stand

Ziel: Der Port verhält sich wie das Original – Logik, Zeitverhalten, Zufall, Grafik, Klang.
Geprüft wird auf drei Ebenen.

## 1. Differenztests gegen das emulierte Original (Funktionsebene)
Einzelne Originalfunktionen laufen in Unicorn (`tools/re/emu.py`, entpacktes `XP01.EXE`
mit Relokationen bei Segment 1000h); dieselben Eingaben gehen an das Prüfprogramm
`build/bifi_probe`, das die portierte Funktion aufruft. Verglichen werden Speicherinhalte
(CRC-32) und Rückgabewerte nach jedem Schritt. Benötigt die lokalen Originaldateien in
`re/private/` (nicht im Repo).

```sh
cmake --build build && tests/re/run_all.sh
```

| Test | Original | Port | Umfang |
|---|---|---|---|
| `test_rib_vs_original.py` | `2E84:0000` RIB | `tools/extract/rib.py` (Referenz) | alle RIB-Dateien |
| `test_sprite_vs_original.py` | `2EA0:0E5F` sprite_draw_clip | `gfx/sprite.cpp` | Zufallsfälle mit allen Raumbildern, Clipping |
| `test_palette_vs_original.py` | `12AF:01A0` pal_ramp_build | `gfx/palette.cpp` | alle 4096 Parameter |
| `test_vpit_vs_original.py` | `29C8:0A3F` Zähler-ISR | `core/vtime.cpp` | 5 Perioden, 8300 IRQs, BIOS-Takt |
| `test_rng_vs_original.py` | `303D:0024` rnd_range | `core/rng.cpp` | 20 000 Aufrufe inkl. Grenzfälle |
| `test_dirty_vs_original.py` | `2C3C` Dirty-Blöcke | `gfx/dirty.cpp` | Zufallsfolgen aller 15 Operationen |
| `test_surface_vs_original.py` | `2B72` Zeichenfläche | `gfx/surface.cpp` | Rechtecke, Linien, Bilder, Ausschnitte |

Gefundene und nachgebildete Original-Eigenheiten: Clipping von `sprite_draw_clip` (links/oben
beschnitten → rechts/unten nicht), `dirty_copy_age` (Flag ≥ 2), `copy_rect_mark` (ohne
Zeilenvorschub), Wortzugriffe an Offset `0xFFFF` (kein Umlauf des zweiten Bytes).

## 2. Einheitstests (`build/bifi_tests`)
Formate und Prüfsummen der Originaldateien (nur mit `BIFI_DATA=<Ordner mit BIFI.PAK>`),
Regeln des Zeitgebers, Bildübergabe zwischen den Threads.

## 3. Beobachtungen am laufenden Original (DOSBox-X, `tools/dbx`)
Bisher: Zeitgeber-Raster und Zähler, RNG-Startzustand, Musik-Zeilenrate (siehe die
jeweiligen Modul-Dokumente). Geplant: aufgezeichnete Eingabefolgen im Original und im Port
abspielen und Bildschirminhalte vergleichen (Port: Aufnahme/Wiedergabe der Eingaben mit
virtuellem Zeitstempel, `--shot` für Bilder).
