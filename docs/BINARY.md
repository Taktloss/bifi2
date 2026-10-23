# Analyse der ausführbaren Dateien (Phase 1)

## Adresskonvention
Alle Adressen `SSSS:OOOO` in diesem Projekt sind **Ghidra-Adressen der entpackten Programme**
(`re/private/unpacked/*.unp.exe`, Ghidra-MZ-Loader, Ladebasis `1000:0000`).
Image-relatives Segment = Ghidra-Segment − `0x1000`
(z. B. Ghidra `29C8:1883` = Image `19C8:1883` = Dateioffset Header + 0x19C80 + 0x1883).
Zur Laufzeit in DOSBox: Segment = Ghidra-Segment − 0x1000 + PSP + 0x10.

## Übersicht

| Programm | Format | Schutz/Packer | Compiler / RTL | Modell | Entpackt | Funktionen (Ghidra auto) |
|---|---|---|---|---|---|---|
| INSTALL.EXE | MZ, Real Mode | PKLITE (Kennung im Header durch „The Art Department GmbH Installationsprogramm (C) 94“ ersetzt) | Borland Pascal 7 („Portions Copyright (c) 1983,92 Borland“) | – | 47152 B | 258 |
| XP00.EXE | MZ, Real Mode | PARSEC-Hülle + LZEXE 0.91 | Turbo C 2.0x, Startup „modified 1989 by Palladix“ | **Large** | 64960 B | 254 |
| XP01.EXE | MZ, Real Mode | PARSEC-Hülle + LZEXE 0.91 | wie XP00 | **Large** | 177024 B | 708 |
| PSMCFG4.EXE | MZ, Real Mode | PARSEC-Hülle + LZEXE 0.91 | wie XP00 | Large | 17536 B | 79 |

Keine NE/LE/LX-Formate, kein DOS-Extender, keine Overlays (0 Bytes hinter dem Image der
entpackten Programme), keine .OVL-Dateien. Zielhardware laut Programmprüfungen:
80286, DOS ≥ 3.30, VGA (Strings „…benötigt eine 80286-CPU“, „DOS 3.30“, „VGA-Karte“).

**Achtung – nachgeladener Code:** `RESOURCE/PSMDRV.DAT` enthält sehr wahrscheinlich die
Soundtreiber des PSM-Systems (Name, „RIB“-Container mit 6 Einträgen). UNVERIFIED – wird in
Phase 3 untersucht; Treibercode muss ebenfalls disassembliert werden.

## Schutzhülle „PARSEC“ (XP00, XP01, PSMCFG4)

Belege: `tools/re/unparsec.py` (dokumentiert den Algorithmus im Kopfkommentar),
Disassembly des Stubs (XP00: Einsprung Datei-Image `07E6:01D0`).

Erkennungsmerkmale: MZ-Header 0x20 Bytes, **0 Relokationen**, `"PRSC"` bei Offset 0x1C,
Einsprung `IP=01D0` im letzten Segment, 109 Byte Anhang
„A PARSEC Production / This is the end of the file! / Das ist das Ende der Datei! / C'est le fin du fichier!“.

1. **Schicht 1** (Stub +01D0): entschlüsselt Stub[000C..01CE) wortweise:
   `klar = geheim ^ bp ^ word(stub[bx]); bp += klar`, `bx` läuft byteweise über den Stub-Code
   01D0–0218 (der Code ist der Schlüssel → Breakpoints/Patches zerstören die Entschlüsselung),
   Neustart alle 73 Wörter. Prüfwort am Ende `'NS'` (534E), sonst `INT 21h/4CFFh`.
2. **Schicht 2** (Stub +0187): entschlüsselt 5 Wörter (`bx = 1234h`, `klar = geheim ^ bx;
   bx = rcr(bx + klar)`) = Einsprung CS:IP und SS:SP des eingepackten Programms; Prüfwort `'NS'`.
   Dazwischen liegt eine Prüfung, ob der Stack im Stub-Bereich liegt (Anti-Debug), beide Pfade
   enden im selben Sprung.
3. Klartext im Stub: „Dies ist ein Spiel von Parsec. Sie können jetzt aufhören zu Debuggen.
   Der Autor: N. Schmidt“ (dt./engl.).

Das eingepackte Programm ist eine **unveränderte LZEXE-0.91-Datei** ohne eigenen MZ-Header
(Dekompressor mit „*FAB*“-Fehlertext, Headerblock IP/CS/SP/SS/Größen intakt). `unparsec.py`
rekonstruiert den Header (`"LZ91"`), danach entpackt `deark -m lzexe`.

| Programm | PARSEC→LZEXE-Einsprung | LZEXE-Header (IP CS SP SS cpara inc dlen) |
|---|---|---|
| XP00 | 07A9:000E, SS:SP 0F97:0080 | 0000 0000 0200 0F26 07A9 07B1 03C8 |
| XP01 | 13A4:000E, SS:SP 2922:0080 | 0000 0000 0200 280E 13A4 149D 0E05 |
| PSMCFG4 | 0269:000E, SS:SP 043E:0080 | 0000 0000 0200 03E5 0269 01AE 026D |

### Verifikation des Entpackens
`tools/re/verify_unpack.py` lädt das **Original** wie DOS (PSP 0FF0, Image 1000), führt dessen
eigene Stubs (PARSEC + LZEXE bzw. PKLITE) in der CPU-Emulation Unicorn aus, bis der Sprung zum
Original-Einsprung erfolgt, und vergleicht den Speicher mit dem entpackten, relozierten EXE.

| Programm | verglichene Bytes | Abweichungen | Einsprung / Stack |
|---|---:|---:|---|
| XP00 | 62592 | 0 | 0000:0000 / 0F26:0200 ✔ |
| XP01 | 164576 | 0 | 0000:0000 / 280E:0200 ✔ |
| PSMCFG4 | 16464 | 0 | 0000:0000 / 03E5:0200 ✔ |
| INSTALL | 43072 | 0 | 0000:051A / 0D0B:4000 ✔ |

SHA-256 der entpackten Dateien (zur Wiedererkennung, Dateien bleiben lokal):
- xp00.unp.exe `f48a3f179bd8d2c272056d9a7a67e1c09510f7414059564de37823a07c83eb2c`
- xp01.unp.exe `d94e75a50222f219fcc3fa13575ec390cf068af5e49930f1cf012b2ef012c1b3`
- psmcfg4.unp.exe `4ad2766cf3d9e350a3132e59defb3ae08d90efc28a39be29a2dc7caf4750fce2`
- install.unp.exe `df92280b375829b0677d1b4db98632c9e0496ccd95776d2a7be71e9865969921`

## Compiler, Laufzeitbibliothek, Speichermodell

- Startup bei `1000:0000`: `mov dx,DGROUP; mov cs:[…],dx; mov ah,30h; int 21h; mov bp,[2];
  mov bx,[2Ch]; mov ds,dx; …` = Turbo-C-`c0.asm`-Muster; String „Turbo-C - (c) 1988 Borland
  Intl. modified 1989 by Palladix“. Kein Standard-`C0x.OBJ` aus TC 2.01 passt byteweise
  → modifizierter Startup.
- Signaturabgleich (`tools/re/omfsig.py`, Fixups als Wildcards) gegen alle TC-2.01-Bibliotheken:
  nur **CL.LIB** (Large) liefert Treffer (CS/CC/CH: 0, CM: 2 Teiltreffer). Zusammen mit den
  durchgängig fernen Aufrufen und `les`/`lds`-Zeigerzugriffen → **Large Model**.
- Erkannte RTL-Funktionen (Ergebnisse in `re/symbols/*.libsig.txt`):
  - XP01: `LUMOD@`, `LXLSH@`, `LXRSH@`, `LXURSH@` (32-Bit-Hilfsroutinen), `__setargv`/`__wildargv`,
    `__setenvp`, `CVTFAK`, `__crtinit`, `_exit`, `_atexit`, `__LONGTOA`/`_itoa`/`_ultoa`/`_ltoa`,
    `_memcpy`; `__VPRINTER` nur per 8-Byte-Präfix (abweichende Version) → UNVERIFIED.
  - XP00: `LXLSH@`, `LXURSH@`, `__setargv`, `__setenvp`, `__crtinit`, `_exit`, `_atexit`.
  - PSMCFG4: zusätzlich `__VideoInt`, `__c0crtinit`, `_getenv`.
- **Folgerung:** Fast die gesamte Funktionalität (Datei-I/O, Strings, Speicherverwaltung,
  Grafik, Sound, Eingabe) ist **eigener Code** (Bibliothek von N. Schmidt/„Palladix“, PSM-System).
  Standardfunktionen wie `fopen`, `strlen`, `strcpy`, `malloc`, `int86`, `rand` sind nicht gelinkt
  (Präfixsuche ohne Treffer). Für die Portierung ist das gut: wenig RTL-Semantik nachzubilden.
  Die nicht exakt passenden Treffer deuten auf eine andere TC-Version (2.0 statt 2.01) oder
  eine angepasste RTL hin – offen.
- DGROUP (Image-Segment): XP00 `0DD7`, XP01 `250A`, PSMCFG4 `0289`
  (Ghidra: `1DD7`, `350A`, `1289`). Stack: `SS:SP` = `0F26:0200` (XP00), `280E:0200` (XP01).

## Speicherlayout XP01 (entpackt)

| Bereich (Image) | Ghidra | Inhalt |
|---|---|---|
| 0000:0000–0000:05FF | 1000 | Startup (C0, modifiziert), RTL-Hilfsroutinen |
| 0060–2509 (≈ 152 KB) | 1060–3509 | Codesegmente (Ghidra: 95 Blöcke, Liste `re/symbols/xp01.segments.txt`) |
| 210A–2130 | 310A–3130 | RTL-Module exit/atexit/ltoa/memcpy/vprinter |
| 250A ff. | 350A | DGROUP (initialisierte Daten + BSS), Stack bei 280E:0200 |

Die Ghidra-Blockgrenzen stammen aus Relokationszielen und sind **nicht** zuverlässig mit
Modulgrenzen identisch; Ghidra hat außerdem einige „Funktionen“ in DGROUP (`350A:…`) angelegt
– Datenfehlinterpretation oder Code im Datensegment: UNVERIFIED.

Grobe Modulzuordnung (aus Hardwarezugriffen, Phase 2 verfeinert):

| Ghidra-Segment | Belegte Rolle |
|---|---|
| 1000 | Startup; sichert/restauriert INT 0/4/5/6 (`1000:0135`, `1000:0178`) |
| 10D7 | VGA-Palette: `out 3C8h` + `rep outsb 3C9h` (`10D7:0008`); `INT 10h AX=1200/1201 BL=36h` (Bildschirm aus/an, `10D7:02AB/02BB`) |
| 1DE4, 2B72 | VSync-Warten auf Port 3DAh Bit 3 (`1DE4:0008`, `2B72:0130`) |
| 2B72 | Videomodus: `INT 10h AH=0Fh` (alten Modus merken), `AX=0013h` (**Mode 13h**, 320×200×256) (`2B72:020E`) |
| 29C8 | Timer-/Soundkern (PSM): INT-8-Hook, PIT-Programmierung, PC-Speaker (s. u.) |
| 2FB8 | Hooks für INT 1Bh (Ctrl-Break), 23h (Ctrl-C), 24h (kritischer Fehler) (`2FB8:0270`) |
| 3035 | Ausgabe auf **Hercules/MDA-Zweitmonitor** (Ports 3BFh, 3B8h, 3B4h; `3035:0004`, `3035:0055`) – vermutlich Debugausgabe. UNVERIFIED |

## Interrupts und Hardwarezugriffe (XP01; XP00 entsprechend)

Gesamtliste: `re/private/xp01_hw.txt` (lokal, erzeugt mit `tools/ghidra/HardwareScan.java`).

| Zugriff | Stelle(n) | Bemerkung |
|---|---|---|
| INT 21h | 52 Aufrufe | AH=1A/2F (DTA), 30, 33/01, 34, 3C–3F, 40, 42, 48/49/4A (Speicher), 4C; Vektoren 25h/35h |
| INT 8 (Timer) | `29C8:1883` setzt Handler `29C8:02AC`; `29C8:18FB` restauriert | eigener Timer-Handler |
| PIT Kanal 0 | `29C8:15CC`, `29C8:166D` (Modus 34h, variabler Teiler, Minimum ≥ 64h über mehrere Clients), `29C8:1965` (Zähler lesen, Latch) | Spieltakt/Sound-Takt multiplexed – genaue Raten: Phase 4 |
| PIT zurück | `29C8:18FB`: Teiler 0 (= 65536, 18,2 Hz); Kanal 2 auf 1Eh, Speaker aus (`in/out 61h`) | |
| CPU-Kalibrierung | `29C8:1883`: Zählschleife über einen BIOS-Tick (`0040:006C`) → `cs:[019F..01A1]` | **CPU-abhängige Komponente** – Verwendung in Phase 4 klären |
| INT 10h | Mode 13h, Modus lesen, AX=1200/1201, AH=1Bh (Funktionalität/Status, `2B72:02AC`) | |
| INT 33h | 7 Aufrufe | Maus |
| INT 1Ah | `1000:00EA` | BIOS-Zeit (Startup; ggf. Zufalls-Seed – Phase 4) |
| Ports 3C8/3C9, 3DA | s. o. | Palette, VSync |
| Ports 3B4/3B8/3BF | `3035:…` | Hercules |
| Tastatur | **kein INT-9-Hook und kein INT 16h in XP01** gefunden | Abfrage vermutlich über DOS oder BIOS-Datenbereich, oder in PSMDRV-Code – offen |
| XMS | String „XMS-Fehler“ vorhanden, aber kein `INT 2Fh` im disassemblierten Code | offen |

PSMCFG4 nutzt zusätzlich `INT 16h` (Tastatur im Setup).

## Kopierschutz / Handbuchabfrage / Selbstmodifikation
- Kein Handbuch- oder Codeabfrage-Text in XP00/XP01 gefunden; die Anleitung erwähnt keinen.
- Einziger „Schutz“ ist die PARSEC-Hülle (Verschlüsselung + Anti-Debug), oben vollständig
  beschrieben – für den Port bedeutungslos.
- `RESOURCE/PRGVER.DAT` (188 B, hohe Entropie) könnte eine Versions-/Integritätsprüfung sein. UNVERIFIED.
- Selbstmodifizierender Code: der Timerkern schreibt Variablen in sein eigenes Codesegment
  (`mov cs:[…]`), das ist Daten-in-CS, keine Codeänderung. Echte Selbstmodifikation bisher
  nicht gefunden (nur in den Entpack-Stubs). UNVERIFIED für das Gesamtprogramm.

## Umfang (Schätzung)
- XP01: ≈ 152 KB Code, 708 von Ghidra erkannte Funktionen (≈ 79 KB davon sicher als Funktion
  erkannt – der Rest ist noch unanalysiert oder Daten), davon nur ≈ 15 RTL-Funktionen.
- XP00: ≈ 57 KB Code, 254 Funktionen; mindestens 77 Funktionen (≈ 7,5 KB) sind byte-identisch
  auch in XP01 vorhanden (gemeinsame Bibliothek; echte Quote höher, da Relokationen im Vergleich
  nicht maskiert wurden).
- PSMCFG4: 79 Funktionen – wird durch Konfigurationsdatei/Einstellungsmenü ersetzt.
- Hinzu kommen die PSM-Soundtreiber in PSMDRV.DAT.
- Daten: ≈ 1,2 MB in 9 Ressourcendateien mit mindestens 3 eigenen Containerformaten.
