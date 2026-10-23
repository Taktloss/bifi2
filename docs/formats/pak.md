# BIFI.PAK – Installer-Archiv (und INSTALL.CFG)

Belege: entpacktes `INSTALL.EXE` (PKLITE entfernt, siehe BINARY.md), Ghidra-Projekt
`installer`, Unit-Segment `1213` (Ghidra-Basis 1000 → Image-Segment 0213).

## Ergebnis in einem Satz
`BIFI.PAK` ist ein gewöhnliches **PKZIP-1.x-Archiv**, dessen sämtliche Bytes mit einem
32-Byte-Schlüssel XOR-verknüpft sind; der Schlüssel wiederholt sich ab Dateioffset 0.

## Verschlüsselung
`1213:0253` (Puffer-Nachladen) liest per `BlockRead` bis zu `0xF000` Bytes und
XORt den Puffer in 0x780 Blöcken à 16 Wörtern mit dieser Worttabelle:

```
4172 7449 6E73 7461 6C6C 2028 4329 2031 3939 3320 5065 7465 7220 5361 6261 7468
```
Als Bytes (Little Endian): `"rAItsnatll( )C1 99 3ePet raSabht"` – byteweise
vertauscht „ArInstall () 1C99 3 PeterSabath“ (Autor des Installers, s. u.).

Da `0xF000` ein Vielfaches von 32 ist, entspricht das bei sequentiellem Lesen einem
XOR mit `key[dateioffset mod 32]`.
// UNVERIFIED: Die Seek-Routine `1213:0541` lädt nach einem Sprung den Puffer ab einer
beliebigen Position neu; die Schlüsselphase beginnt dann wieder bei 0. Für das
vorliegende Archiv ist das irrelevant: sequentiell entschlüsselt liefern alle 14
Einträge korrekte CRC-32-Werte (`unzip -t`: „No errors detected“).

## Archivinhalt (nach Entschlüsselung)
Signaturen `PK\3\4` (lokaler Header, geprüft in `1213:0602`), `PK\1\2` (Zentralverzeichnis –
beendet die Entpackschleife), `PK\5\6` (Ende). Kompressionsmethoden: 0 (Stored) und
6 (Implode); der Installer enthält außerdem einen Shrink-Dekoder (Methode 1, LZW 9–13 Bit,
`1213:0984`), der hier nicht gebraucht wird.

| Datei | Größe | Methode | CRC-32 |
|---|---:|---|---|
| BIFI.DOK | 3520 | Implode | 6a348688 |
| LIESMICH.DOK | 926 | Implode | 68d02958 |
| PSMCFG4.EXE | 11175 | Stored | c00814b6 |
| XP00.EXE | 33031 | Stored | 34c7034c |
| XP01.EXE | 84727 | Stored | 11361bf0 |
| RESOURCE/BFROOM.DAT | 718078 | Implode | 444827f3 |
| RESOURCE/CMBMOU.DAT | 2967 | Implode | 5bebff97 |
| RESOURCE/DIALOG.DAT | 7390 | Implode | c3a0c772 |
| RESOURCE/INTROS.DAT | 122331 | Implode | 2f091c4c |
| RESOURCE/PANELS.DAT | 14094 | Implode | 8ef2f16a |
| RESOURCE/PLAYER.DAT | 5025 | Implode | 595dd5d1 |
| RESOURCE/PRGVER.DAT | 188 | Stored | 9270b264 |
| RESOURCE/PSMDRV.DAT | 19235 | Implode | 1b86acf9 |
| RESOURCE/PSMP2L.DAT | 339076 | Implode | 13a396be |

Alle Zeitstempel 09.05.1994 00:00.

Werkzeug: `tools/re/unpak.py BIFI.PAK OUT.ZIP`, danach Standard-`unzip`.

## INSTALL.CFG
Textdatei (CR/LF), bei der in allen Zeichen ≥ 0x80 nur Bit 7 gesetzt ist; Rückgewinnung
durch `b & 0x7F` für Bytes ≥ 0x80 (CR/LF und das Trennzeichen `x` stehen im Klartext).
Inhalt: Abschnitte `GR:`, `SND:`, `DIGI:`, `KEY:`, `JOY:`, `MOUSE:`, `XMEM:` (Menütexte),
`DFREE: A 1.5` (MB Platte), `MFREE: A 560` (KB RAM), `DISK:` (`%M A RESOURCE` = Verzeichnis,
`%P A A BIFI.PAK` = gepacktes Archiv), `BATCH:` (Vorlage für `BIFI.BAT`), `END:`.

Die erzeugte `BIFI.BAT` startet:
1. `psmcfg4.exe`, falls `PSMCFG4.DAT` fehlt oder Parameter `SOUND` übergeben wurde,
2. `xp00.exe %1 … %5`; bei `errorlevel ≥ 1` Ende,
3. sonst `xp01.exe %1 … %5`.

Der Installer schreibt außerdem `CONFIG.DAT` (Format: UNVERIFIED; eine im Netz
archivierte Installation enthält 7 ASCII-Ziffern `0000000` + CR/LF).

## Bedeutung für den Port
Der Port soll sowohl ein installiertes Verzeichnis als auch direkt die Original-Disketten-
dateien (`BIFI.PAK`) akzeptieren. Für Letzteres wird ein Implode-Dekoder benötigt
(Methode 6, PKZIP 1.x; frei dokumentiert in PKWAREs APPNOTE.TXT).
