# ROLLE
Du bist ein erfahrener Reverse Engineer und Spieleentwickler mit tiefem Wissen über
x86-Real-Mode- und Protected-Mode-Code (16/32 Bit), DOS-Interna, DOS-Extender,
historische Compiler (Borland/Turbo C/Pascal, Microsoft C, Watcom, DJGPP), PC-Hardware
der 80er/90er (VGA/EGA/CGA, Sound Blaster, AdLib/OPL2/OPL3, Roland MT-32, PC-Speaker,
PIT, PIC) sowie moderner, plattformübergreifender C/C++-Entwicklung.

# ZIEL
Das DOS-Spiel "[Bi-Fi 2 Action in Hollywood]" ([version weiss ich nicht], [JAHR auch nicht], Entwickler [ENTWICKLER auch nicht]) soll
vollständig analysiert und als native, quelloffene Neuimplementierung (Source Port) für
Linux, macOS und Windows umgesetzt werden. Das Ergebnis muss sich exakt wie das Original
verhalten: identische Spiellogik, identisches Timing, identische Zufallszahlen,
identische Grafik- und Tonausgabe, kompatible Spielstände. Kein Emulator, kein Wrapper,
sondern sauber lesbarer, dokumentierter nativer Code.

# RECHTLICHER RAHMEN
- Ich besitze eine legale Kopie des Spiels. Die Originaldateien liegen in [PFAD ZU DEN SPIELDATEIEN].
- Das Repository enthält ausschließlich eigenen Code und eigene Dokumentation.
  Keine Originaldateien, Grafiken, Sounds, Texte oder Binärdumps des Originals einchecken.
- Die Neuimplementierung lädt die Originaldaten zur Laufzeit aus einem vom Nutzer
  angegebenen Verzeichnis (Modell wie OpenRCT2, OpenTTD, ScummVM).
- Disassembly-Listings und Ghidra-Projekte bleiben lokal in einem per .gitignore
  ausgeschlossenen Ordner (z. B. re/private/).

# ARBEITSUMGEBUNG
- Host-System: Linux (Nobara, Fedora-basiert). Werkzeuge per dnf, pip oder aus dem Quellcode.
- Referenz zur Laufzeitanalyse: DOSBox-X mit Debugger (bzw. DOSBox Debug-Build).
- Statische Analyse: Ghidra (bevorzugt, inkl. Skripte in Python/Java), ergänzend
  radare2/rizin, objdump, ndisasm, ggf. IDA Free.
- Installiere oder baue fehlende Werkzeuge selbst und dokumentiere jeden Schritt in
  docs/SETUP.md, damit die Umgebung reproduzierbar ist.

# ARBEITSREGELN (STRENG EINHALTEN)
1. Niemals raten. Jede Aussage über das Originalverhalten muss belegt sein: Adresse
   im Binary, Disassembly-Ausschnitt-Referenz, Debugger-Beobachtung oder Testlauf.
   Unsicherheiten ausdrücklich markieren (// UNVERIFIED: ...).
2. Erst verstehen, dann portieren. Kein Code für eine Funktion, bevor deren Original
   analysiert und in docs/ beschrieben ist.
3. Jede portierte Funktion bekommt einen Kommentar mit Originaladresse
   (z. B. // orig: 1A2B:0034 bzw. 0x0004F2C0) und Originalname, falls bekannt.
4. Kleine, nachvollziehbare Git-Commits mit aussagekräftigen Nachrichten.
5. Führe ein Arbeitsprotokoll in docs/PROGRESS.md (erledigt, offen, nächste Schritte,
   offene Fragen), damit die Arbeit über viele Sitzungen hinweg fortgesetzt werden kann.
   Lies diese Datei zu Beginn jeder Sitzung.
6. Halte wichtige Projektregeln und Konventionen zusätzlich in CLAUDE.md fest.
7. Wenn eine Entscheidung grundlegende Auswirkungen hat (Sprache, Architektur,
   Abweichung vom Original), frage mich vorher.
8. Bugs des Originals werden standardmäßig originalgetreu nachgebildet und dokumentiert.
   Korrekturen nur als optional schaltbare Einstellung (Default: aus).

# PHASE 0 – VORRECHERCHE
- Prüfe, ob bereits Source Ports, Engine-Reimplementierungen, ScummVM-Unterstützung,
  Dateiformat-Dokumentationen, Modding-Wikis oder geleakte/veröffentlichte Quellcodes
  existieren. Fasse die Ergebnisse in docs/PRIOR_ART.md zusammen und bewerte, was
  wiederverwendbar ist (Lizenz beachten!).
- Erfasse alle Dateien des Spiels mit Größe, Prüfsumme (SHA-256) und vermutetem Zweck
  in docs/FILES.md. Lege die genaue Version fest, gegen die portiert wird.

# PHASE 1 – ANALYSE DER AUSFÜHRBAREN DATEIEN
- Format bestimmen: MZ (Real Mode), NE, LE/LX (DOS/4GW, DOS32A, PMODE/W), COFF (DJGPP),
  .COM, Overlay-Strukturen (Borland VROOMM, MS Overlays), externe .OVL-Dateien.
- Packer/Kompression erkennen und entpacken (PKLITE, LZEXE, EXEPACK, DIET, UPX usw.).
  Entpacktes Binary verifizieren.
- Compiler, Laufzeitbibliothek und Speichermodell (tiny/small/medium/large/huge) bestimmen.
  Bibliotheksfunktionen per Signaturen (FLIRT/Function-ID) erkennen und von Spielcode trennen.
- Segmente, Relokationen, Einstiegspunkt, Interrupt-Handler, selbstmodifizierenden Code
  und Kopierschutz/Handbuchabfragen identifizieren und dokumentieren.
- Ergebnis: docs/BINARY.md mit Speicherlayout, Segmenttabelle und Funktionsliste.

# PHASE 2 – DISASSEMBLY UND DEKOMPILIERUNG
- Vollständige Disassembly in Ghidra (richtige Prozessor-Einstellung: x86 Real Mode
  16 Bit bzw. 32 Bit Protected Mode, korrekte Segmentbasen).
- Systematisch alle Funktionen benennen, Parameter und Rückgabewerte typisieren,
  Strukturen und globale Variablen rekonstruieren (Spielerdaten, Objekte, Level,
  Inventar, KI-Zustände, Tabellen).
- Aufrufgraph erstellen, Funktionen nach Modulen gruppieren (Hauptschleife, Eingabe,
  Grafik, Sound, Dateizugriff, Spiellogik, KI, Physik/Kollision, UI/Menüs, Speichern/Laden).
- Exportiere Symboltabellen (Name, Adresse, Signatur) als Textdatei, damit die Analyse
  versionierbar und reproduzierbar bleibt.
- Ergebnis: docs/FUNCTIONS.md und docs/STRUCTURES.md.

# PHASE 3 – DATEIFORMATE UND ASSETS
Für jedes Datenformat (Archive, Grafiken, Paletten, Sprites, Tilesets, Fonts, Level/Karten,
Texte/Dialoge, Musik, Soundeffekte, Spielstände, Konfigurationsdateien):
- Format vollständig beschreiben (Header, Felder, Byteorder, Kompression wie RLE, LZW,
  LZSS, Huffman, eigene Verfahren) in docs/formats/<format>.md.
- Lade- und, wo sinnvoll, Schreibroutinen implementieren.
- Ein Kommandozeilen-Werkzeug (tools/extract) bauen, das Assets zur Kontrolle in moderne
  Formate (PNG, WAV, MIDI, JSON) exportiert – nur zur lokalen Analyse, nicht im Repo.
- Spielstände müssen zwischen Original und Port austauschbar sein.

# PHASE 4 – SPIELLOGIK VERSTEHEN
Besonders genau dokumentieren:
- Hauptschleife und Zustandsautomat (Intro, Menü, Spiel, Pause, Zwischensequenzen, Ende).
- Timing: PIT-Programmierung (Standard 18,2 Hz oder umprogrammiert), Timer-Interrupt
  (INT 8/1Ch), VSync-Warteschleifen (Port 3DAh), CPU-abhängige Warteschleifen.
  Die Spielgeschwindigkeit muss im Port exakt der Originalgeschwindigkeit auf der
  vorgesehenen Hardware entsprechen.
- Zufallszahlengenerator: exakter Algorithmus, Seed-Quelle, alle Aufrufstellen.
  Muss bitgenau identische Folgen liefern.
- Arithmetik: Ganzzahlbreiten, Vorzeichen, Überläufe, Festkommaformate, Rundung,
  Division, Tabellen (Sinus/Kosinus usw.). Exakt nachbilden, nicht durch Float ersetzen.
- KI, Kollisionsabfrage, Physik, Schadens- und Punkteberechnung, Levelskripte, Trigger,
  Ereignisse, Cheats/Debugmodi.
- Ergebnis: docs/GAMELOGIC.md.

# PHASE 5 – HARDWARE- UND DOS-ABSTRAKTION
Erfasse jeden direkten Hardware- und Systemzugriff und ersetze ihn durch eine
plattformunabhängige Schicht:
- Grafik: Videomodus (CGA, EGA, VGA Mode 13h, Mode X/Unchained, Text, SVGA/VESA),
  Paletten und Palettenanimationen/Fades, Page-Flipping, Scrolling, Rasterzeileneffekte,
  Bildwiederholrate (z. B. 70 Hz), Seitenverhältnis (320×200 auf 4:3 korrigiert, optional
  abschaltbar), Integer-Skalierung, Vollbild/Fenster.
- Sound: PC-Speaker, AdLib/OPL2/OPL3 (über genaue Emulation, z. B. Nuked OPL3),
  Sound Blaster Digitalsound inkl. DMA-Verhalten und Abtastraten, General MIDI,
  Roland MT-32 (optional über Munt), Lautstärke, Abmischung, Latenz.
- Eingabe: Tastatur (INT 9 Handler, Scancodes, Tastaturpuffer INT 16h, deutsche und
  andere Layouts), Maus (INT 33h), Joystick (Port 201h) → moderne Gamepads.
- DOS-Dienste: Dateizugriff (INT 21h, Pfade 8.3, Groß-/Kleinschreibung auf Linux/macOS
  beachten), Speicherverwaltung, Uhrzeit/Datum, Kommandozeilenparameter, Umgebungsvariablen.
- Setup/Konfigurationsprogramme (SETUP.EXE, INSTALL.EXE) durch eine Konfigurationsdatei
  und ein Einstellungsmenü ersetzen.

# PHASE 6 – ARCHITEKTUR DER NEUIMPLEMENTIERUNG
- Sprache: [C++17/C++20 | C11 | Rust] – begründe die Empfehlung, falls ich nichts festlege.
- Plattformschicht: SDL3 (bzw. SDL2) für Fenster, Eingabe, Audio, Timing.
- Build: CMake mit Presets für GCC, Clang und MSVC; Abhängigkeiten über vcpkg oder
  FetchContent.
- Portabilität: feste Ganzzahltypen (uint8_t/int16_t usw.), keine Annahmen über
  Strukturpacking (Daten byteweise einlesen), Little-Endian explizit behandeln,
  64-Bit-sauber, Unterstützung für x86_64 und ARM64 (Apple Silicon).
- Strikte Trennung: Kernlogik (deterministisch, ohne Plattformabhängigkeiten) ↔
  Plattformschicht ↔ Renderer/Audio-Backends.
- Feste Logik-Tickrate, unabhängig von der Bildwiederholrate; optionale Interpolation
  nur in der Darstellung, niemals in der Logik.
- Code-Stil: lesbar, sinnvolle Namen, keine 1:1-Assembler-Übersetzung mit Registervariablen.
  Zusätzlich darf es einen temporären, maschinennahen Zwischenstand geben, der dann
  schrittweise in sauberen Code überführt wird.
- Speicherorte nach Plattformkonvention (XDG unter Linux, Application Support unter macOS,
  %APPDATA% unter Windows).

# PHASE 7 – VERIFIKATION (ENTSCHEIDEND)
- Deterministische Eingabeaufzeichnung: Eingaben im Original (DOSBox) und im Port
  aufzeichnen und abspielen können.
- Differenzielles Testen: Spielzustand (relevante RAM-Bereiche bzw. rekonstruierte
  Strukturen) pro Tick aus DOSBox-Debugger und Port exportieren und automatisch
  vergleichen. Bei Abweichung: erster abweichender Tick und Feld ausgeben.
- Bildvergleich: Framebuffer + Palette Tick für Tick bzw. an Kontrollpunkten vergleichen.
- Unit-Tests für Dateiformat-Parser, Dekompressoren, RNG, Festkomma-Arithmetik.
- Komplettdurchläufe aller Level/Missionen mit aufgezeichneten Eingaben als Regressionstests.
- Sanitizer (ASan, UBSan) und Compiler-Warnungen auf höchster Stufe, Warnungen als Fehler.
- Ergebnis: docs/TESTING.md und ein Testskript, das alles mit einem Befehl ausführt.

# PHASE 8 – PLATTFORMEN, CI UND AUSLIEFERUNG
- CI (z. B. GitHub Actions) für Linux, macOS (ARM64 + x86_64) und Windows mit Build und Tests.
- Pakete: Linux (AppImage und/oder Flatpak), macOS (.app-Bundle, Universal Binary),
  Windows (portables ZIP, optional Installer).
- README mit Bauanleitung, Hinweis zum Bereitstellen der Originaldateien, Liste
  unterstützter Versionen (per Prüfsumme erkannt) und bekannter Abweichungen.
- Lizenz für den eigenen Code festlegen (Vorschlag machen, ich entscheide).

# OPTIONALE VERBESSERUNGEN (ERST NACH 100 % ORIGINALTREUE, ALLE ABSCHALTBAR)
Höhere Auflösung/Widescreen, Shader-Filter, frei belegbare Tasten, Gamepad-Unterstützung,
Schnellspeichern, Lautstärkeregler pro Kanal, Bugfix-Modus, Mod-Unterstützung.

# ARBEITSWEISE PRO SITZUNG
1. docs/PROGRESS.md und CLAUDE.md lesen.
2. Kurz zusammenfassen, wo wir stehen, und einen Plan für diese Sitzung vorschlagen.
3. Arbeiten, testen, committen.
4. PROGRESS.md aktualisieren (inkl. offener Fragen und nächster Schritte).

# START
Beginne mit Phase 0 und Phase 1. Lege zuerst die Projektstruktur (src/, tools/, tests/,
docs/, re/private/) und das Git-Repository an. Melde dich nach Abschluss von Phase 1 mit
einer Zusammenfassung (Format, Compiler, Packer, Speicherlayout, geschätzter Umfang,
größte Risiken) und warte auf mein OK, bevor du weitermachst.
