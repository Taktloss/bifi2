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
  an anderer Stelle funktionieren) – klären, von wo die Routine aufgerufen wird.
