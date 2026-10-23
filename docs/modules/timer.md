# Timer (PSM-2.00-Timerkern) – XP01 `29C8`, XP00 `1B07`

Assembler-Modul aus dem PSM-Soundsystem (N. Schmidt & J. Heß). Es übernimmt INT 8, programmiert
PIT-Kanal 0 und verteilt die Zeit auf mehrere Abnehmer: Soundtreiber (Register-API), den
Zählerblock des Spiels, bis zu 8 Slots mit Rückrufen und die BIOS-Uhr (alter INT 8 wird bei
Überlauf von 65536 aufgelaufenen PIT-Takten angesprungen, BIOS-Tick bleibt also korrekt).

Listing mit Interrupt-Code (Ghidra findet ihn nicht):
`tools/re/segdis.py re/private/unpacked/xp01.unp.exe 29C8 --size 1AA8 --ghidra <funcs> --table 0000:0086 --entry 02AC --entry 02BA --entry 086D --entry 0907 --auto --sweep`

Namen: `re/symbols/xp01.names.txt` (Abschnitt 29C8).

## Einrichtung durch das Spiel (XP01 `1104:000A`)
| Aufruf | Wirkung | Beleg |
|---|---|---|
| `timer_init()` | misst BIOS-Ticks per Zählschleife (`CS:019F`), biegt INT 8 auf `29C8:02AC`, kalibriert die CPU-Schleife (`timer_calibrate`, Ergebnis `CS:00AA`, Hälfte in `CS:0092`) | `1104:01AF` |
| `timer_set_base_rate(0x0952)` | PIT-Teiler 2386 → 1193182/2386 = **500,08 Hz** Grundrate | `1104:021C` |
| `timer_set_cb_stack(puffer+0x7D0)` | eigener 2000-Byte-Stack für Rückrufe | `1104:022F` |
| `timer_set_counters(DS:1CE8)` | Zählerblock (s. u.) | `1104:023B` |
| `timer_slot_set([DS:03B2]=0, 2819:0D10, [DS:03B4]=2)` | Slot 0: Maus-/Eingabeabfrage alle 2/100 s (**50 Hz**) | `1104:05E1`, Werte zur Laufzeit gelesen |

Laufzeitzustand im ersten Raum (DOSBox-X, `tools/dbx`): `CS:0094..009A` = `0952` (alle PIT-Felder),
Flags `CS:0088` = `0298h`, Slot 0 = Rückruf `203D:0D10` (= Ghidra `2819:0D10`), Rate 2.

## Zählerblock `DGROUP:1CE8` (12 Wörter)
| Offset | Inhalt | Schritt (PIT-Takte) | gelesen von |
|---|---|---|---|
| +00 | Millisekunden | 1193 (`0x04A9`) | – |
| +02, +04, +06 | 3 Zähler 1/120 s | 9942 (`0x26D6`) | `+02` (=`1CEA`): `19B6:00BB`, `19B6:01E9` |
| +08 … +0E | 4 Zähler 1/100 s | 11930 (`0x2E9A`) | `+0E` (=`1CF6`): `1B7E`, `1C5E`, `1D84`, Raummodule |
| +10 … +16 | 4 Zähler 1/10 s | jeder 10. 1/100-s-Schritt | – |

Fortschreibung je IRQ (`29C8:0A3F`/`0AFD`): `AX` = PIT-Teiler des abgelaufenen Intervalls.
Für jede Zählergruppe gibt es einen Restzähler (`CS:00E6`, `00E8`, `00EA`; Startwert 0):
`rest -= AX; solange Unterlauf: zähler++, rest += Schritt`. Der erste IRQ erhöht daher sofort.
1/10 s: Byte `CS:00EC` (Start 10) wird je 1/100-s-Schritt verringert; bei ≤ 0 → +10 und
alle vier 1/10-s-Zähler +1.
Bei 2386 Takten/IRQ: ms +2 je IRQ (2386 = 2·1193 exakt), 1/100 s genau jeder 5. IRQ
(5·2386 = 11930), 1/120 s mit Schwebung (9942/2386 ≈ 4,167).

Gemessen (DOSBox-X, 2,151 s emulierte Zeit): ms +2152, 1/120 s +258, 1/100 s +216, 1/10 s +21.
`+0E` lag 18 unter `+08..+0C` → wird vom Spiel verändert (Nutzung: Phase 4).

## Slots (8 × 10 Byte ab `CS:0116`, Zeigertabelle `CS:0166`)
`+0` Rückruf (far), `+4` Restzähler, `+6` anstehende Ereignisse, `+8` Rate in 1/100 s.
`timer_catch_up` (`14BB`) verteilt 1/100-s-Schritte: `+6 += n / rate`, Rest über `+4`.
Ausführung der Rückrufe über die Handlerkette ab `29C8:0CA1` (Detail UNVERIFIED).

## Watchdog
`timer_watchdog` (`1965`) wird vom Spiel vor dem Lesen der Zähler aufgerufen. Hat seit dem
letzten Aufruf kein IRQ stattgefunden (`CS:019E` = 0) und steht der PIT-Zählerwert, wird
Kanal 0 neu geladen. Für den Port ohne Bedeutung (kein echter PIT).

## Folgen für den Port
- Zeitbasis = virtueller PIT-Takt (1 193 182 Hz). IRQ-Raster 2386 Takte, solange kein
  Soundtreiber eine andere Rate setzt (`timer_set_base_rate` / Treiber-API; zu prüfen,
  sobald PSMDRV analysiert ist). Musik: MUS-Modul meldet über `tdrv_set_periodic_stack`
  einen Rückruf alle `CS:0270` PIT-Takte an (≥ 0x200, bei den Stücken ≈ 5730), Ausführung
  per Restzähler auf dem IRQ-Raster (`29C8:0C15`), siehe [sound.md](sound.md#tickrate).
- Zähler exakt nach obiger Regel aus der IRQ-Folge ableiten (nicht aus Wanduhrzeit runden).
- Mausabfrage im 50-Hz-Slot nachbilden (Beschleunigung hängt vom Abfrageraster ab, siehe
  Eingabemodul).
