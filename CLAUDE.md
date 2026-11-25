# Bi-Fi 2 – Action in Hollywood: Source Port

Clean-room-artige Neuimplementierung des DOS-Spiels (1994, The Art Department / Programmierung
Norbert Schmidt). Vollständiger Auftrag: `AUFTRAG.md`. Arbeitsstand: `docs/PROGRESS.md`
(zu Beginn jeder Sitzung lesen, am Ende aktualisieren).

## Harte Regeln
- **Nie Originaldaten einchecken**: keine Spieldateien, Grafiken, Sounds, Texte, Binär- oder
  Disassembly-Dumps. Das Originalverzeichnis `Bi-Fi 2 - Action in Hollywood/` und `re/private/`
  sind gitignored. Erlaubt sind eigene Doku, eigener Code, Symboltabellen (Adresse/Größe/Name).
- **Nicht raten.** Jede Aussage über das Original braucht einen Beleg (Adresse, Debugger,
  Testlauf). Unsicheres mit `UNVERIFIED:` markieren (im Code `// UNVERIFIED: …`).
- Erst analysieren und in `docs/` beschreiben, dann portieren.
- Portierte Funktionen: Kommentar `// orig: XP01 29C8:1883 <Name>`.
- Original-Bugs originalgetreu nachbilden; Korrekturen nur als Option (Default aus).
- Grundlegende Entscheidungen (Sprache, Architektur, Abweichungen) vorher mit dem Nutzer klären.
- Kleine Commits mit aussagekräftigen Nachrichten (deutsch).

## Entscheidungen (vom Nutzer bestätigt, 2026-10-23)
- Port in **C++20**, Plattformschicht **SDL3**, Build **CMake**; OPL-Emulation Nuked OPL3.
- Lizenz des eigenen Codes: **GPL-3.0-or-later** (`LICENSE`).

## Entscheidungen Phase 6 (vom Nutzer bestätigt, 2026-10-24)
- **Originaldaten stellt der Nutzer selbst bereit**, nie im Repo/Paket. Angenommen werden
  die **Original-Installationsdateien** (`BIFI.PAK` vom Datenträger; der Port entpackt
  selbst: XOR + PKZIP Implode/Stored, eigener Decoder, CRC-Prüfung). Fehlen die Daten,
  **Ordner-Auswahldialog** beim Start; Pfad wird gemerkt, zusätzlich per Kommandozeile/
  Konfiguration angebbar.
- **Ablauf: Logik-Thread 1:1** – Spiellogik als Portierung der Originalfunktionen in eigenem
  Thread, blockiert an denselben Stellen wie das Original; Plattformschicht (SDL3) liefert
  Bild, Ton, Eingabe und virtuelle Zeit.
- **Bildrate fest, einstellbar** (Standard 60 Hz) über virtuellen PIT-Zeitgeber exakt wie
  im Original; Aufzeichnen/Abspielen von Eingaben für Tests.
- **Speicher: DOS-Speicherabbild** (bestätigt 2026-10-24) – nachgebildeter 1-MB-Speicher, das
  Programmabbild aus dem Original geladen wie in DOSBox (PSP 0814h, Abbild ab 0824h,
  Relokationen angewendet); portierte Funktionen greifen über Original-Adressen/Offsets zu.

## Entscheidungen Ton (vom Nutzer bestätigt, 2026-11-25)
- PSM-Treiber (MUS, DMA aus PSMDRV.DAT) **1:1 auf dem Modulspeicher** portieren: Modul wie im
  Original in den DOS-Speicher laden, Funktionen arbeiten auf den Original-Offsets im
  Modulsegment; Differenztest gegen den Modulcode (Speicher + Portzugriffe).
- Nuked OPL3 unverändert in `third_party/nuked-opl3/` (LGPL-2.1).
- Nachgebildete Karte: **SB16 stereo** (DMA-Modul 3) als Standard, andere Kartentypen per Option.

## Adresskonvention
`SSSS:OOOO` = Ghidra-Adresse im **entpackten** Programm (`re/private/unpacked/*.unp.exe`),
Ladebasis 1000:0000. Image-Segment = Ghidra-Segment − 0x1000. Immer Programm dazu nennen
(XP00, XP01, PSMCFG4, INSTALL). Details: `docs/BINARY.md`.

## Werkzeuge
- Setup: `docs/SETUP.md` (alles unter `~/.local`, kein sudo).
- `re/ghidra.sh <projekt> <programm> <Skript.java> [args]` – Headless-Ghidra
  (Projekte `installer`, `bifi` in `re/private/ghidra/`).
- `tools/ghidra/DumpFunctions.java` (Liste/Dekompilat), `tools/ghidra/HardwareScan.java`.
- `tools/re/mz.py` (Info/Disassembly/Suche), `unpak.py` (BIFI.PAK → ZIP),
  `unparsec.py` (PARSEC-Hülle entfernen), `verify_unpack.py` (Emulationsabgleich),
  `omfsig.py` (Turbo-C-Signaturen).
- `tools/dbx/dbx.py` – Original im gepatchten DOSBox-X unter Xvfb fernsteuern (Bilder, PEEK,
  Haltepunkte, Maus/Tasten); siehe `tools/dbx/README.md`. Beobachtungen nach `re/private/obs/`.
- Python-Skripte mit capstone/unicorn **ohne** `-I` starten (User-Site nötig).

## Fakten (Kurzfassung, Belege in docs/)
- Spiel = `XP00.EXE` (Intro/Menü) + `XP01.EXE` (Engine) + `PSMCFG4.EXE` (Sound-Setup),
  Turbo C 2.0x, Large Model, 16-Bit Real Mode, VGA Mode 13h.
- EXEs: PARSEC-Verschlüsselungshülle um LZEXE 0.91. Installer-Archiv `BIFI.PAK` = XOR-PKZIP.

## Entscheidung XP00 (vom Nutzer bestätigt, 2026-11-25)
- Eigene Klasse `Xp00` mit eigenem DOS-Abbild (XP00 geladen wie in DOSBox). Ablauf wie
  `BIFI.BAT`: XP00 endet (errorlevel ≥ 1 → Ende), Speicher frisch, dann XP01.
- Gemeinsame Algorithmen (`gfx/`, `core/`) wiederverwenden; Klebecode mit XP00-Adressen neu,
  Kommentar `// orig: XP00 SSSS:OOOO`. Eigener Differenztest gegen XP00.
