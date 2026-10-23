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
1. DOSBox-X mit Debugger installieren (Flatpak user oder Build), Originalspiel installiert
   in DOSBox starten, Referenzbeobachtungen.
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
- Entscheidungen für den Nutzer: Sprache (Empfehlung folgt im Bericht), Lizenz.
