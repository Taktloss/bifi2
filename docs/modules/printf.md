# printf-Familie der Turbo-C-Laufzeit (XP01 3110, 3122, 3177)

Port: `src/engine/m3110.cpp`. Test: `tests/re/test_printf_vs_original.py`.

| Adresse | Name | Aufrufart |
|---|---|---|
| `3110:0007` | `tc_longtoa` (`__LONGTOA`) | pascal, `retf 0Eh` |
| `3122:0034` | `tc_vprinter` (`__VPRINTER`) | pascal, `retf 10h` |
| `3177:000B` | `tc_strputn` | Rückruf von sprintf, `retf 0Ah` |
| `3177:0040` | `tc_sprintf` | cdecl |
| `3177:0068` | `tc_vsprintf` | cdecl |

XP01 ruft `sprintf` nur an drei Stellen auf: `19B6:0550` und zweimal in `status_line_build`
(`19B6:14E1`, `19B6:1553`). `vprinter` wird nur von `sprintf` und `vsprintf` benutzt. Der Port
setzt den Rückruf deshalb fest auf `tc_strputn`.

## Ablauf von `__VPRINTER`
Argumente (von oben): Rückruf (far), Ausgabeparameter (far), Format (far), Argumentzeiger (far).

Ausgabepuffer:
- 80 Byte auf dem Stapel (`bp-52h`).
- Zähler `[bp-53h]` als Byte mit Vorzeichen, Startwert 50h.
- Summe der weitergegebenen Bytes in `[bp-56h]`. Das ist auch der Rückgabewert.

Leeren (`005E`): Rückruf(Ausgabeparameter, n, Puffer), dann Zähler = 50h und Summe += n.

Zeichen ablegen geschieht auf zwei Arten:
- **Wörtliche Zeichen** (`009F`) und die Kopierschleife der Umwandlung (`04DF`) leeren, sobald
  der Zähler ≤ 0 ist.
- **`put` (`0055`)** wird für Auffüllung, Vorzeichen, `0x`-Präfix und ungültige Angaben benutzt.
  - **Original-Eigenheit:** `dec; jle ret`. `put` leert also, solange der Zähler nach dem
    Herunterzählen noch **positiv** ist, und damit praktisch nach jedem Zeichen.
  - Erreicht der Zähler in `put` 0, wird nicht mehr geleert. Weitere Zeichen laufen dann über
    den Puffer hinaus, zuerst in das Local `[bp-2]`, danach in das gesicherte BP.
  - Dafür braucht es 79 gepufferte wörtliche Zeichen, gefolgt von `put`.
  - Danach trifft der Überlauf das gesicherte BP von `vprinter`. Das bleibt folgenlos, weil
    `sprintf` sein eigenes BP aus seinem Rahmen holt und mit `pop bp; retf` zurückkehrt.
    Beleg: Seed 11, Fall 1334 (70 Literale, dann Auffüllung) kehrt im Original normal zurück.
  - Der Port bildet das bis `bp+1` nach. Ab der Rücksprungadresse (`bp+2`) bricht er ab, denn
    dort stürzt das Original ab.

Formatangaben laufen über die Zeichenklassentabelle `DS:1907` (Zeichen − 20h, < 60h) und die
Sprungtabelle `CS:0103`.

| Klasse | Zeichen | Wirkung |
|---|---|---|
| 0 | Leerzeichen, `+` | Vorzeichenzeichen (`+` hat Vorrang) |
| 1 | `#` | Flag 1 |
| 2 | `*` | Breite (Zustand < 2) bzw. Genauigkeit (Zustand 4) aus dem nächsten Argument. Das Argument wird auch bei ungültiger Stelle verbraucht. |
| 3 | `-` | Flag 2 (linksbündig) |
| 4 | `.` | Zustand 4 |
| 5 | `1`–`9` | Breite bzw. Genauigkeit `alt·10 + Ziffer` (bei alt < 0 nur die Ziffer) |
| 6 | `l` | Flag 10h |
| 7 | `L` | Flag 100h, löscht 10h |
| 8 | `h`, `H` | Flag 80h, löscht 10h |
| 9 | `0` | im Zustand 0: Flag 8 (nullen), **außer nach `-`**; sonst Ziffer |
| 10 | `d`, `i` | mit Vorzeichen, Basis 10 |
| 11 | `o` | Basis 8, Vorzeichenzeichen gelöscht |
| 12 | `u` | Basis 10 ohne Vorzeichen. **Eigenheit:** Das Vorzeichenzeichen bleibt, `%+u` ergibt `+5`. |
| 13 | `x`, `X` | Basis 16, Ziffern ab `a`/`A` |
| 14 | `p` | Zeiger `SSSS:OOOO` (far) bzw. `OOOO` (near), Ziffern `DS:18F7` |
| 15 | `e`, `E`, `f`, `g`, `G` | Gleitkomma über `1000:04E4`. In XP01 unbenutzt, der Port bricht ab. |
| 16 | `c` | Zeichen |
| 17 | `s` | Zeichenkette. Nullzeiger wird zu `DS:18F0`. Länge höchstens Genauigkeit (vorzeichenlos verglichen). |
| 18 | `n` | schreibt `(50h − Zähler) & FFh + Summe` |
| 20, 21 | übrige | ungültig |
| 22 | `N` | near (löscht Flag 20h) |
| 23 | `F` | far (Flag 20h) |

Weitere Regeln:
- Größenangaben prüfen den Zustand nicht und dürfen überall stehen.
- Startwert der Flags ist **20h**. Im Large Model sind `%s`, `%n` und `%p` ohne `N` far.
- **Ungültige Angabe** (Klasse > 17h, Zeichen außerhalb 20h–7Fh oder falsche Stelle):
  Ausgegeben werden `%` und **der ganze Rest des Formats** wörtlich (über `put`). Danach endet
  die Ausgabe.
- **Wert 0 mit Genauigkeit 0:** Es wird nur die Breite mit `0` bzw. Leerzeichen gefüllt.
  Breite 0 oder −1 ergibt keine Ausgabe.
- Nullen:
  - Bei Genauigkeit > 0 gilt `Genauigkeit − Länge`.
  - Sonst bei Flag 8 und Breite > 0: `Breite − Länge`.
  - Ein vorangestelltes Vorzeichenzeichen kostet eine Null (`sub 1; adc 0`).
- `#` wirkt nur bei Wert ≠ 0:
  - Bei `o` mindestens eine Null.
  - Bei `x`/`X` das Präfix `0x`/`0X`. Es verbraucht 2 von Breite und Nullen.
- Ausgabe (`0433`): links Leerzeichen bis zur Breite (außer bei `-`), Präfix, Vorzeichen, Nullen,
  Text und rechts Leerzeichen. Die Zähler sind 16 Bit; eine negative Breite aus `*` gibt keine
  Auffüllung.

## `__LONGTOA`
- Ungültige Basis (> 36 oder < 2): Es wird nur die Endnull geschrieben.
- Mit Vorzeichen und negativem Wert: zuerst `-`, dann der Betrag.
- Ziffern ≥ 10 werden zu `Buchstabenbasis + d − 10`.

## `sprintf` / `strputn`
- `sprintf` setzt `*buf = 0` und übergibt `&buf` (eigenes Stapelargument) als
  Ausgabeparameter.
- `strputn` macht `memcpy(*p, src, n)` (`3120:0003`), addiert n auf das Offsetwort von `*p` und
  schreibt eine Endnull.
- Port:
  - Die Wortargumente von `tc_sprintf` liegen in Scratch `D000:0C00`.
  - Der Ausgabeparameter liegt in `D000:0BF8`.
  - Im Original liegt beides auf dem Stapel.

## Tests
`test_printf_vs_original.py` erzeugt zufällige Formate:
- Flags, Breite und Genauigkeit (auch `*`), alle Größenangaben.
- Alle Umwandlungen außer Gleitkomma.
- Near-, Far- und Null-Zeichenketten.
- Ungültige Angaben, überzählige Argumente, lange Literale.

Ergebnis:
- Seed 5: 792 Fälle, 0 Abweichungen.
- Seed 11: 2999 Fälle. Eine Abweichung (Überlauf bis ins gesicherte BP) ist inzwischen behoben.
- 8 Fälle kehrten im Original nicht zurück. Bei allen ergibt `*` durch verschobene Argumente
  riesige Breiten oder Genauigkeiten (z. B. 7FFFh). `put` läuft dann über den Stapel hinaus.
