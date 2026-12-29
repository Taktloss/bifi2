# Arbeitsprotokoll

## Sitzung 1 – 2026-10-23: Phase 0 + Phase 1

### Erledigt
- Projektstruktur (`src/ tools/ tests/ docs/ re/private/ re/symbols/`), Git-Repo, `.gitignore`
  (Originaldaten und `re/private/` ausgeschlossen).
- Werkzeuge ohne sudo eingerichtet (docs/SETUP.md): deark, capstone, unicorn, JDK 25,
  Ghidra 12.2 headless, Turbo C 2.01 (nur Bibliotheken).
- **Phase 0:** Vorrecherche (docs/PRIOR_ART.md) – keine Ports/Dokus vorhanden. Alle Dateien mit
  SHA-256 erfasst (docs/FILES.md). Referenzversion festgelegt; die archive.org-Kopie ist identisch.
- Installer analysiert: `BIFI.PAK` = PKZIP mit 32-Byte-XOR (docs/formats/pak.md),
  `INSTALL.CFG` = Text mit gesetztem Bit 7. Spiel lokal extrahiert (CRC ok).
- **Phase 1:** PARSEC-Hülle + LZEXE entfernt, Ergebnis per Unicorn-Emulation des Original-Stubs
  byte-identisch verifiziert. Compiler (Turbo C 2.0x, modifizierter Startup), Large Model,
  RTL-Anteil, Segmente, Interrupt-Hooks, Port-I/O, Timer-Kern erfasst (docs/BINARY.md).
  Symbol-/Segmentlisten in `re/symbols/`.

### Offen / nächste Schritte (nach OK des Nutzers)
1. ~~DOSBox-X mit Debugger~~ (erledigt, siehe unten).
2. Phase 2: Ghidra-Analyse XP01/XP00 systematisch (Module gruppieren, Namen vergeben),
   Export nach docs/FUNCTIONS.md, docs/STRUCTURES.md. Gemeinsame Bibliothek XP00/XP01 einmal
   analysieren.
3. Phase 3 vorziehen, soweit für Phase 2 nötig: Container „RIB\0“, „PSMLST“, BFROOM/INTROS-
   Offsettabellen, PSMDRV.DAT (Treibercode!).
4. Implode-Dekoder für direkte Nutzung von BIFI.PAK im Port.

### Offene Fragen
- Tastatureingabe: kein INT 9/INT 16h in XP01 – wo wird die Tastatur gelesen? (PSMDRV? BIOS-Datenbereich?)
- XMS: String vorhanden, kein INT 2Fh gefunden.
- Zweck von PRGVER.DAT (Versions-/Integritätsprüfung?).
- Wofür wird die CPU-Kalibrierschleife `XP01 29C8:1883` verwendet (Timing!)?
- Funktionen, die Ghidra in DGROUP (`XP01 350A:…`) angelegt hat – Daten oder Code?
- RTL-Version: einige TC-2.01-Module passen nur teilweise (TC 2.0? angepasste RTL?).

## Sitzung 1 (Fortsetzung) – 2026-10-23: nach OK des Nutzers

### Entscheidungen
- Nutzer-OK zum Phase-1-Bericht; damit gelten die Empfehlungen: C++20 + SDL3 + CMake,
  Lizenz GPL-3.0-or-later (`LICENSE`, kanonischer Text von gnu.org).

### Erledigt
- DOSBox-X (heavy debug) aus dem Quellcode gebaut, lokaler Patch für Fernsteuerung
  (`tools/dbx/`). Das Original läuft damit unsichtbar und reproduzierbar: Setup, Intro,
  Hauptmenü, Neues Spiel bis in den ersten Raum.
- Beobachtungen:
  - `PSMCFG4.EXE` schlägt SB16 (220/IRQ 7/DMA 1, FM 388) vor und schreibt 36 Byte
    `PSMCFG4.DAT` (Felder noch nicht analysiert).
  - XP00 bricht ohne `PSMCFG4.DAT` mit „DOS-Fehler : Kann "PSMCFG4.DAT" nicht finden!“ ab.
  - Maus: XP00/XP01 lesen INT 33h/0Bh (Mickeys) und führen den Cursor selbst
    (XP00 `1888:0C89`, XP01 `2819:0D79`; Position DGROUP `0270/0272` bzw. `0486/0488`),
    mit eigener Beschleunigung.
  - Nach „Neues Spiel beginnen“ zeigte XP01 zuerst das Menü „Spieloptionen“.
    UNVERIFIED: Normalverhalten oder Folge des durchgereichten Mausklicks?
- Offener Werkzeugpunkt: Haltepunkt auf `XP01 2819:0D79` hat nicht ausgelöst (Haltepunkte
  an anderer Stelle funktionieren). Die Routine läuft im Timer-Interrupt (Slot 0);
  UNVERIFIED, ob der DOSBox-X-Debugger dort Haltepunkte prüft.

### Phase 2 (begonnen)
- Werkzeuge: `tools/re/segdis.py` (+`segdis_all.sh`, rekursiv, Sprungtabellen, Namen),
  `funcsum.py` (Funktionsübersicht), `funcmatch.py` (XP00↔XP01), `strrefs.py`,
  `emu.py` (Originalfunktionen in Unicorn aufrufen), Ghidra `ApplyNames`/`DumpListing`/
  `FuncReport`. Namensdatei `re/symbols/xp01.names.txt` → `docs/FUNCTIONS.md` (generiert).
- Benannt/dokumentiert: Bibliothek (DOS, Strings, Speicher, Heap, Turbo-C-RTL, RNG
  `303D:0024`), Timerkern 29C8 (docs/modules/timer.md, am Original verifiziert),
  Eingabe 2819 (docs/modules/input.md; eigene INT-9-Handler – offene Frage gelöst),
  Grafikprimitive 2B72, Palette/Relokation 10D7, Systemmodul 1104 (Laden, FGROUP, Exit).
- Hauptschleife und Raumtabelle `3181:0000` (docs/STRUCTURES.md).
- Dekompilat von Ghidra ist für viele Funktionen unbrauchbar (Far-Segmente über ES,
  Sprungtabellen) → Listings lesen.

### Phase 3 (begonnen)
- RIB-Kompression (docs/formats/rib.md) – Python-Nachbau, per Emulation des Originals
  byte-identisch verifiziert (`tests/re/test_rib_vs_original.py`).
- FGROUP-Container (docs/formats/fgroup.md), INTROS.DAT dekodiert (Bilder/Teilpaletten).
- BFROOM: je Raum eine Speicher-Gruppe mit 6 Teilen NOD/ANI/OMP/DLG/MBX/RDO
  (Endungen aus `DS:04E3`, Entwicklermodus lädt `RESOURCE.TMP\RDAT\ROOMnn.<ext>`).
  Lader `XP01 12D5:01AA`. Formate der Teile: offen.

### Stand nach weiterer Arbeit (2026-10-23)
- Spielstand/Optionen vollständig: `docs/formats/savegame.md` (Prüfsummen setzen den RNG neu!).
- Versteckte Schalter: `docs/modules/debugflags.md`.
- Ressourcen CMBMOU/PANELS/PLAYER/DIALOG: `docs/formats/resources.md`; Dekodierung per
  `tools/extract/export_png.py` optisch geprüft (Räume, Cursor, Leiste, Figur).
- Benannt (XP01, 410 Namen in Ghidra): zusätzlich 1000, 1060, 12AF, 15DC (grob), 173C, 1751,
  1B73, 1C59, 1C5E, 1E5C (PSMP2L), 1EC8, 1EE6, 206F, 2975 (PSM-Stubs), Einstiege 180C.
- XP00: 129 Namen per `tools/re/transfer_names.py` übertragen + 105C/1311 (Intro/Menü/Jukebox).

### Fortsetzung (2026-10-23, nach „mach weiter“)
- Dialogbäume aus `180C` belegt (Knoten statt Textbereiche; frühere Lesart korrigiert),
  Steuercodes, Anzeigedauer, Dialog-API; Prüfung über alle Räume (451 Bäume, 2525 Knoten).
- MBX = Klickzonen; Zonentexte 2–6 über Standard-Verbhandler den Verben 6/4/1/7/2 zugeordnet.
- Aktionstabellen `1E40` (Verb × Objekt → Handler), globale Tabelle `3336:0130` dekodiert.
- Raumtabelle neu ausgerichtet (Basis `3181:0007`), Rückruffelder, `docs/modules/rooms.md`.
- Tastenkürzel/Cheats im Raum (F2 Raumsprung, Umschalt+F2 alle Gegenstände, F10 Ende).
- `docs/GAMELOGIC.md` angelegt; alle Seed-Stellen des Spiel-RNG belegt (Anfangswert 0,
  CFG-Seed beim Start, Laden/Speichern).
- Kandidat Original-Bug: Dialog-Merker `DS:2BEA…` werden nicht gespeichert.

- Verb-/Objektsteuerung `docs/modules/verbs.md`; NOD-Wegegraphen + Wegsuche, OMP (damals fälschlich „ungenutzt“, korrigiert 2026-10-24),
  `DS:2D08` = Raummusik; Labyrinth-Wegweiser (`2746`); PSMP2L (Samples/Patterns/Stücke),
  PSMDRV (Modulköpfe, Stubtabellen), PRGVER (Versionstext, `/VERSION`).

- RNG-Anfangszustand 0 im Original bestätigt (Haltepunkt); erster Verbraucher zeitabhängig
  (Überblendeffekt im Startmenü) → Zustand bei Spielbeginn schon im Original nicht fix.
- Raum-/Aktionshandler automatisch benannt (`tools/re/roomnames.py`, 712 Namen in Ghidra),
  Querverweise der Raummodule `docs/modules/roomxref.md` (`tools/re/roomxref.py`).
- Raum 91 = Pseudoraum „Spielstand laden“.

- Schriftsatz (CMBMOU Eintrag 15) + Textausgabe `2EA0`, Textaufbereitung `1E17`, Sprechblasen
  `1D22`; Anzeigedauer korrigiert (zählt Zeichen); Optionsfelder der CFG belegt.
- Raumwechsel-Übergang (`1B7E:0215`, Farbe zufällig 1–6).
- Phase 5 begonnen: MUS-Modul = OPL-FM-Abspieler (`docs/modules/sound.md`),
  `segdis.py --raw` für Treibermodule.

### Erledigt 2026-10-24 (Phase 5, Klang)
- Raumnamen in `rooms.md` bleiben (Entscheidung des Nutzers).
- MUS: PLX-Spurformat, Timer-Handler `0A71`, Instrumente, Frequenztabelle, Blenden,
  Wiederholung, Einsprünge (4 = Tonhöhe, nicht Lautstärke – korrigiert); Importe; Tickrate
  = PIT-Takte (≈ 8 Zeilen/s), Ausführung per Restzähler im Timerkern.
- Liedstruktur MTCVTS (PLX + 8 Samples + MDH); Sample-Teil MDH (DMA-Modul als
  Musik-Rückruf, Wartezeiten in Zeilen); Dienstkette `2975:0006` zwischen den Modulen.
- SM8-Format, DMA-Mischer (Rate, Schritt, Lautstärke, Wiederholung), Geräusch-Einsprung.
- PSMCFG4-Felder und Treiberwahl in `sys_init`.
- Werkzeug `tools/extract/plx.py`: prüft PLX und MDH aller 12 Stücke fehlerfrei.

### Erledigt 2026-10-24 (Fortsetzung)
- Phase 5: DMA-Ausgabe aller vier Kartenmodule, Kartentyp-Kodierung (PSMCFG4.EXE),
  Zeilenrate der Musik im Original gemessen (8,02/s, Formel bestätigt).
- `segdis`: benannte Handler als Einstiege, Sprungtabellen erst nach bekanntem Code →
  Raummodule vollständig dekodiert (vorher fehlten Handler); RNG-Aufrufer jetzt 79.
- Verbnummern belegt; Dialogereignis-Schnittstelle + globale Vorverarbeitung
  (`dialog_events.md`); Spielvariablen-Zugriffstabelle (`gamevars.md`, `gamevars.py`).
- Raum 4 und 5 inhaltlich (`docs/modules/rooms/`) als Vorlage.
- Engine fertig benannt (außer Laufzeitbibliothek/Startcode): 1284 Rolltext, 1B7E
  Einblendeffekte/Text/Speicherverfolgung, 180C Dialog-Eingabe/Menü, 19B6, 15DC, 1FE3,
  1F48, 13F7, 2EA0. Wegesystem: Bewegung je Bild exakt (`walk_advance`).
- Werkzeug `tools/re/compact.py` (kompakte Listings).

### Phase 6 begonnen (2026-10-24)
- Entscheidungen des Nutzers (CLAUDE.md): Originaldaten stellt der Nutzer bereit (BIFI.PAK,
  Ordnerdialog), Logik-Thread 1:1, feste einstellbare Bildrate. Architektur:
  `docs/ARCHITECTURE.md`.
- Datenschicht `src/data`: BIFI.PAK (XOR, eigener Implode-Decoder), PARSEC + LZEXE 0.91 →
  Programmabbilder; alle Prüfsummen gegen Referenz geprüft (`tests/test_data.cpp`).
- SDL3-Grundgerüst `bifi2`: Datenordner (`--data`, Konfiguration, Ordnerdialog), Archivprüfung,
  Fenster 4:3 mit 320×200-Puffer (noch leer).

### Port, Stand 2026-10-24 (abends)
- Entscheidung: DOS-Speicherabbild (CLAUDE.md, ARCHITECTURE.md §4); Programm wird wie in
  DOSBox geladen (0824h), Engine-Funktionen arbeiten auf Original-Adressen.
- Kern: virtueller PIT (gegen ISR geprüft), RNG (geprüft), Machine (Logik-Thread,
  Bildübergabe), DOS-Speicher, deterministischer Heap (Zustand im Speicher), virtuelles
  Dateisystem (BIFI.PAK + Benutzerordner), DOS-Dateidienste.
- Grafik: Palette/Rampen, Sprite-Zeichner (Clip-Eigenheit), Dirty-Blöcke, Zeichenfläche –
  alle per Emulation geprüft.
- Engine (Xp01), alles per allgemeinem Prüfstand (ganzer Speicher) ohne Abweichung:
  10D7, 306F, 2FF3/3017, 3044 (Teil), 1104 (Dateien, FGROUP, Speichergruppen, file_load,
  cmdline_option), 206F, 2E84, 1E5C (PSMP2L), 1EC8 (Geräusch-Slots), 1E40 (Aktionstabellen
  registrieren), 1060 (versteckte Schalter, `game_init_resources`), 12D5 (`room_load` mit
  OMP), 12AF:0000, 1C59, 1F48:082B, 3076, 2C3C (Dirty-Blöcke im Speicher), 27C7
  (Skalierer, befehlsgenau), 2EA0 (Sprites im Speicher), 16E3 (`room_redraw`),
  Turbo-C-Hilfen 1000:01C8/0290/02B1/02F2/0336. Der Prüfstand vergleicht auch Abbrüche,
  ruft near-Funktionen auf und kann zwischen Aufrufen Speicher setzen (POKE).
- Erster Raum wird über die portierte Engine gezeichnet (Bild im Speicher geprüft).
- Doku-Korrekturen dieser Sitzung: Schalter `#RaumInfo` (nicht `#InfoRaum`), Aktionstabellen
  (Objektfeld +6, Rückgabe Offset+1), `dirty_test` liefert Zeilenzahl, OMP-Format vollständig.
- Plattform: SDL3-Frontend, Datenordner-Auswahl, `--shot`; vorläufiger Raumbetrachter.
- Korrekturen dabei: OMP wird ausgewertet (vorher falsch „ungenutzt“), `path_make`-Semantik,
  `dirty_copy_age`, Werkzeug `compact.py` (blendete Logik aus).
- Offen/bewusst abweichend: Original-Allokator 307D nicht portiert (Adressen sind schon im
  Original maschinenabhängig); `fatal_exit` als Ausnahme.

### Nächste Schritte
1. Bildaufbau wie beim Betreten eines Raums: aus `sys_init` Palette/Rampen, Rückpuffer
   `DS:1D24`, Zeichenfläche (2B72) und Sprite-Ziel; `room_show` (19B6:00BB) mit
   `sprites_update(0)`, `panel_draw` (1751), Einblendeffekten (1B7E) und `screen_present`
   (1B7E:000E). Dann im Programm `bifi2` den Betrachter durch die Engine ersetzen.
2. Animationen (13F7, ANIS-Zustandsmaschine), Eingabe (2819), Verben (19B6), Dialoge (180C),
   Wege (15DC), Raummodule; Klang.

### Stand 2026-10-24 (spät): Dialoge – Pause auf Wunsch des Nutzers
- Committet (0c35a2c): 13F7 (ANIS), 1F48 (Raumbindung), 19B6:0004 `room_enter`, 1B73 Spieler.
- Neu portiert: 1E17 (Textfunktionen), 1D22 (Sprechblasen, Menü, `text_wrap_len` 1D22:0558),
  180C (gesamte Dialogmaschine), 1104:0640 `cursor_set_select`. Test
  `tests/re/test_dialog_vs_original.py` (echte Bäume aus Raum-DLG/DIALOG.DAT in 15 Räumen,
  dazu synthetische Bäume in Raum 30): zuletzt 1515 Fälle ohne Abweichung (ohne synth.);
  voller Lauf mit synthetischen Bäumen: 1717 Fälle, 2 Abweichungen (inzwischen behoben, Stand
  2026-12-02: 1710 Fälle, 0 Abw., 7 Schritte mit Befehlsgrenze übersprungen, dialog.md); Abdeckung 180C 363/384, 1D22 67/68, 1E17 82/85.
- Befunde: nur **2** Dialogslots (Schleifen ab `si = 2` mit Vordekrement);
  `dlg_active_speakers` prüft nur Slot 1; 1D22:0558 ist `text_wrap_len` und wird benutzt;
  `bubble_draw` setzt die Farbe nur einmal (Farbwechsel wirkt über Zeilen hinweg).
- **Original-Bug:** Auswahlmenü – sind die Optionstexte zusammen > DS:1EC4 (500) Byte, wird
  der Restplatz FFFFh und `text_expand` überschreibt den Heap (im Port nachgebildet).
- Sprecherart > 3 (nur durch ungültige Aufrufe) nutzt im Original SI/DI/Stapel des Aufrufers;
  Port: UNVERIFIED-Modell, im Test ausgeschlossen.
- Prüfstand: Emulatorstapel begann bei 9000:FFF0 = im Scratch-Segment 9F00 (Mausmodell wurde
  überschrieben) → jetzt `STACK_TOP = 0xEFF0` (tools/re/emu.py). `XP01DIFF_VERBOSE=1` zeigt
  abweichende Bereiche und Aufrufe.

### Nächste Schritte (ab hier weiter)
1. Abdeckung des Dialogtests prüfen (Skript covdlg.py im Scratchpad: Haken auf Sprungziele
   180C/1D22/1E17); restliche Lücken liegen in `dlg_step` (Knotenflags) – über synthetische
   Bäume schließen oder als unerreichbar begründen.
2. Doku `docs/modules/dialog.md` schreiben; `docs/formats/resources.md` und
   `re/symbols/xp01.names.txt` korrigieren (2 Slots, `text_wrap_len`, `dlg_active_speakers`);
   `docs/TESTING.md` ergänzen; übrige Tests nach der Stapeländerung erneut laufen lassen.
3. `room_show` (19B6:00BB), `room_leave`, `game_frame`, dann Betrachter in `bifi2` ersetzen.

### Stand 2026-11-23: Raumablauf und Verbsteuerung
- Committet:
  - 15DC Wegsuche und Laufen.
  - printf-Familie (3110/3122/3177).
  - 19B6 room_setup, room_leave, game_frame, Statuszeile und world_update.
  - 16E3/1F48 Ebenenhilfen, 1E40 actions_dispatch, 2EA0 Roh-Blitter.
  - 19B6 Verbsteuerung komplett mit input_process.
  - 12D5 room_unload und 1F48 ani_save_state.
- Alle Differenztests ohne Abweichung. Die Regression `run_all` war bis `test_walk` grün.
  - test_verbs: 721 Fälle.
  - test_room_unload: 170 Fälle.
  - test_room_setup: 1068 Fälle.
  - test_actions_dispatch: 400 Fälle.
- Testtechnik neu:
  - Handler-Testrümpfe `mov ax, imm; retf`. Die Probe wertet sie über `Xp01::test_stubs` aus, im Spiel ist das aus.
  - `BIFI_PROBE` zeigt auf eine eingefrorene Kopie der Probe. Die Probe nie neu bauen, während Tests laufen.
  - Der Prüfstand leert die DOS-Handles je `check_seq`. Abläufe über Dateien deshalb in eine Folge legen.
- Befunde:
  - `room_unload` liest bei Art 7 → 7 einen uninitialisierten Zeiger. Das ist folgenlos, siehe docs/formats/room.md.
  - `action_escape` gibt im überspringbaren Fall 0 zurück, nicht 1.
- Noch nicht portiert, im Port Abbruch bei Aufruf:
  - Optionsmenü `1C5E:0436`.
  - `debug_room_select` `19B6:04CA`.
  - `timer_set_base_rate` `29C8:166D` (nur in VirtualPit).

### Stand 2026-11-23 (später): Engine läuft im Programm, Raum 4 spielbar
- `sys_init` portiert, Doku `docs/modules/sysinit.md`. Die VirtualPit-Zähler liegen im DOS-Speicher.
- Entwicklungsmodus `bifi2 --engine-room N`, Doku `docs/modules/runner.md`:
  - XP01 aus BIFI.PAK, Startzustand wie in DOSBox, Raumtabellen-Handler oder generischer Ersatz.
  - Maus (relativ) im Frontend.
  - Eingabeskripte `--input`, mit `--shot/--frame` deterministisch.
  - `--lenient` (Abweichung, nur zum Erkunden).
  - `--entry`.
- Portiert:
  - `1FE3` globale Standard-Aktionen (test_glob_actions: 1122 Fälle, 0 Abw.).
  - `19B6:186C room_dialog_event`, `1A75 room_ani_event`, `15DB dlg_say_next`.
  - Raum 4 (`20BC`) komplett (test_room04: 314 Fälle, 0 Abw.).
  - Flure `24F9` (Räume 18, 19, 30–35; test_corridor 430 Fälle) und Aufzug `2715` (Raum 36; test_lift 201 Fälle).
  - Raum 5 (`2117`) komplett samt `dlg_say_next_obj`/`verb_set_target` (test_room05: 405 Fälle, 0 Abw.).
    Im Engine-Lauf begrüßt Figur C die Spielerin, das Dialogmenü erscheint.
  - Raum 24 (`25EB`) komplett (test_room24: 305 Fälle, 0 Abw.).
  - Raum 23 (`25A5`) komplett (test_room23: 306 Fälle, 0 Abw.).
  - Räume 20 (`2523`) und 21 (`254F`) komplett (903 bzw. 303 Fälle, 0 Abw.; Rahmen `tests/re/roomtest.py`).
  - Raum 16 (`2485`) komplett (604 Fälle, 0 Abw.), Raum 17 (`24DE`) komplett (303 Fälle, 0 Abw.),
    Raum 15 (`245B`) komplett (403 Fälle, 0 Abw.), Raum 14 (`2407`, 1507 Fälle) und Raum 29 (`26EB`, 505 Fälle)
    komplett, je 0 Abw.; Räume 27 (`26A0`, 604 Fälle) und 28 (`26D7`, 301 Fälle) komplett, je 0 Abw.
  - Raum 26 (`267B`) samt Rolltext `1284` komplett (402 Fälle, 0 Abw.); im Engine-Lauf rollt der Text
    auf der Leinwand.
  - Raum 25 (`2624`, 504 Fälle) und Raum 22 (`256B`, 503 Fälle) komplett, je 0 Abw.; beide laufen im Engine-Lauf.
  - Raum 9 (`22C1`): Aktionen/Dialog 508 Fälle, 0 Abw.; Palettenflackern im Betreten-Handler nur per Codelesen (UNVERIFIED).
  - Raum 1 (`207A`, Zwischenszene): 406 Fälle, 0 Abw.
  - Abspann `1D84:0008` (`docs/modules/outro.md`): 8 Fälle mit echten Daten, 0 Abw.; `palette_fade_out` im 1B7E-Test.
  - `xp01_main` (`1060:000A`, `docs/modules/mainloop.md`) samt `04BF/054A/05A3`, `parse_uint`, `utoa/itoa_static`,
    `dos_write_line`: Test 920 Fälle, 0 Abw.; `bifi2 --engine` startet wie das Original (Optionsmenü → Spiel).
  - Optionsmenü `1C5E` samt `1B7E:0570/059C` (`docs/modules/options.md`): 41 Fälle, 0 Abw.; Klickfolgen
    über das Ereignisskript des Prüfstands. Stapelreste nach der Abfrage nicht nachgebildet (dokumentiert).
    Tab/Esc am Original (DOSBox-X) und im Port gleich beobachtet.
  - Spielstand/Optionen `1EE6` (alle 8 Funktionen, Raum 91 = `savegame_restore`): 200 Fälle, 0 Abw.
  - Labyrinth `2746` (Zellen 40–90 außer 41/46): 401 Fälle, 0 Abw.
  - Zelle 41 (`2776`): 404 Fälle, 0 Abw.; Zelle 46 (`27A9`): 301 Fälle, 0 Abw.
  - Räume 2 (`209A`) und 3 (`20A7`): je 202 Fälle, 0 Abw.; Fahrstuhlszenen 6, 13, 39 (`2187`, `23FA`, `272B`): ANI je ~300 Fälle, 0 Abw.
  - Raum 10 (`2340`): 606 Fälle, 0 Abw.; Raum 11 (`2379`): 608 Fälle, 0 Abw.; Raum 12 (`23CD`): 505 Fälle, 0 Abw.
  - Raum 8 (`2258`, ohne Aktionen): ANI/Dialog 607 Fälle, 0 Abw.; `cursor_disable` portiert.
  - Raum 7 (`21B0`): Aktionen/ANI/Dialog 807 Fälle, 0 Abw.; Ablauf im Betreten-Handler nur per Codelesen (UNVERIFIED).
- Ergebnis:
  - In Raum 4 kommt die Spielerin durch das Tor und das Pförtnergespräch startet. Das Dialogmenü ist mit der Maus bedienbar.
  - Die Aufzugsfahrt Raum 36 → Flur 3. Stock läuft mit Türanimation.
- Befunde:
  - Ohne Eingang (`200A = −1`) bekommt die Spielfigur keine Position.
  - Die Mausbeschleunigung wirkt auf den aufgelaufenen Mickey-Rest, deshalb laufen auch langsame Bewegungen etwa 4× schneller als mit Teiler 20.
- Nutzer-Rückmeldung: Der Abbruch „far call … 1FE3:083A“ war der fehlende Gehe-Handler. Er ist jetzt portiert.

### Nächste Schritte
1. Alle Raumhandler der Raumtabelle sind portiert (Räume 0, 37, 38 ohne Handler → `main_special_state`).
2. Erledigt: `xp01_main` und Optionsmenü (`--engine`), Tastenweg am Original bestätigt.
3. Ton (PSM-Treiber/OPL): Nuked OPL3 eingebunden; MUS-Modul und 2975-Anbindung portiert (141 Fälle, 0 Abw.); Timer-Treiber-API (`10EE/11BE/166D`, IRQ-Glied `0C15`) im `VirtualPit`; MUS in `sys_init` geladen, FM-Ausgabe über Nuked OPL3/SDL3 (hörbar, `--no-sound`, `--wav`). DMA-Modul 3 (SB16): nachgebildete Hardware (`core/pchw`), Einrichten/Abschluss, Mischer, Puffer-IRQ, Direktausgabe, Einsprünge 17/18/21/22/24 und MUS-Rückruf `27C8` portiert (63 Fälle, 0 Abw.). Schritt 4: `sys_init` lädt das DMA-Modul wie das Original (nur Kartentyp 4 portiert), die Karte läuft in `Machine::advance` zur virtuellen Zeit, ihre Blöcke werden zur FM-Ausgabe gemischt (`core::PcmOut`); Räume 1–12, 36 laufen 30 s fehlerfrei mit Musik-Samples. Offen: DMA-Module 1, 2, 4 (andere Kartentypen), Abgleich der Lautstärke mit echter Hardware (UNVERIFIED). 2026-12-01: Module 1 (SB 1.x, Einzelblöcke 14h), 2 (SB16 mono) und 4 (SB 2.0/Pro) portiert – der Port arbeitet auf den Modul-3-Offsets, `tools/re/modmap.py` richtet die Listings aus, `tools/re/gen_dma_map.sh` erzeugt die Zuordnung `src/engine/psm_dma_map.h`; eigene Zweige für Zeitkonstante/Mono, DSP-Version, SB-Pro-Mixer (dma.md). `test_dma --module 1/2/4`: je 66 Fälle, 0 Abw.; `sys_init` lädt jetzt alle Module wie das Original. Nachgebildete SB16: SB-Pro-Register 04h/22h/26h/28h wirken wie in DOSBox-X auf 32h–37h/30h–31h, FM-Ausgabe mit Master × FM-Lautstärke (pchw.md). Kartentyp für einen Lauf mit `--card N` (runner.md).
8. 2026-12-01: CMake-Presets (`debug`, `release`, `clang`, `asan`), Warnungen als Fehler,
   `tests/check.sh`; Spiel und alle Räume unter ASan/UBSan ohne Befund. Spielstände zwischen
   Original (DOSBox-X) und Port in beide Richtungen ausgetauscht, Zustand bytegleich
   ([savegame.md](formats/savegame.md#austausch-original--port-beobachtet-2026-12-01)); dabei
   BIOS-Tickzähler `0040:006C` im Port nachgezogen (vorher Startwert 0).
4. Erledigt (2026-11-25): Heap-Anfang des Originals und Zustand nach `sys_init` gegen DOSBox-X
   abgeglichen ([sysinit.md](modules/sysinit.md#abgleich-nach-sys_init-dosbox-x-2026-11-25)).
   Rückpuffer wie im Original bei `3376:0000`, argv wieder bei
   `3031:1FF8`, IRQ-Vektoren und conio-Zustand vorbelegt (DMA `CS:0276` stimmt jetzt).
   DGROUP, MUS- und DMA-Modul unterscheiden sich nur noch in nicht nachgebildetem
   DOS-/Turbo-C-Zustand.
5. Erledigt (2026-11-25): Speicherverwaltung `307D` 1:1 portiert (`core::Heap`), DOS-Speicher
   48h/49h/4Ah nach DOSBox-X (`core::DosMcb`), Turbo-C-Startzustand und `_setenvp` im Runner,
   Speicherteil von `2FB8:0270` ([heap.md](modules/heap.md)). Bereich `3232h…9FFFh` nach
   `sys_init` jetzt gleich dem Original; Port-Arbeitsfläche nach `D000h` verlegt. Prüfstand:
   `307D` läuft im Emulator als Originalcode (vorher eingehängter Port-Heap), Unicorn-
   Übersetzungspuffer wird beim Zurücksetzen geleert; alle 78 Differenztests 0 Abweichungen,
   Heap-Differenztest 1753 Fälle, 0 Abw. Befund: Originalfehler `02D4` macht die Regionsliste
   zyklisch, danach hängt `051D` endlos (nur bei zerstückeltem DOS-Speicher, UNVERIFIED im Spiel).
6. XP00 (begonnen 2026-11-25, Entscheidung in CLAUDE.md): Doku [xp00.md](modules/xp00.md)
   (Ablauf, Systemstart, Intro/Menü/Jukebox, Modulvergleich, `constdiff.py`). Prüfstand:
   `tests/re/xp00diff.py` (= `xp01diff.Xp01Diff` mit Programmbeschreibung `Prog`),
   Probe `bifi_probe call00`, Klasse `engine::Xp00` (bisher nur Speicherverwaltung).
   `core::Heap` mit `HeapLayout` für XP01 `307D`/XP00 `1D4F`; Heap-Differenztest
   `--xp00`: 1511 Fälle, 0 Abw. Arenastart XP00 `196Bh` in DOSBox-X bestätigt.
   Gemeinsame Basis `engine::Program` (adressfreie Funktionen beider Programme, 765 Fälle
   gegen XP00, 0 Abw.), darin auch DOS-Hüllen (`engine::DosFiles` mit Layout je Programm),
   `rib_unpack` (`1A97` = `2E84`, bisher unzugeordnet) und Großblock-I/O. Klebecode XP00
   `1076` (Dateien, `path_make`, `xalloc`, `fatal_exit`, Tonhüllen, `version_check` `107E`,
   `cmdline_option` `0DF9`), `str_upper` `1D22:021C`, `dos_handlers_install` `1CB1:026E` (gemeinsam
   mit XP01 `2FB8:0270`, Rückgabewert der frühen Ausgänge = Flags wie im Original): 83 Fälle,
   0 Abw. PSM-Anbindung
   und MUS/DMA-Treiber, Sprites/Schrift und Zeichenfläche gemeinsam (`Program` mit
   `ProgramLayout`), gegen XP00 141/63/412/200 Fälle, 0 Abw. Eingabemodul gemeinsam: XP00 `1888`
   = XP01 `2819` ab `00C0` (befehlsgleich; DGROUP −216h/−90Ch, CS −C0h/−F0h, auch gespeicherte
   Code- und DGROUP-Adressen), `test_m2819 --xp00` 296 Fälle, 0 Abw. `cursor_style` `1076:05FE`
   (nur XP00), Systemstart `Xp00::sys_start` (`1076:0002`), Runner `--xp00` mit
   Turbo-C-Startzustand aus DOSBox-X; Speicher nach dem Start gleich dem Original (DOSBox-X-
   Abbild, Ausnahmen in xp00.md). 2026-11-26: `xp00_load_cfg` (`105C:00E4`), FGROUP XP00
   (`1076:1136/1496` eigene Fassungen: kein NULL-Eintrag, Einträge > 8; `161E` gemeinsam),
   `snd_play_sfx` (`1076:07C9`); gemeinsam mit XP01 jetzt auch P2L (`1E5C` = `147F`),
   `screen_reset`/`clip_reset_full`/Text zentriert (`1B7E:04E2…059C` = `1248:039F…0459`),
   `rect_lerp`/`span_image_blit` (`1DE4` = `1215`), `scale_block` (`27C7` = `1840`);
   programmeigene `fatal_exit`/`path_make`/`xalloc`/`pal_set`/`pal_load` sind in `Program`
   virtuell. Intro-Hilfen `1311:0002…02C1` und `1248:09CD` portiert (`engine/xp00_m1311.cpp`,
   32 Fälle, 0 Abw.). `tests/re/run_all.sh` führt die `--xp00`-Varianten mit aus. Nur von der
   nie aufgerufenen Entwicklerfunktion `1311:0E38` benutzt (nicht portiert): `1454`,
   `19D4:00D4/0142/018C`, `1248:092D`. 2026-11-26 (Fortsetzung): Modul `1311` vollständig –
   `main_menu`, `intro_sequence`, `jukebox`, `jukebox_run` (`test_xp00_m1311` 65 Fälle, 0 Abw.;
   Stapelreste nach dem Menü als Abweichung dokumentiert, xp00.md); `xp00_main` (`105C:0008`)
   mit `/?`, `/JUKEBOX`, SAVEGAME.SAV (Löschen über `DosFiles::remove` `1D03:0150`, DOS
   3Ah/41h im nachgebildeten DOS, nur Nutzerdateien); `bifi2 --xp00` = Ablauf wie `BIFI.BAT`
   (XP00, bei errorlevel 0 frischer Speicher und XP01 über `run_room_dev`). Intro bis Menü im
   Lauf gesehen. 2026-12-01: Abschaltung aus `fatal_exit` gemeinsam als
   `Program::sys_shutdown` (XP00 und XP01 befehlsgleich), Timerkern `VirtualPit::shutdown/init`
   (Test in `tests/test_core.cpp`); im Lauf „Neues Spiel“ → XP01 Raum 1 mit Eröffnungsdialog.
   `/JUKEBOX` im Original unter DOSBox-X beobachtet (2026-12-01). Kommandozeile im Port:
   `--arg`, dazu PSP-Schwanz und `__setargv` nachgebildet (byte-gleich mit DOSBox-X).
   Eingabeskript `moveto`. Jukebox-Bilder pixelgleich, errorlevel 255.
   Übergang XP00 → XP01 jetzt wie im Original ab `xp01_main` (Spieloptionen pixelgleich,
   Raum 1 bis auf Animationsphasen gleich; Beobachtung in xp00.md). Das Eingabeskript wird
   in XP01 nicht mehr von vorn abgespielt.
7. Erledigt (2026-12-01, Nutzerrückmeldung „Maus sehr schnell“): Mausbewegung wie der
   Maustreiber von DOSBox-X mit Standardwerten (1 Mickey je Fensterpixel, Empfindlichkeit 50),
   vorher 4 Mickeys je Pixel; `--mouse-scale` nur noch zusätzlicher Faktor (Standard 1).
   Belege in input.md.
9. Erledigt (2026-12-02): **Komplettdurchlauf als Regressionstest** (AUFTRAG: aufgezeichnete
   Eingaben). Eingabeskript erweitert (`click` mit Toleranz und `iN`, `zones`, `wait`, `choose`,
   `shot`, `peek` auch mit Ghidra-Adresse; runner.md), `--frame end`. `tests/playthrough/`:
   149 Schrittzeilen vom Hauptmenü bis zum Abspann (≈ 100 min Spielzeit, ≈ 20 s Rechenzeit),
   zweimal Speichern/Laden, Spur in `durchspiel.expect` (TESTING.md Abschnitt 4). Beim
   Durchspielen kein Fehler des Ports gefunden; alle Überraschungen waren Spiellogik und wurden
   am Original geprüft (Raum 27 Knopf/Tür, Pause von Slot 0). ASan-Lauf aller Differenztests
   ohne Befund.
10. 2026-12-02: `README.md` (Bauen, Originaldaten, Prüfsummen, Bedienung, bekannte
   Abweichungen). Dialogtest erneut: 1710 Fälle, 0 Abw. Durchspieltest im Original
   abgespielt (`tools/dbx/replay.py`): 284/284 Haltepunkte gleich (Raum, Inventar, Menüoptionen).
   Bildvergleich an den Haltepunkten: nur Zeitphasen verschieden (TESTING.md). Offen laut
   AUFTRAG: pixelgenauer Vergleich bei gleicher Zeit, Zustandsvergleich
   pro Tick, MSVC/macOS/Windows-Builds, CI (Frage an den Nutzer offen: kein Remote), Pakete,
   Einstellungsmenü statt PSMCFG4.
11. 2026-12-02: Einstellungsmenü **F12** (Nutzerentscheidung: Taste im Spiel; F10 ist im
   Original belegt): Soundkarte/Musik/Digitalton in `PSMCFG4.DAT` wie das Original-Setup, dazu
   Maus, Vollbild, Fenstergröße, Datenordner in `bifi2.cfg` (modules/settings.md). Mausfaktor
   jetzt im Frontend statt im Runner. Nutzerentscheidungen: AppImage ja, CI vorerst nicht.
12. 2026-12-02: AppImage (`packaging/linux/appimage.sh`, eigenes Symbol, SDL3 statisch über
   FetchContent, appimagetool nach Zustimmung des Nutzers geladen). Ergebnis 3 MB, besteht den
   Durchspieltest, Fenster unter Xvfb geprüft. Einschränkung: glibc des Baurechners (Fedora 44,
   2.43) ist Mindestversion – breiter lauffähig erst mit Bau auf älterem System (CI, vorerst nicht).
13. 2026-12-02: Windows-Cross-Build mit llvm-mingw (`cmake/toolchains/llvm-mingw.cmake`,
   `packaging/windows/zip.sh`, portables ZIP, GUI-Programm). Unter Wine: Unit-Tests und
   Durchspieltest gleich wie unter Linux, Umlaut-Pfade gehen. Windows ARM64 übersetzt (nicht
   ausgeführt). Offen: macOS (kein Rechner), echte Windows-Hardware (UNVERIFIED).
14. 2026-12-02: **Bildweiser Zustandsvergleich mit dem Original** (docs/TESTING.md Abschnitt 5):
   DOSBox-X-Patch um `LOGPOINT` erweitert (Datensätze ohne Anhalten, Scharfschalten, Speicher-
   abbilder), `tools/dbx/framelog.py` zeichnet je `game_frame` DGROUP und RNG-Zustand samt
   Mausaufrufen auf, der Port spielt nach (`BIFI_FRAMELOG`, `src/engine/framereplay.*`).
   Ergebnis über 20 784 Bilder (Optionsmenü, Raum 1, Raum 4): von 14 033 verglichenen Bildern
   eins mit Unterschied (Bild 18 857, ein `input_reset` im Original mehr, UNVERIFIED: Lage des
   Interrupts); Würfe, Sequenzstarts und Dialogereignisse gleich. Die vorher vermutete
   Animationsabweichung in Raum 4 war ein Nachspielfehler: Klicks kommen im Original auch über
   das Nachholen eingefrorener Zeitscheiben (`cursor_show`), jetzt nachgebildet (Kennung 9).
   Längere Strecken sind möglich (`--limit N`), brauchen aber ≈ 250 MB je 20 000 Bilder.
15. 2026-12-02: **Einrichtung** (docs/modules/settings.md, Bauweise vom Nutzer bestätigt):
   Einrichtungsbildschirm mit Dear ImGui (`third_party/imgui/`, MIT) beim ersten Start, mit
   `--setup` und als F12-Menü im Spiel (ersetzt das alte Menü): Datenordner mit Prüfung der
   Fassung, Grafik (Seitenverhältnis, ganzzahlig, Filter scharf/weich/scharf-weich, Scanlines,
   Bildrate 60–144 Hz oder Monitor/VSync), Ton (Karte, Musik, Digitalton jetzt in `bifi2.cfg`,
   als Überlagerung von `PSMCFG4.DAT`), Steuerung (Tastenbelegung, Gamepad). Unter Xvfb
   geprüft; Gamepad, HiDPI und Windows UNVERIFIED.
16. 2026-12-03: **Bildstrahl unabhängig vom Bildtakt**: Rücklauf-Wartestellen
   (`vga_wait_vretrace`) liefen im Port bis zur nächsten Bildgrenze, bei 60 Hz also ≈ 14 %
   langsamer als das Original. Am Original gemessen (`tools/dbx/retrace.py`): 70 Rückläufe je
   Sekunde, 460 Wartestellen im Intro. Jetzt eigener virtueller Rücklauf mit 70,086 Hz
   (`Machine::wait_vretrace`); Durchspieltest in allen Zuständen gleich, Zeiten neu.
   Bildvergleich `framelog10` danach: 14 033 von 14 033 verglichenen Bildern gleich (vorher 1
   mit Unterschied).
17. **Bildvergleich (2026-12-05):** Raum-4-Abweichung (`framelog14` Bild 27 481, Ereignis 7,
   Figur bleibt stehen) war ein Fehler des Nachspielens. Die Zeitscheibe des Originals lief vor
   der Bildlogik, der Hover-Text auf dem Heap fehlte dem Port. Jetzt werden auch
   Zeitscheibenbilder verglichen; `tools/dbx/framereplay_force.py` findet die Bilder, in denen die
   Zeitscheibe vorzuziehen ist (`BIFI_FRAMELOG_FORCE`). `framelog11` 469 → 7 Bilder mit
   Unterschied, die übrigen Aufzeichnungen 1–2 (TESTING.md Abschnitt 5). Übrig ist nur noch
   die Hover-Zeile des Dialogmenüs in langen Bildern (`058C`/`1E2E`, nur DGROUP, im nächsten
   Bild wieder gleich).
18. **Speicher- und Pixelvergleich (2026-12-05):** `tools/dbx/framereplay_mem.py` vergleicht an
   den Speicherabbildern einer Aufzeichnung Bildpuffer, VGA und den ganzen DOS-Speicher außer
   DGROUP. `framelog14`, 544 Abbilder: Bildpuffer pixelgleich, Heap gleich, VGA nur im
   Mauszeiger verschieden (Nachspielfehler: Zeigerpuffer-Wechsel `0458` kommt mit der DGROUP des
   Originals), übrige Abweichungen sind bewusst nicht nachgebildete Bereiche (TESTING.md
   Abschnitt 5).
19. **Palette und Aufzeichnung über 13 Räume (2026-12-09):** `LOGPOINT SNAP` und
   `BIFI_FRAMELOG_SNAP` schreiben die DAC-Palette mit. `framelog15` (Haltepunkte 1–60, 219 477
   Bilder, 640 Abbilder): Bildpuffer pixelgleich, Heap gleich. **Port-Fehler gefunden:**
   `video_set_mode13` lud die BIOS-Standardpalette nicht (Einträge 64–79, 192–207, 210–223
   waren 0), jetzt `core::vga_default_dac`. Danach Palette in allen 640 Abbildern gleich.
   Zustand je Bild: 36 Bilder mit Unterschieden, alle Zeitverhalten innerhalb eines Bildes
   (Dialogmenü, Geräuschfolge Raum 5), TESTING.md Abschnitt 5.
20. **Aufzeichnung über 80 % des Spiels (2026-12-09):** `framelog16` (Haltepunkte 1–177,
   599 041 Bilder, 599 Abbilder): Bildpuffer, Palette und Speicher gleich (nur bekannte
   Bereiche), 52 Bilder mit Unterschieden, alle Zeitverhalten innerhalb eines Bildes (Räume 5,
   7, 25: Abfrage von `DS:1CF6`; Dialogmenü). Neu: Tasten in der Bildaufzeichnung (Kennung 0Ah,
   damit `save`/`reload`), `framereplay_force.py --batch` und Zeitgrenze. Offen: `framelog17`
   über das ganze Spiel mit Speichern/Laden.
21. **Ganzes Durchspiel im Bildvergleich (2026-12-09):** `framelog17` (Haltepunkte 1–284 mit
   Speichern/Laden, 906 775 Bilder, 906 Abbilder): Bildpuffer, Palette und Speicher gleich
   (neu erklärt: Tastaturring, BIOS-Ticks im Spielstandpuffer, unbelegtes Stapelbyte im
   Labyrinth). 210 Bilder mit Unterschieden, alle Zeitverhalten innerhalb eines Bildes bzw.
   BIOS-Ticks beim Speichern. Bild 41 987 (und 216 731 in `framelog15`): mehrere Zeitscheiben
   in einem Bild, gelöst mit Einträgen `N:k` in `BIFI_FRAMELOG_FORCE` (2026-12-10): jetzt 209
   Bilder, alle erklärt.
22. **Durchspiel bis zum Spielende (2026-12-10):** `framelog18` mit Abspann (931 044 Bilder,
   931 Abbilder): Bildpuffer, Palette und Speicher gleich, im Abspann kein Unterschied. 192
   Bilder mit Unterschieden, alle wie in `framelog17` erklärt, außer Bild 154 788 (`DS:0396`
   nach einem langen Raumwechsel, UNVERIFIED, TESTING.md Abschnitt 5).
23. **Veröffentlichung (2026-12-12):** README als Anleitung für Spieler und Entwickler
   (Download, Installation, Einrichtung, Steuerung, Fehlerbehebung, Projektaufbau). Release
   **v0.1.0** auf GitHub (AppImage x86_64, Windows-ZIP x86_64/ARM64, ohne Originaldaten;
   AppImage-Durchspieltest bestanden). Repository öffentlich, Autor-Adresse in der Historie
   auf die GitHub-noreply-Adresse umgeschrieben (Commit-Hashes vor diesem Datum geändert).
   Offen: Erlaubnis der Rechteinhaber zur Weitergabe der Spieldaten (Anschreiben-Entwurf
   lokal), Windows auf echter Hardware, macOS, CI.
24. **Hauptmenü (2026-12-29, Entwurf vom Nutzer bestätigt):** eigenes Hauptmenü im Look des Spiels
   (selbst gezeichnet) statt der ImGui-Einrichtung, F12 im Spiel sieht gleich aus, eigene
   Ordnerliste, alles mit Maus, Tastatur und Gamepad. Nach dem Spiel zurück ins Menü; mit Optionen
   weiter Direktstart. Bild: „Gleichmäßige Pixel“ als Standard, „Geglättet“ und Röhreneffekt neu
   (modules/settings.md). Neuer Test `bifi_menu_test`. Spiellogik unverändert.
25. **Release v0.2.0 (2026-12-29):** Hauptmenü und bessere Darstellung, Pakete wie bei v0.1.0.
