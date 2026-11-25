# Speicherverwaltung XP01 (Modul `307D`) und DOS-Speicher

Belege: Listing `307D:0000…08D4` (XP01), DOSBox-X-Beobachtungen `re/private/obs/heap1`
(Haltepunkte `28A1:0036` heap_setup, `0928:006D` nach `2FB8:0270`) und `sysinit1`
(nach `sys_init`), DOSBox-X-Quelltext `src/dos/dos_memory.cpp`, `dos.cpp` (INT 21h 48h/49h/4Ah).

Laufzeitsegment des Moduls in DOSBox: `28A1h` (Ghidra `307D`). Alle Zustände liegen im
DOS-Speicher: Variablen im Codesegment, Blockköpfe vor den Daten, Arenagrenzen in DGROUP.

## Variablen im Codesegment
| `CS:` | Inhalt |
|---|---|
| `0000` | Fehlerhaken (near), Start `0085`: `AX = DX = 0`, also Ergebnis NULL. `0002` Kopie |
| `0004` | Zeigerprüfung (near), Start `0092`. `0006` Kopie |
| `0008` | Aushängen aus der Freiliste (near), Start `00BE`. `000A` Kopie |
| `000C` | Wachstumsschritt in Paragraphen, `0100h` |
| `000E` | Kopf der Regionsliste (Segment des ersten Blockkopfs, 0 = keine) |
| `0010…002E` | 16 Freilisten, Klasse k = ⌊log₂ Größe⌋ (Größe in Paragraphen), Wort 2k |
| `0032` | DGROUP, zugleich „eingerichtet“ (≠ 0) |
| `0034` | Füllwort der füllenden Anforderungen (0) |

`008A` und `00FC` (setzen `CS:0000`/`0004`/`0008` auf die Startwerte) haben keine direkten
Aufrufe im Abbild. Aufrufer: `mem_alloc` 1× (nur `_setenvp`), `mem_alloc_fill` 4×,
`mem_alloc_huge_fill` 2×, `mem_free` 12×, `mem_free2` 16×, `mem_max_free` 2×, `heap_init` 1×.

## Blockkopf (1 Paragraph H, Daten ab `(H+1):0000`)
| Off | Inhalt |
|---|---|
| `+00…+09` | nur im ersten Block einer Region/Arena: `+0` eigenes Segment, `+2` vorige Region, `+4` nächste Region, `+6` ¬Segment, `+8` Größe der Region/Arena in Paragraphen |
| `+0A` | Kennbyte, Bit 7 = frei |
| `+0C` | Größe des vorigen Blocks (0 beim ersten) |
| `+0E` | Größe dieses Blocks in Paragraphen (mit Kopf); beim Endblock siehe unten |

Kennbytes (Bit 7 = frei): `2Ah`/`AAh` gewöhnlicher Block; `45h`/`C5h` erster Block einer
DOS-Region; `54h`/`D4h` erster Block der Arena; `55h` Endblock (Größe 1 Paragraph, `+0E` =
Segment des Regionskopfs bzw. 0 in der Arena); `5Ah` leerer Arenakopf. Prüfung (`0092`):
gültig sind `2Ah`, `45h`, `54h` (über `shl`, Paritäts- und Vorzeichenflag).
Freie Blöcke tragen in den ersten Datenbytes `+10` nächster, `+12` voriger Block der
Freiliste, `+14` Klassenindex (2k), `+16` ¬Größe.

Freilisten sind absteigend nach Größe sortiert; ein neuer Block kommt vor den ersten
gleich großen oder kleineren.

## Speicherquellen
1. **Arena** hinter dem Stapel: Kopf bei `DS:[007D]` (Turbo C, = Programmende), Ende
   `DS:[0081]` (erster Paragraph danach). Wächst durch Vergrößern des Programmblocks (DOS 4Ah)
   in Schritten von `CS:000C` Paragraphen und schrumpft wieder.
2. **Regionen**: eigene DOS-Blöcke (48h), verkettet über `CS:000E`, Kopf `+2/+4`;
   wachsen per 4Ah, ganz freie Regionen gehen an DOS zurück (49h).

## Funktionen
| Adresse | Name | Verhalten |
|---|---|---|
| `0036` | `heap_setup_internal` | einmal (`CS:0032 = 0`): `CS:0032 = DS`, `DS:0081 = DS:007D + 1`, Programmblock auf `[007D]+1−PSP` (4Ah, Ergebnis egal), Arenakopf `[007D]`: `+0…+0E = 0`, `+6 = FFFFh`, Kennung `5Ah` |
| `0081` | `heap_init` | `0036` |
| `0092` | Zeigerprüfung | `CX = 0` → 0. Offset ≠ 0 oder Kennbyte ungültig → 5. DS = Kopf |
| `00BE` | Aushängen (ES = Block) | Nachbarn bzw. Listenkopf `CS:[+14+10]` umhängen, CF = 0 |
| `0110` | `heap_release_internal` (DS = Kopf) | mit freiem Nachfolger (`AAh`) verschmelzen, dann mit freiem Vorgänger (nicht beim ersten Block). Folgt der Endblock: erster Block → ganze Region/Arena zurückgeben; sonst Größe > `CS:000C` → Block wird neuer Endblock und die Region/Arena schrumpft (4Ah). Sonst in die Freiliste. Fehler: 2 (Aushängen), 3 (Kette) |
| `0300` | `heap_alloc_internal` (DX:AX Byte) | Paragraphen = (Byte + 15h) >> 4, ≥ 1 MB → 1. Suche in Klasse k: genau passend oder kleinster größerer Block; sonst höhere Klassen (kleinster Block der ersten nicht leeren). Teilen: vorne belegt, Rest über `0110`. Sonst Arena vergrößern, sonst Region vergrößern, sonst neue Region (Fehler 4, wenn DOS ablehnt). Ergebnis AX = 0 und ES = Kopf, sonst Fehlercode |
| `0720` | `mem_free` | Prüfung (5), sonst `0110`, gibt dessen Code zurück |
| `0750` | `mem_alloc` | beim ersten Aufruf `0036` (dann `CS:0756 = 9090h`). 0 Byte oder Fehler → Haken → NULL; sonst `(ES+1):0000` |
| `0790` | `mem_alloc_fill` | wie `0750` ohne Einrichten; füllt `Größe·16 − 6` Byte ab den Daten mit `CS:0034` |
| `07D0` | `mem_alloc_huge_fill` | DX:AX Byte; füllt `(Größe−1)·16 + 0Ah` Byte, über 64 KB in 8000h-Wort-Stücken |
| `0840` | `mem_free2` | wie `0720`, gibt aber nach `0110` immer 0 zurück |
| `0870` | `mem_max_free` | Größe des größten Freilistenblocks (höchste nicht leere Klasse, Kopf), DOS-48h(FFFFh)-Rest − 2, das Größere; Ergebnis `(P−1)·16 + 6` Byte. DOS-Fehler ≠ 8 → Haken (0) |

### Anforderung im Detail (`0300`)
- **Arena** (`0406`): DOS-Rest R = 48h(FFFFh). Bedarf b = n, minus Größe des letzten
  Arenablocks, falls frei. b > R → Regionen. Sonst b auf `CS:000C` aufrunden; passt das,
  Programmblock auf `[0081]+b'−PSP`. Sonst bzw. bei Fehler: 4Ah(FFFFh) bzw. Rückgabe des
  Maximums M; reicht `M+PSP−[0081]` für das ungerundete b, Programmblock auf M (größer als
  die Arena!), Arena wächst um das ungerundete b. Neuer Endblock `55h`, alter Endblock wird
  freier Block (`AAh`; mit freiem Vorgänger verschmolzen) bzw. der leere Kopf `5Ah` wird `D4h`.
- **Region vergrößern** (`051D`): Regionen ab `CS:000E` der Reihe nach; Bedarf wie oben mit
  dem letzten Block der Region; neue Größe auf `CS:000C` gerundet, sonst 4Ah(FFFFh) und das
  Maximum, falls es reicht. Der alte Endblock wird belegter Block (`2Ah`) des Zuwachses,
  verschmilzt mit freiem Vorgänger.
- **Neue Region** (`0669`): n ≥ R → Fehler 1. Größe n+1 auf `CS:000C` gerundet, höchstens R.
  Kopf `45h` mit Regionsfeldern, Endblock `55h`, vorne in die Regionsliste.

### Originalfehler (nachgebildet)
- `02D4`: Beim Zurückgeben einer Region in der Listenmitte wird `vorige.+4` auf die vorige
  Region selbst gesetzt statt auf die nächste.
  Folge: Die Regionsliste ist zyklisch; die nächste Regionsvergrößerung (`051D`, Schleife
  `0524…0584` über `+4`) läuft endlos (Differenztest: Original hängt genau dann; Port per Codelesen ebenso, im Test nicht ausgeführt).
  Im Spiel setzt das mindestens drei Regionen voraus, also zerstückelten DOS-Speicher; in den
  DOSBox-Beobachtungen gibt es nur eine Region (`3375`). UNVERIFIED, ob es im Spiel vorkommt.
- `02E6`: Ist die Region der Listenkopf, wird `CS:000E = 0` (statt der nächsten Region); die
  übrigen Regionen sind danach für `051D` unerreichbar.
- `0790`/`07D0` füllen 10 Byte über das Blockende hinaus (Bytes `+00…+09` des nächsten Kopfs).
- `0300` gibt nach dem Teilen den Code von `0110` (für den Rest) zurück.

## DOS-Speicher (Nachbildung DOSBox-X)
Der Port bildet INT 21h 48h/49h/4Ah wie DOSBox-X nach (Referenzmaschine der Beobachtungen),
Strategie „first fit“, ohne UMB. UNVERIFIED: Abweichungen zu MS-DOS (DOSBox-X: fehlgeschlagenes
4Ah setzt den Block auf das Maximum und schluckt den freien Nachfolger).
- MCB: `+0` `M`/`Z`, `+1` Besitzer (0 = frei), `+3` Größe, `+8` Name (8 Byte).
- 48h: freie Nachbarn verschmelzen (ganze Kette), erster freier Block ≥ n; genau gleich →
  Besitzer setzen (Name bleibt); größer → teilen, Name `XP01`. Sonst Fehler 8, BX = größter.
- 49h: nur Besitzer = 0.
- 4Ah: verschmelzen ab dem Block; kleiner → teilen (Rest frei, danach ganze Kette
  verschmelzen); größer → mit freiem Nachfolger, sonst Block = Maximum, Fehler 8, BX = Maximum.

## Startzustand (Turbo-C-Start `1000:0000`, DOSBox-X)
- MCB-Kette ab `0450` (alle belegt), Umgebung `07C9` (49h Paragraphen, Besitzer 0814h),
  Programm `0813`, Größe `2A1Eh` (bis `3232h`), dann `3232` `Z` frei bis `9FFFh` (6DCCh).
- c0: `DS:006B` Umgebungssegment `07CAh`, `DS:006D` = (Anzahl Variablen·4 + 10h) & FFF0h
  (DOSBox: 4 Variablen → 20h), `DS:007D = DS:0081 = 3031h + 201h = 3232h` (Stapelende),
  `DS:0085 = 9FFFh` (PSP:2), 4Ah Programmblock auf `3232h−0814h`.
- `_setenvp` (`1000:047D`): `mem_alloc(DS:006D)` → `DS:0065/0067` (`3233:0000`), Zeiger auf
  die Variablen. Das ist die erste Anforderung: richtet den Heap ein, Arena 3232h…3332h
  (101h), Block `3232` (3 Paragraphen), Rest `3235` frei (FDh, Klasse 7).
- `sys_init`: `heap_init` (schon eingerichtet), dann `2FB8:0270(400h)`: DOS 48h(40h) →
  `3334h` (MCB `3333`), Tabelle aus 20h-Byte-Einträgen (`+0` 10h, `+2` Offset des nächsten,
  `+4` Segment; letzter Eintrag `+2 = +4 = 0`), `2FB8 CS:00E8/00EC` = Segment,
  `CS:00E6 = CS:00EA = 0`, `CS:011A = 400h`, atexit `2FB8:0362`, `CS:0114 = 1`.

## Port
- `core::Heap` (`src/core/heap.cpp`): 1:1-Portierung aller Einsprünge (`0036`, `0081`, `0085`,
  `0092`, `00BE`, `0110`, `0300`, `0720`, `0750`, `0790`, `07D0`, `0840`, `0870`); Sprungmarken
  des Originals als Kommentare (`L0149` …). Der Zustand liegt nur im DOS-Speicherabbild (CS-
  Variablen im Modulsegment, Blockköpfe, DGROUP `007D/0081`), auch der selbstmodifizierte
  Sprung `CS:0756`. Haken in `CS:0000/0004/0008` mit anderen als den Startwerten → Ausnahme
  „nicht portiert“ (im Spiel nicht beobachtet).
- XP00 `1D4F` ist derselbe Code (Bytevergleich: nur DGROUP-Offsets `006F/007D/0081` →
  `007B/0089/008D` und die relativen Aufrufe der verschobenen Einsprünge verschieden; es fehlen
  `0790` `mem_alloc_fill` und `0870` `mem_max_free`, `07D0`/`0840` liegen bei `0790`/`0800`).
  `core::HeapLayout` beschreibt Segmente und DGROUP-Offsets je Programm (`kHeapXp01`,
  `kHeapXp00`); Test `test_heap_vs_original.py --xp00`: 1511 Fälle, 0 Abw.
- `core::DosMcb` (`src/core/dosmcb.cpp`): INT 21h 48h/49h/4Ah wie oben.
- Runner: Startzustand wie oben, `Xp01::dos_handlers_install` (Speicherteil von `2FB8:0270`).
- Test: `tests/re/test_heap_vs_original.py` (Originalcode im Emulator gegen Port, ganzer
  Speicher), Unit-Test „heap 307D: start-up layout as observed in DOSBox-X“ (`tests/test_core.cpp`).
- Nicht erreichbar (Codelesen): `01A8/01AB` (Aushängen mit CF), `08CA…08D4`.
