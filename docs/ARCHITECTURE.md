# Architektur des Ports (Phase 6)

Grundlage: Entscheidungen in `CLAUDE.md` (C++20, SDL3, CMake, Nuked OPL3, GPL-3.0-or-later;
Phase 6 vom Nutzer bestätigt am 2026-10-24). Analyse des Originals: `docs/`.

## 1. Originaldaten
- Der Port enthält **keine** Originaldaten. Der Nutzer stellt sie selbst bereit.
- Angenommen werden die **Original-Installationsdateien**: der Ordner mit `BIFI.PAK`
  (vom Datenträger). Der Port liest das Archiv direkt: XOR-Schicht und PKZIP mit den
  Methoden Stored/Implode ([formats/pak.md](formats/pak.md)), dazu ein eigener
  Implode-Decoder. Jede Datei wird gegen die CRC-32 aus dem Archiv geprüft.
  Es gibt keinen Installationsschritt und keine Kopie auf die Platte.
- Pfadsuche beim Start:
  1. Kommandozeile `--data <ordner>`
  2. Konfigurationsdatei
  3. wenn nichts gefunden: **Ordner-Auswahldialog** (`SDL_ShowOpenFolderDialog`); der
     gewählte Pfad wird in der Konfiguration gespeichert.
- Prüfung: Der Ordner muss `BIFI.PAK` enthalten; die erwarteten Archiveinträge werden
  über Name und CRC geprüft. Bei Abweichung (andere Version) erscheint eine klare
  Meldung.
- Der Implode-Decoder ist an allen 14 Einträgen des Originalarchivs geprüft (CRC, Prototyp
  2026-10-24). Das Archiv nutzt nur die Variante „4K-Wörterbuch, 2 Bäume“ (Flags 0); die
  übrigen Varianten sind nach Spezifikation umgesetzt, aber ungeprüft.
- **Daten in den Programmdateien:** Viele Tabellen und Texte liegen im Datensegment von
  `XP01.EXE`/`XP00.EXE`, z. B.:
  - Raumtabelle `3181:0007`, Aktionstabellen, Statuszeilen-Formate `DS:116A`,
  - Menü- und Rolltexte, Musikzuordnung `DS:1436`.

  Auch sie werden **zur Laufzeit aus den Originaldateien** gelesen: Eintrag aus
  `BIFI.PAK` → PARSEC-Hülle entfernen → LZEXE 0.91 entpacken
  ([../docs/BINARY.md](BINARY.md)) → Prüfsumme des entpackten Abbilds → Zugriff über die
  dokumentierten Adressen. Der Port enthält davon nur Adressen und Strukturbeschreibungen.
  Spiellogik in Codeform (Handler) wird portiert; Datentabellen werden gelesen, nicht
  abgeschrieben.
- Spielstände (`SAVEGAME.SAV/.CFG`) und Konfiguration liegen im Benutzerverzeichnis
  (`SDL_GetPrefPath`), nicht im Datenordner. Das Format ist byte-kompatibel zum
  Original ([formats/savegame.md](formats/savegame.md)).

## 2. Threads und Ablauf
```
 Hauptthread (SDL3)                 Logik-Thread                     Audio-Thread (SDL3)
 ───────────────────                ─────────────────────────        ─────────────────────
 Fenster, Ereignisse  ──Eingabe──▶  xp00_main → xp01_main            OPL3 (Nuked) +
 Bild aus VGA-Abbild  ◀──Bild────   (1:1 portierte Funktionen)       Sample-Mischer;
 Palette, Skalierung                blockiert an Zeitpunkten ───▶    MUS/MDH-Sequenzer im
                                    des Originals                    virtuellen PIT-Takt
```
- **Logik-Thread:** führt die Funktionen des Originals 1:1 portiert aus, mit
  verschachtelten Schleifen, Raumhandlern und Warteschleifen. Er blockiert dort, wo das
  Original auf Zeit oder Eingabe wartet.
- **Hauptthread:** SDL3-Ereignisse in Original-Eingabe übersetzen (Maus in Mickeys,
  Tasten in Scancodes nach `2819`). Er zeigt das VGA-Abbild (64000 Byte + DAC-Palette)
  skaliert an.
- **Audio-Thread:** erzeugt Klang aus den Befehlen des Logik-Threads (Musik
  starten/stoppen/blenden, Geräusche). Er arbeitet im eigenen, ebenfalls virtuellen
  Takt ([modules/sound.md](modules/sound.md)).
- **Austausch:** Logik und Hauptthread tauschen über einen Bildpuffer mit Übergabe pro
  Bild und eine Eingabewarteschlange. Mit dem Audio-Thread läuft der Austausch über
  einen Befehlsring und einen atomaren Rückmeldezustand (Blendstufe, „spielt“,
  aktuelle Zeile).

## 3. Virtuelle Zeit
- Ein **virtueller PIT** mit 1 193 182 Hz und dem IRQ-Raster 2386 Takte führt alle
  Zeitnehmer des Originals exakt nach denselben Regeln ([modules/timer.md](modules/timer.md)):
  - Zählerblock `DS:1CE8` (ms, 1/120 s, 1/100 s, 1/10 s),
  - Rückruf-Slots (Maus 50 Hz),
  - Watchdog (entfällt).
- **Bildtakt:** Der Port erzeugt Bilder mit fester, einstellbarer Rate (Standard 60 Hz).
  - Erreicht der Logik-Thread die Bildausgabe (`screen_present` u. a.), läuft die
    virtuelle Zeit bis zur nächsten Bildgrenze.
  - Die dabei fälligen IRQs werden in Reihenfolge abgearbeitet (Zähler, Slots).
  - Das Original berechnet danach `dt` selbst aus den Zählern.
  - Warten auf den Bildstrahl (`vga_wait_vretrace`) läuft bis zum nächsten virtuellen
    VGA-Rücklauf (70,086 Hz, am Original gemessen), nicht bis zur Bildgrenze; so hängt kein
    Ablauf vom eingestellten Bildtakt ab ([modules/settings.md](modules/settings.md)).
- **Warteschleifen** wie `while (DS:1CF6 < n) timer_watchdog();` (Einblendungen,
  Übergänge): Jeder Durchlauf verbraucht eine feste Zahl virtueller Takte, die
  „virtuelle CPU“. Das VGA-Abbild wird an den Bildgrenzen ausgegeben.
  - Schleifen, die **ohne** Aufruf auf einen Zähler warten, bekommen an der
    portierten Stelle einen ausdrücklichen `vcpu_spend(n)`-Aufruf mit `// orig:` und
    Begründung.
  - Ein Beispiel ist die Überblendung im Startmenü `1C5E:064B`, deren
    RNG-Verbrauch im Original von der CPU abhängt.
  - **Abweichung, dokumentiert:** Das Original hängt hier von der CPU ab; der Port ist
    deterministisch. Die Kosten je Schleife sind einstellbar.
- **Tests:** Ein Aufzeichnen/Abspielen-Modus schreibt Eingabeereignisse mit virtuellem
  Zeitstempel. Zusammen mit einem festen RNG-Startwert ist jeder Lauf reproduzierbar
  (Phase 7).

## 4. Zustand und Speicher: DOS-Speicherabbild (Entscheidung 2026-10-24)
- Der Port hält einen nachgebildeten DOS-Speicher (1 MiB + 64 KiB, `core/dosmem`). Das
  entpackte Programmabbild aus der Originaldatei wird **wie in DOSBox** geladen: PSP bei
  Segment `0814h`, Abbild ab `0824h`, Relokationen angewendet. Damit stimmen alle
  Laufzeitadressen mit dem laufenden Original überein; Speicherabzüge aus DOSBox-X (`tools/dbx`)
  sind direkt vergleichbar. Ghidra-Adressen (Basis 1000h) werden mit
  `seg = ghidra − 1000h + 0824h` umgerechnet (`core::ghidra_seg`).
- Das Datensegment (DGROUP, Ghidra `350A`) enthält damit von Anfang an alle Tabellen und
  Texte des Originals (aus der Datei des Nutzers, nicht aus dem Repo).
- Portierte Funktionen lesen und schreiben über die Original-Adressen und -Offsets
  (`ds.u16(0x200C)`, `p.u16(0x14)`); far-Zeiger bleiben `seg:off`-Werte im Speicher. Das
  bildet Zeigerarithmetik, Normalisierung, Überläufe und Lesen über Grenzen genau nach und
  hält den Spielstand byte-kompatibel.
- Der Bildschirm ist das Segment `A000h` desselben Speichers (64 KiB, sichtbar die ersten
  64000 Byte).
- Interne Zustände der Assembler-Module, die nur deren eigene Routinen nutzen (z. B. die
  Zähler des Zeitgebers), dürfen als C++-Zustand gehalten werden (die Dirty-Blöcke liegen
  inzwischen doch im Speicher, `2C3C:0000`/`0FA0`/`23BF`, weil `dirty_to_tilemap` über das
  Ende der Flags hinaus liest); die Differenztests sichern die Gleichheit. Zustände, die **anderer** Code über
  Zeiger verändert, liegen dagegen an der Originaladresse: Das Sprite-Ziel
  (`2EA0:00D4…00E3`) wird z. B. von `16E3:0209` über `sprite_target_state` direkt
  beschrieben. Reine Temporärvariablen einer Routine (Clip-Werte `2EA0:00C2…00D3`) werden
  nicht nachgebildet; der Prüfstand blendet sie aus (`SKIP` in `tests/re/xp01diff.py`).
- 16-Bit-Arithmetik genau nachbilden (`int16_t`, `uint16_t`, Hilfen für `imul`/`idiv`/`adc`).

## 5. Quellbaum
```
src/
  main.cpp            Start, Datenpfad, Threads
  platform/           SDL3: Fenster/Skalierung, Eingabe, Audio-Ausgabe, Dialoge, Pfade, Konfiguration
  core/               dosmem (DOS-Speicherabbild), vtime (virtueller PIT), rng (303D, 2819:1198),
                      machine (Speicher, Zeit, Eingabe, Bildübergabe)
  data/               pak (XOR + Implode), rib, fgroup/memgroup, psmp2l, psmdrv-Daten (keine Treiber),
                      bfroom-Teile (NOD/ANI/DLG/MBX/RDO), cmbmou/panels/player/dialog, savegame
  gfx/                surf (2B72), dirty (2C3C), sprite/font (2EA0, 13F7), effects (1B7E), palette (10D7, 12AF)
  audio/              opl (Nuked-Anbindung, Registerschatten), mus (PLX-Interpreter), mdh, mixer (DMA-Mischer
                      je Kartenmodell), sfx
  engine/             19B6 Raum/Verben, 180C Dialog, 15DC Wege, 1751 Inventar/Leiste, 1FE3 globale Aktionen,
                      1EE6 Spielstand, 1C5E Optionen, 2819 Eingabe, 1F48 Animation, 1284 Rolltext, …
  rooms/              ein Modul je Raummodul des Originals (room_20BC.cpp …), Raumtabelle 3181:0007
  engine/program.h    Basis von Xp01/Xp00: Speicherzugriff, DAC, DOS-Dienste, Funktionen ohne Datenadressen
  engine/dosfiles     DOS-Hüllen (XP01 2FF3/3017, XP00 1CEC/1D03), CS-Variablen über Layout je Programm
  engine/xp00*        XP00 (Intro, Hauptmenü, Jukebox), Klasse Xp00 mit eigenem DOS-Abbild
third_party/nuked-opl3/
tests/                Einheitstests (Formate, Implode, RNG, Zeitgeber, MUS gegen Referenzwerte)
```
- **Ein Programm** `bifi2` enthält XP00 und XP01. Der Ablauf von `BIFI.BAT` (XP00, bei
  Rückgabe 0 weiter mit XP01) wird intern nachgebildet.
- Portierte Funktionen tragen `// orig: XP01 SSSS:OOOO name`; in beiden Programmen
  byte-gleiche Funktionen ohne Datenadressen (`engine::Program`) tragen beide Adressen
  (`// orig: XP01 306F:0000 / XP00 1D47:000A mem_set`). Gleicher Code mit verschobenen
  Segmenten oder CS-Variablen (PSM, Sprites, Zeichenfläche, DOS-Hüllen, Heap, Eingabe, P2L) ist
  ebenfalls gemeinsam; die Adressen je Programm stehen in `ProgramLayout`/`HeapLayout`. Was
  gemeinsamer Code an programmeigenen Funktionen braucht (`fatal_exit`, `path_make`, `xalloc`),
  ist in `Program` virtuell und in `Xp01`/`Xp00` umgesetzt. Unsicheres wird als
  `// UNVERIFIED:` markiert.
- **Raummodule** werden direkt aus den Listings übertragen, Funktion für Funktion. Die
  Raumbeschreibung (Vorlage `docs/modules/rooms/room04.md`) entsteht dabei.

## 6. Klang
- Die PSMDRV-Treiber werden **nicht** ausgeführt; ihr Verhalten wird nachgebaut:
  - der MUS-Interpreter bis auf die Register genau, mit Nuked OPL3,
  - der MDH-Sequenzer im Zeilentakt,
  - der Sample-Mischer mit Rate und Schrittweite wie im gewählten Kartenmodell.
- Standard ist „SB 16 stereo“, 22 050 Hz; ein Schalter wählt das Modell der übrigen
  Karten.
- Die Mischerüberlast (Rate senken, Stimmen abschalten) ist CPU-abhängig und daher aus,
  nur als Option verfügbar.

## 7. Optionen (Abweichungen standardmäßig aus)
- Bugkorrekturen jeweils einzeln schaltbar, z. B. nicht gespeicherte Dialogmerker oder
  das Labyrinth-Byte `3446:0BA3`.
- Bildrate, Skalierung (ganzzahlig/Seitenverhältnis 4:3), Kartenmodell, Kosten der
  virtuellen CPU, fester RNG-Startwert.
- Debug-Schalter des Originals (`#JumpCheat` u. a.) als Kommandozeilenoptionen.
