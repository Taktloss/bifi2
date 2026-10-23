# Dateien des Originals

**Referenzversion für den Port:** DOS-Fassung, Diskettenstand 10.05.1994, Archivinhalt
09.05.1994. Kennung per SHA-256 von `XP01.EXE` = `06fae21d…f979f` (vollständig unten).
Es ist keine andere DOS-Version bekannt (siehe PRIOR_ART.md).

## A. Diskette (vom Nutzer bereitgestellt)

| Datei | Größe | SHA-256 | Zweck |
|---|---:|---|---|
| BIFI.DOK | 3520 | `429e6d83c7fe0914259b379166715466ab0d5cf5945b16001a01edaca6167023` | Anleitung (CP437-Text) |
| BIFI.PAK | 1195408 | `e478aa2109f732b2b818a475afc94e16f6037fba2b69eeca08aba701dbc081a0` | XOR-verschlüsseltes PKZIP-Archiv mit dem Spiel (formats/pak.md) |
| INSTALL.CFG | 1229 | `89a7813c03ac135f85295ade2fe8f8a1c56b6d130b686402344ee2836347e27f` | Installationsskript, Bit 7 gesetzt (formats/pak.md) |
| INSTALL.EXE | 27781 | `1ef43c61a8ac52d72f3cafb6ed30cf14187fc44a0e1848fca5cba1f63b0ce0a7` | Installer, Borland Pascal 7, PKLITE-gepackt |
| LIESMICH.DOK | 926 | `33357e977814d0c0dafafd4f3a079dd3d90cb67b69e73e766a99696a9040442f` | Ladeanleitung |

## B. Inhalt von BIFI.PAK (= installiertes Spiel)

Identisch mit der archive.org-Kopie einer Installation (alle Hashes geprüft).

| Datei | Größe | SHA-256 | Zweck (Beleg / Status) |
|---|---:|---|---|
| BIFI.DOK | 3520 | wie oben | Anleitung |
| LIESMICH.DOK | 926 | wie oben | Ladeanleitung |
| PSMCFG4.EXE | 11175 | `a7411951193d7786de4c1e55ed0a29f7fc6f412ef1e2a4e7f9edd0e2d8de1cde` | Soundkarten-Setup „PSM2CFG, VERSION 4.00“ (Strings); schreibt PSMCFG4.DAT |
| XP00.EXE | 33031 | `f9e18fe3623811520976d337aa3ae27a01bf11c874243673608ced291612e51e` | Vorprogramm: Intro, Credits, Hauptmenü (Neues Spiel/Fortsetzen/Ende), Optionen, versteckte Jukebox (`/JUKEBOX`), Kommandozeilenhilfe (Strings) |
| XP01.EXE | 84727 | `06fae21deffc8ca98fe9e4339166be2c5a12cc58513ef95bb9befee5562f979f` | Hauptprogramm: Adventure-Engine (Räume, Verben, Inventar, Dialoge, Speichern/Laden) (Strings) |
| RESOURCE/BFROOM.DAT | 718078 | `df5b8487915e051ac30f70b880e2db289e8329e6d9a69523ce0b122b856754ec` | FGROUP (formats/fgroup.md), 91 Einträge, RIB-gepackte Raumdaten |
| RESOURCE/CMBMOU.DAT | 2967 | `cca3a18eafa0d6cfcbe037c870f2d7be7e9e3f4f879686273676eea56ffa0d19` | RIB-gepackt (formats/rib.md), entpackt 15500 Byte; Mauszeiger (UNVERIFIED) |
| RESOURCE/DIALOG.DAT | 7390 | `234de85f210c2d97fd9cfb5c45a22f8869d58f494578565897f8fa5df6a50ff2` | RIB-gepackt, entpackt 11688 Byte; Dialogdaten (UNVERIFIED) |
| RESOURCE/INTROS.DAT | 122331 | `844a2ecdcd1ddd5789a278fab6300298839b4cd3ea7adfac5f842c67adca2bc1` | FGROUP, 9 Einträge: Logos/Titel/Abschlussbild + Teilpaletten |
| RESOURCE/PANELS.DAT | 14094 | `e62dc5656e2828145044c952c315278ca54c07ae4497a3ef8f9fc17afd5e4e41` | RIB-gepackt, entpackt 40538 Byte; Bedienleiste (UNVERIFIED) |
| RESOURCE/PLAYER.DAT | 5025 | `12f66a549eb75c1f0b0c1ae77a6b37803c618dcb77b266ba8e68db0b1a2fe573` | RIB-gepackt, entpackt 27652 Byte; Spielerfigur (UNVERIFIED) |
| RESOURCE/PRGVER.DAT | 188 | `d51fee0ec91c49acfff096fc9dd3a639ce1311f85c24f21a420bed0fc6c50368` | verschlüsselt/komprimiert; Versions-/Prüfdaten? UNVERIFIED |
| RESOURCE/PSMDRV.DAT | 19235 | `c38829b3933bd8dd4336ddd9d9b69eaf5dd5f8314d906c1efec1ec12069b0930` | RIB-gepackt, entpackt 29784 Byte; nachgeladene Soundtreiber (UNVERIFIED) |
| RESOURCE/PSMP2L.DAT | 339076 | `85dc0850d3b5df69cfac0a746f15c9e5e7926fd8509777cbe6b818aafbedf040` | Archiv „PSMLST PSM 2.00“ mit Musik/Samples (Einträge „SM8“ …). UNVERIFIED |

## C. Zur Laufzeit erzeugt / referenziert
Aus den Strings von XP00/XP01 (`*` = im Spielverzeichnis):

| Datei | Rolle |
|---|---|
| `*PSMCFG4.DAT` | Soundkonfiguration (36 Bytes; beginnt mit „PSM2CFG, VERSION 4.00\0“). Felder UNVERIFIED |
| `CONFIG.DAT` | vom Installer geschrieben (Inhalt UNVERIFIED) |
| `*SAVEGAME.SAV`, `*SAVEGAME.CFG` | Spielstand + Optionen |
| `RESOURCE\ROOM%%.DAT`, `PMUSIC.DAT`, `PSAMPL.DAT` | referenziert, nicht vorhanden – vermutlich ungenutzte bzw. Entwicklungs-Pfade. UNVERIFIED |
| `RESOURCE.TMP\…` (`PANEL0.IDC`, `R010.BOX`, `DIALOG.DLX`, `RDAT\GLOBAL.ANI`, …) | Entwicklungspfade (ungepackte Quelldaten); vermutlich nur in einem Debugmodus. UNVERIFIED |
| `XP01STAT.DMP` | Speicherstatistik-Dump („Base/Max/Need: KB“) – Debugfunktion. UNVERIFIED |
| `SMP\BF%%.SMP` | Samplepfad. UNVERIFIED |

## D. Abgeleitete Dateien (nur lokal in `re/private/`, nie im Repo)
| Datei | Herkunft |
|---|---|
| `unpacked/install.unp.exe` | INSTALL.EXE ohne PKLITE (deark), per Emulation verifiziert |
| `unpacked/{xp00,xp01,psmcfg4}.lz91.exe` | ohne PARSEC-Hülle (`tools/re/unparsec.py`) |
| `unpacked/{xp00,xp01,psmcfg4}.unp.exe` | zusätzlich LZEXE entfernt (deark), per Emulation verifiziert |
