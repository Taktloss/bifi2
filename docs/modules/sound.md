# Klang (Phase 5, Stand der Analyse)

Schichten: Spielcode (`snd_*`, XP01 `1104:069C…0837`) → Stubtabellen in XP01 `2975`
→ nachgeladene Treibermodule aus PSMDRV.DAT ([../formats/psmdrv.md](../formats/psmdrv.md)).
Daten: Musikstücke/Patterns/Samples aus PSMP2L.DAT ([../formats/psmp2l.md](../formats/psmp2l.md)).
Disassembly der Module (lokal): `tools/re/segdis.py --raw re/private/extract/psmdrv/<n>.bin 1000
--size … --auto --sweep --entry …` (Einsprünge aus dem Modulkopf `+18`).

## MUS-Modul = FM-Musikabspieler (OPL2/OPL3)
Belege (Adressen relativ zum entpackten Modul 5, „MUS 1.00“):
- Registerschreiben `07EC`/`0817`: Registernummer an Port `CS:0580`, danach `CS:0586`
  Lesezugriffe als Wartezeit, Wert an Port+1, danach `CS:0588` Lesezugriffe. Schatten der
  256 Register in `CS:05C4`; `07DF` schreibt nur bei geändertem Wert.
- OPL3-Erkennung (`0CD1`): Liegt die Kanalzahl `CS:0582` nicht bei 8, wird über den
  Rückruf `CS:0036` Register `0x105`/`0x103` angesprochen und auf 8 Kanäle umgestellt
  (Einzelheiten UNVERIFIED).
- Beim Start eines Stücks (`0CB4`) werden u. a. die Register 32h, 35h, 52h, 55h, 72h, 75h,
  92h, 95h, A8h, B8h (mit Schatten 1Fh), C8h, F2h, F5h neu geschrieben (Kanal 8).
Für den Port: Nuked OPL3 mit denselben Registerfolgen ansteuern; Wartezeiten entfallen.

### Einsprünge (Stub `2975:021C + 5·i` → Modul-Offset)
| i | Offset | Aufrufer in XP01 | Wirkung (Stand) |
|---|---|---|---|
| 0 | 0F9E | `psm_mus_init` | Initialisierung (siehe unten) |
| 1 | 10BD | `psm_mus_shutdown` | Abschluss |
| 2 | 10FC | – | Kanalpegel (siehe unten) |
| 3 | 0282 | – | Tempo-Faktor `CS:0266` setzen (0x10…0x1000, 0x100 = normal), liefert alten |
| 4 | 02BA | – | Tonhöhen-Faktor `CS:0268` setzen (0x10…0x1000, 0x100 = normal), rechnet laufende Frequenzen neu (`0E8E`), liefert alten |
| 5 | 02F9 | `snd_play_music` | Stück wählen (far Zeiger, Kennung „PLX“ geprüft in `0E3B`) |
| 6 | 033D | – | gewähltes Stück abfragen |
| 7 | 034A | – | Einblenden über Zeit (Schrittweite aus `0x4A9·t / CS:0270`) |
| 8 | 03E2 | `snd_fade_music` | Ausblenden über Zeit |
| 9 | 0466 | `snd_fade_music` | aktuelle Blendstufe `CS:0280` (0…0x100) |
| 10 | 0470 | `snd_play_music` | Abspielen starten; Argument = Wiederholungszahl `CS:026C` |
| 11 | 04C9 | `snd_stop_music`, `fatal_exit`, `1C5E` | Anhalten (`0DE2`: Timer aus, je Kanal Key-Off und Register `80h+op` beider Operatoren = 0Fh (schnellstes Ausklingen), Rückruf 0) |
| 12 | 04EE | – | aktuelle Zeile `CS:026E` abfragen |
| 13 | 04F8 | `snd_fade_music` | Abspielzustand `CS:026A` abfragen (0 = steht) |
| 14 | 0502 | – | Vorspulen: Stück ohne Portausgabe (`CS:027E = 1`) bis Zeile *n* abspielen, dann alle Schattenregister ≠ 0xFF ausgeben (`0838`) |

### Importe (Modul-Offset `+36`, 7 far Zeiger, vom Linker aus dem Stubkopf `2975:0212` kopiert)
| Modul-Offset | Ziel in XP01 | Bedeutung |
|---|---|---|
| `CS:0036` | `2975:0006` | Dienstkette: BX = 0 Teilnehmer eintragen, 1 austragen, sonst an die Kette weiterreichen (`ljmp cs:[2]`). MUS fragt darüber 0x102 (Port), 0x105/0x103 (OPL3) ab; wer antwortet, UNVERIFIED |
| `CS:003A` | `29C8:184F` | `timer_calibrate` |
| `CS:003E` | `29C8:1059` | `tdrv_set_periodic` |
| `CS:0042` | `29C8:11BE` | `tdrv_set_stack` |
| `CS:0046` | `29C8:10EE` | `tdrv_set_periodic_stack`: Rückruf ES:BX alle AX **PIT-Takte** |
| `CS:004A` | `29C8:1958` | `timer_is_installed` |
| `CS:004E` | `29C8:1965` | `timer_watchdog` |
Gleiches Muster bei den anderen Stubköpfen (DTC: `184F, 15CC, 1958, 1965`; DMA: `0006,
184F, 1958, 1965`; SND: `0006, 184F, 0F73, 15CC, 1958, 1965`, jeweils `29C8`/`2975`).

### Tickrate
`CS:0270 = max(0x200, (Stück-Tempo CS:058A · Tempo-Faktor CS:0266 + 0x80) >> 8)`
(Überlauf → 0xFFFF) = Abstand der Aufrufe von `0A71` in PIT-Takten (1 193 182 Hz),
eingetragen über `tdrv_set_periodic_stack` (`0DCD`, `0E88`).
Ausführung im Timerkern (`29C8:0C15`): je IRQ wird der Restzähler `CS:00F0` um die
IRQ-Periode `CS:0096` (2386) verringert; bei Unterlauf `+= CS:00EE` (= `0270`) und
Rückruf auf eigenem Stack, AL = Nachholzähler `CS:00ED` (Einzelheiten in
[timer.md](timer.md#treiber-api-soundmodule-aus-psmdrvdat); MUS wertet AL nicht aus).
Ist `0270` kleiner als die laufende IRQ-Periode, wird der PIT auf `0270` umprogrammiert
(`29C8:111A…1140`); bei den Stücken (≥ 5730) nicht der Fall.

**Abgeleitet** (Normaltempo 0x100): Zeilen/s = 1 193 182 / (Tempo · max(1, Teiler)), für
Tempo 5730/Teiler 26 also 8,01 Zeilen/s (Stück 0: 672 Zeilen ≈ 84 s). Musikaufrufe liegen
damit auf dem 2386er-IRQ-Raster (Jitter bis 2 ms) – für den Port denselben Restzähler auf
dem virtuellen IRQ-Raster führen.
**Gemessen** (DOSBox-X, XP00-Intro, 2026-10-24, `re/private/obs/mus2`): MUS bei `2AAE`,
`0270 = 058A = 0x1662`, `05B0 = 26`, Wiederholung `026C = FFFF` (endlos); Zeilenzähler
`026E` 0xA9 → 0xEA → 0x12B bei 24 434 / 32 534 / 40 635 ms = 65 Zeilen je 8,10 s =
8,02 Zeilen/s (Vorhersage 8,009).

### Stückkopf (Teil „PLX“, `0CB4`, `0E3B`)
`+0 "PLX\0"`, `+4` Byte Zeilenteiler (`CS:05B0`), `+5` Wort Tempo (`CS:058A`), danach
`CS:0582 + 1` Wörter (bei 9 Kanälen also 9): Offsets der Kanalspuren relativ zum
Stückanfang (0 = Kanal leer) → `CS:0796[k]`. Nächste Ereigniszeit je Kanal `CS:07A8[k]`
(beim Start 0). `CS:0582` = höchster Kanalindex (8 ⇒ 9 Kanäle); ist er beim Start nicht 8,
wird über den Rückruf `CS:0036` OPL3 (`0x105`, `0x103`) probiert und bei Erfolg auf 8
gestellt (UNVERIFIED, welche Karten das betrifft).
Die 8 Samples des Stückkopfs spielt das DMA-Modul nach dem MDH-Teil (siehe unten).

### Timer-Handler `0A71` (eine Ausführung je Timer-Aufruf)
1. `CS:026A = 0` (steht) → sofort zurück.
2. Zeilenteiler: `CS:05B1` dekrementieren. Nur wenn das Ergebnis < 0 ist, wird eine
   **Zeile** verarbeitet und `CS:05B1 += CS:05B0`. Beim Stückstart ist `05B1 = 05B0 − 1`
   (`0CC1`). Ergebnis: eine Zeile je `max(1, 05B0)` Aufrufe. Wird `05B1` genau 0,
   läuft stattdessen der Zähler `CS:0278` herunter (bei 0 Rückruf Funktion 4, neuer
   Zählerwert = Rückgabe).
3. Zeile (`0AB7`): Kanäle von `CS:0582` abwärts bis 0. Für jeden Kanal mit Spur ≠ 0 und
   `07A8[k] ≤ CS:026E` (Zeilenzähler): Ereignisbyte lesen.
   - `00` → Spur endet (`0868`: Spur = 0, Key-Off falls Bit 20h in `B0h+k` gesetzt).
   - `80` → kein Ereignis (nur Wartezeit).
   - sonst Ereignis ausführen (`0890`, siehe unten); Fehler (Carry) → Spur endet.
   - danach ein Byte Wartezeit: `07A8[k] += Byte`.
   Danach `CS:026E += 1`. Läuft 026E über oder hatte keine Spur mehr Daten → Stückende.
4. Stückende (`0B26`): ist `026A > 026C` (Wiederholungen erschöpft), Rückruf Funktion 0
   und `026A = 0`. Sonst `026A += 1` (ohne Überlauf auf 0), Stück neu starten (`0CB4`)
   und sofort weiter mit Schritt 3.
5. Blenden (`0B77`, auch in Aufrufen ohne Zeile): `CS:0272` (Schritt, vorzeichenbehaftet)
   ≠ 0 → Blendstufe `CS:0280:027F` (8.8) um den Schritt verändern. Bei ≥ 0x100 oder < 0
   endet die Blende (`0272 = 0`, Stufe 0x100 bzw. 0, Rückruf Funktion 6). Neue Pegel der
   Trägeroperatoren (`40h + op`) = `KSL | ((Kanalpegel 058C[k] · Stufe >> 8) · Notenpegel
   059E[k] >> 8) ^ 3Fh` (Einzelheiten der Rundung: Code `0BDE…0C0C`; genaue Formel
   UNVERIFIED bis zum Test). Stufe 0 → alle Träger auf 3Fh (stumm).

### Ereignisbyte (`0890`), Bits werden in dieser Reihenfolge abgearbeitet
| Bit | Daten | Wirkung |
|---|---|---|
| 01 | Wort: Offset (rel. Stückanfang) eines Instruments | Instrument laden: 1 Byte übersprungen, dann `C0h+k`, Modulator `20h/40h/60h/80h/E0h`, Träger `20h`, Träger-Pegel (→ `059E[k]`, nicht direkt geschrieben), Träger `60h/80h/E0h` (11 Byte); Operatorversatz Modulator `CS:06C4[k]` = 00 01 02 08 09 0A 10 11 12, Träger `CS:06CD[k]` = 03 04 05 0B 0C 0D 13 14 15 (OPL-Standard) |
| 02 | Byte | Notenpegel `059E[k]` = `(b & C0h) << 8 | ((b & 3Fh) ^ 3Fh)` |
| 04 | – | Key-Off (Bit 20h in `B0h+k` löschen) |
| 08 | Byte *n* | Frequenzwort aus Tabelle `CS:06D6 + n` (Byte-Index; in allen Stücken gerade, 24…168). Tabelle: 12 F-Nums je Oktave (0x157…0x287), Block in Bit 10–12 |
| 10 | Wort | Frequenzwort direkt (`A0h` low, `B0h` Block/F-Num-high); ohne 08/10 bleibt das letzte (`05B2[k]`) |
| 20 | – | Key-On (zusammen mit 08/10 ausgewertet) |
| 40 | Wort | (nur wenn keine anderen Bits übrig) neues Tempo `CS:058A`, Tickrate neu (`0E58`) |
| 80 | – | allein: Pause; in Kombination mit anderen Bits Fehler → Spur endet |
Ist der Tonhöhen-Faktor `CS:0268 ≠ 0x100`, wird F-Num·Faktor/256 gerechnet und der Block
so verschoben, dass F-Num < 0x400 bleibt (Block 7 und Überlauf → `0x1FFE`).

### Rückruf `CS:027A` (far, Funktion in BX)
Standard `CS:057E` (Inhalt UNVERIFIED), setzbar über `0F62`/`109C` (ES:DI).
0 = Stück beendet/angehalten, 2 = Stück gestartet (AL = `027E`, CX = Blendstufe; Rückgabe
→ Zähler `0278`), 4 = Zähler `0278` abgelaufen, 6 = Blende beendet bzw. Stufe geändert (CX).

**Geprüft** mit `tools/extract/plx.py` (2026-10-24) an allen 12 Stücken aus PSMP2L Tabelle B:
jede Spur endet mit `00`, keine Fehlerereignisse, alle Instrument-Offsets im Stück, Spuren
starten bei `+7` mit 9 Wörtern (Kanäle 0–8). Je Stück genau ein Tempo-Ereignis (40/47/6F,
meist am Anfang; Position UNVERIFIED), Teiler 22–34, Tempo 5730–5840.

Für den Port: Interpreter 1:1 nachbauen, Timer-Aufrufrate aus `CS:0270` (Einheit noch
UNVERIFIED, siehe Tickrate) und Registerschreibzugriffe an Nuked OPL3.

## MUS-Initialisierung `0F9E` (Einsprung 0), Abschluss `10BD` (1), Kanalpegel `10FC` (2)
- `0F9E(…, port)` (Port = Argument `[bp+0Ah]`): ohne Timer (`CS:004A` = `timer_is_installed`
  liefert 0) → Rückgabe 0. Sonst Rückruf `CS:027A` = Standard `CS:057E`, Watchdog, dann
  Dienstkette BX = 0102h mit AX = Port: antwortet ein schon geladenes MUS (BX ≠ 0102h) und
  passt der Port (oder Port 0), werden dessen Port (`0580`), Kalibrierwert (`0264` = CX) und
  Wartezeiten (`0586` = DL, `0588` = DH) übernommen. Sonst: Port ≥ 200h → `0580`;
  `timer_calibrate` (`CS:003A`) ≥ 100h → Rückgabe 0, sonst `0264` = Wert. Danach werden die
  Wartezeiten gemessen: PIT-Kanal 2 (Modus 1, Zähler FFFFh) läuft, während 100h-mal vom
  OPL-Port gelesen wird; aus der verstrichenen Taktzahl *t*: `0586 = 3F6h / t + 1`,
  `0588 = 1B9Ah / t` (Lesezugriffe je Registerschreiben, hardwareabhängig). Alle
  Schattenregister ≠ FFh werden ausgegeben (`0817`). Zum Schluss Eintrag in die Dienstkette
  (BX = 0, ES:DI = `CS:0012`, DX = `0F21`), Rückruf vom DMA-Modul erfragen (BX = 8006h; CX ≠ 0 →
  `027A` = ES:DI), Rückrufstack `CS:0262` setzen (`tdrv_set_stack`), Rückgabe FFFFh.
- `10BD`: ist `0264 ≠ 0` (dabei auf 0 gesetzt): anhalten (`0DE2`), aus der Dienstkette
  austragen, periodischen Rückruf und Stack abmelden, Rückgabe 0.
- `10FC(k, v)`: k > 0: Kanalpegel `058C[k−1]` = v (≤ 100h, k ≤ 9), Rückgabe alter Wert;
  k = 0: alle 9 Kanalpegel = v und Rückruf Funktion 6 mit CX = v, AX = FFFFh; k < 0: Rückruf
  Funktion 6 mit AX = ¬k, CX = v; v > 100h → Rückgabe des aktuellen Werts (bei k = 0: Kanal 0).

Gemessen (DOSBox-X, XP01 mit SB16-Konfiguration, `re/private/obs/musinit`): `0264 = 7`,
`0580 = 388h`, `0582 = 8`, `0586 = 3`, `0588 = 15` (also *t* zwischen 442 und 471),
Rückruf `027A` = DMA-Modul `27C8`, `2975:0210` = Laufzeitsegment von 2975 selbst.
Port: `timer_calibrate` liefert 7, die Messschleife entfällt und rechnet mit *t* = 456
(beliebiger Wert aus dem gemessenen Bereich; gespeichert werden nur `0586`/`0588`, die im Port
keine Wirkung haben).

## Eigenheiten des MUS-Moduls (nachgebildet, per Differenztest bestätigt)
- **Spurende bei gehaltener Note beendet das Stück:** Endet eine Spur (`00` oder Fehlerereignis),
  während in `B0h+k` Key-On gesetzt ist, schreibt `0868` über `07DF` den Wert ohne Key-On; der
  Vergleich „neuer < alter Wert“ hinterlässt den Übertrag, und `0B24` (`jae`) wertet ihn als
  Stückende: die übrigen Kanäle der Zeile werden nicht mehr gelesen, Wiederholung bzw. Ende
  folgen sofort. In den 12 Stücken des Spiels kommt das nicht vor.
- Einsprung 2 mit *v* > 100h liest den Kanalpegel an `058C + (k − 1)` (Index nicht verdoppelt,
  also ein unausgerichtetes Wort).
- Einsprung 14 (Vorspulen) ohne Initialisierung oder ohne Stück lässt `CS:027E = 1` stehen;
  danach landen alle Registerwerte nur noch im Schatten.
- Ohne laufende Blende und mit Blendstufe ≠ 0 schreibt jeder Timer-Aufruf die Trägerpegel aus
  Kanalpegel und Notenpegel neu (`0C5E`), ohne die Blendstufe zu berücksichtigen.
- `psm_link_module` lässt DS auf dem 2975-Segment, wenn Importe kopiert wurden; `psm_mus_init`
  speichert das als „eingebunden“-Kennung in `CS:0210`.

## Port-Stand
MUS vollständig portiert (`src/engine/psm_mus.cpp`, `src/engine/m2975.cpp`), Test
`tests/re/test_mus_vs_original.py`. Treiber-API des Timers portiert
(`core::VirtualPit`). Offen: Ausgabe über Nuked OPL3, Laden in `sys_init`, DMA-Module.

## Port-Plan (Stand 2026-11-25)
1. (erledigt) Prüfstand: OPL-Schreibzugriffe (388h/389h) als Liste mitschreiben und vergleichen,
   PIT-Kanal 2 und Port 61h für die Messschleife nachbilden; MUS über die Original-Routinen
   (`psm_mus_init`, `psm_link_module`) in den Speicher des Prüfstands laden.
2. (erledigt) XP01-Seite: `2975` (Einbinden/Stubs, Dienstkette `0006`), Treiber-API des Timers
   (`29C8:10EE/11BE`, `166D`) auf dem virtuellen PIT ([timer.md](timer.md#treiber-api-soundmodule-aus-psmdrvdat)).
   `1059`/`15CC` erst mit den Modulen, die sie nutzen (DTC/SND).
3. (erledigt) MUS-Modul vollständig (Einsprünge 0–14, Timer-Handler `0A71`, Ereignisse `0890`,
   Registerschreiben `07DF/07EC/0817`) → OPL-Senke mit Zeitstempel (virtuelle PIT-Zeit).
4. (erledigt) Ausgabe: SDL3-Audiostrom, Nuked OPL3 im Takt der virtuellen Zeit (s. „Ausgabe im Port“).
   MUS wird in `sys_init` geladen; DMA übergangen bis Schritt 5.
5. DMA-Modul 3 (Samples, MDH, Mischer), danach Module 1/2/4; DTC-Erkennung durch die
   Kartenwahl der Konfiguration ersetzen.

## Ausgabe im Port (keine Originalfunktion)
- `core::OplOut`: Nuked OPL3 mit 49 716 Hz (Chiptakt 14,318 MHz / 288). Probe *n* liegt bei
  PIT-Takt *n* · 1 193 182 / 49 716; ein Registerschreiben zum virtuellen Zeitpunkt *t* (IRQ-Zeit
  des MUS-Rückrufs) wirkt ab der ersten Probe ≥ *t*. Port `+2` = zweite Registerbank.
- `core::Machine` rendert an jeder Bildgrenze bis zu dieser Zeit; die Tonfolge ist damit eine
  reine Funktion der Eingaben (reproduzierbar, `bifi2 … --shot X --frame N --wav Y`).
- Frontend: SDL3-Audiostrom 49 716 Hz Stereo, SDL setzt auf die Geräterate um. Bildtakt und
  Gerätetakt laufen auseinander; die Abspielgeschwindigkeit folgt dem Füllstand (Ziel 50 ms)
  in ±0,5 %, bei mehr als 300 ms Rückstau wird verworfen.
- Digitale Ausgabe (DMA-Modul 3 auf der nachgebildeten SB16): die Blöcke, die die Karte per
  DMA holt, werden mit ihrer Startzeit zur FM-Ausgabe gemischt (`core::PcmOut`, Einzelheiten
  in [pchw.md](pchw.md#einbindung-ins-spiel)).

## Dienstkette `2975:0006` (Nachrichten zwischen den Modulen)
Jedes Modul trägt sich mit BX = 0 (ES:DI = eigener Knoten, DX = Handler) ein; andere
Nachrichten laufen die Kette entlang, jeder Handler reicht Unbekanntes weiter (`ljmp cs:[14]`).
| BX | Sender → Empfänger | Bedeutung (Beleg) |
|---|---|---|
| `0101`/`0102` | MUS-Init → MUS | Port/Wartezeiten eines schon geladenen MUS erfragen (`MUS 0F2D`) |
| `0103` (AL ≠ 0, DX = Port) | ? → MUS | MUS auf 8 Kanäle (0–7) begrenzen (`MUS 0F6E…0F92`); Sender UNVERIFIED |
| `0103`/`0105` (AL = 0) | MUS → ? | beim Stückstart Kanal 8 zurückfordern (`MUS 0CDB`) |
| `8006` | MUS-Init → DMA | Rückruf erfragen; Antwort CX ≠ 0, ES:DI = Rückruf (`DMA3 1D64…1D7D`) |
| `8009` | DMA-Init → MUS | Rückruf `CS:027A` = ES:DI setzen (`DMA3 11E9`, `MUS 0F62`) |
| `800A` | DMA-Ende → MUS | Rückruf auf Standard `CS:057E` (`DMA3 12A9`, `MUS 0F54`) |

## DMA-Modul als Musik-Rückruf: Sample-Teil „MDH“
Analysiert an PSMDRV-Eintrag 3 (Listing lokal `re/private/asm/psmdrv/dma3.asm`); die
Module 1/2/4 haben dieselben Einsprünge an verschobenen Adressen (Unterschiede siehe
„Ausgabe der DMA-Module“). Rückruf `DMA3 27C8`: `jmp cs:[bx + 27CD]` mit der MUS-Funktion in BX:
0 → `27D5` (Stimmen stoppen), 2 → `27D9` (Start: MDH-Kopf auswerten, liefert 1),
4 → `27F2` (Ereignisse lesen, liefert Wartezeit), 6 → `28B5` (Blendstufe CX übernehmen).
Die Wartezeit zählt MUS in **Zeilen** herunter (`CS:0278`, siehe Timer-Handler Schritt 2).

DMA-Einsprung 21 (`2A9A`, von `snd_play_music`) merkt sich nur die Zeiger: MDH-Block
(`26B4`, geprüft: Wörter `"MD"`, 0x0048 = `"MDH\0"`), Sampletabelle
(`26B0`, die 8 far Zeiger aus dem Stückkopf `+14`), Samplezahl 1–8 geprüft.

MDH-Kopf (`29B6…2A78`): `+06` Wort Offset der Ereignisse, `+08` Wort Anzahl *n*, ab
`+0A` *n* Einträge zu 8 Byte: `+0` (nicht gelesen), `+1` Byte → `1A67[Stimme]`
(Werte F0/D2/B4/96 = **Priorität** bei Überlast, siehe Ausgabe), `+2` Wort Sample-Platz (0–7 in der
Sampletabelle), `+4` 4 Byte Lautstärkestufen (z. B. 25/50/75/100). Jeder Eintrag bekommt
eine eigene Stimme ab `CS:1A64`.

Ereignisbytes (`27F2`), gelesen bis eine Wartezeit entsteht:
| Byte | Bedeutung |
|---|---|
| `00sss ll` (0x00–0x1F) | Sample *sss* mit Stufe *ll* auslösen: Lautstärke = Stufe · Blendfaktor `2692` >> 8 << `CS:0284`, Stimme starten (`2978`: Länge aus Sample `+06`, Daten ab `+0A`) |
| `0x20 0x00` | Ende (Stimmen stoppen, keine weitere Wartezeit) |
| `01xxxxxx` | 1 Zeile warten, danach `xxxxxx` als Ereignis wie oben |
| `10xxxxxx` | 2·x Zeilen warten |
| `11xxxxxx yy` | `x·256 + yy` Zeilen warten |
Ist beim Aufruf AL (= MUS `027E`, Vorspulen) ≠ 0, werden Auslösungen übersprungen.
**Geprüft** (`tools/extract/plx.py`, alle 12 Stücke): jeder Block endet genau mit
`20 00`, alle Sample-Nummern < *n*, Endzeile = Länge der PLX-Spuren (8 Stücke exakt,
4 Stücke 1–3 Zeilen früher).

## Samples „SM8“ und Mischer (DMA3)
SM8 (PSMP2L Tabelle A; Belege `DMA3 2479…2583`, `1E11…1F68`):
```
+00 "SM8\0"
+04 int16  Lautstärke: 0x100 → Standard CS:1D28 (= 0x80); ≤ 0 → Direktausgabe ohne Mischen
           (`24D2` → `0843`, bei < 0 ist +0A eine lineare Adresse); sonst fest 0x100
           (`253A…2547`, per Differenztest bestätigt)
+06 uint16 Anzahl Samplebytes (= Größe − 10; an allen 78 Einträgen geprüft, +04 überall 0x100)
+08 uint16 Periode p in Einheiten von 1/1 192 800 s (Abtastrate = 1 192 800 / p;
           Werte 0x35…0xF0 ⇒ ca. 5–22,5 kHz)
+0A uint8[] Samples, vorzeichenlos (0x80 = Ruhe)
```
Mischer `1D83` (je Puffer 0x80 Ausgabewerte): Mischpuffer `CS:1420` (16 Bit, 2 Kanäle
verschachtelt, Abstand 4 Byte; Stimme mit Bit 1 im Index → zweiter Kanal; Zuordnung
links/rechts UNVERIFIED), Stimmen über Handler `1B26[v]` (`1E0B` = leer, `1E11` = spielen).
- Ausgaberate `CS:06A0` in Hz (mindestens 0x2B11 = 11025; Wahl abhängig von der Karte,
  UNVERIFIED); `CS:069E:069C` = 1 192 800 / Rate als 16.16-Festkomma.
- Schritt je Ausgabewert = `(069E:069C) / p` (16.16). Sample langsamer als Ausgabe
  (`069E < p`): Phasenakku, neues Byte bei Übertrag, sonst letzter Wert wiederholt
  (Halteglied, keine Interpolation). Verhältnis 1…2: ein Byte je Ausgabe, bei Übertrag ein
  zusätzliches übersprungen. Verhältnis ≥ 2: Schritt fest 0xFFFF (≈ 2), d. h. solche
  Samples spielen zu tief – Original-Verhalten (`1EB1…1F0A`), so nachbilden.
- Mischwert = `((s − 0x80) · Lautstärke) >> 8` (vorzeichenbehaftet, `imul`), aufaddiert.
- Wiederholungen: `1CA6[v]` (Geräusch: Argument + 1); am Sampleende Neustart ab `+0A`,
  bis der Zähler 0 ist.
Geräusch (`snd_play_sfx` → DMA-Einsprung 17, `2479`): freie Stimme reihum ab `CS:1620`
bis `CS:1622` suchen (Stimme frei = Handler `1E0B`); keine frei → die Stimme an der
Startposition wird übernommen (`2516`). Nur eine Stimme (`CS:1622 = 2`) und keine
Mischausgabe → Direktausgabe. Portiert, Belege: [dma.md](dma.md#portstand).

## Geräusch-Slots (`1EC8`, per `tests/re/test_m1ec8_vs_original.py` bestätigt)
- 48 far Zeiger ab `DS:1F4A`. Slots 0–14 global (`1EC8:01CC global_samples_load`, beim
  Start), 15–46 je Raum (`1EC8:00FA room_samples_load(raum)`, Raum 1–39): Bit `slot − 15`
  der Raummaske `3336:0000 + 4·raum` (uint32). Slot 47 bräuchte Bit 32 – die 32-Bit-
  Verschiebung (`1000:0290`) liefert dafür 0, er wird **nie** geladen. Bereits belegte
  Slots bleiben; `1EC8:0187` gibt 15–47 frei.
- Sample-Nummer je Slot: Byte `3336:00A0 + slot`; geladen aus PSMP2L-Tabelle A mit Index
  `nummer + 2` (`p2l_get_a`), im Entwicklermodus (`DS:1F38` Bit 8000) aus
  `SMP\BFnn.SMP` (`DS:17D6`, fehlt die Datei: NULL).
- Ohne digitale Ausgabe (`DS:02B0 = 0`) bleiben alle Slots NULL.

## Ausgabe der DMA-Module
| | Modul 1 | Modul 2 | Modul 3 | Modul 4 |
|---|---|---|---|---|
| Kartentyp `1D22` | 0, 5 (SB 1.x, kompatibel) | 3 (SB 16 mono) | 4 (SB 16 stereo) | 1, 2 (SB 2.0, Pro) |
| Rate | Zeitkonstante `CS:04A0` (DSP 40h) | wie 1 | Hz `CS:06A0` (DSP 41h) | wie 1 |
| Standardrate | tc 0xD0 → 20 833 Hz | wie 1 | 22 050 Hz | wie 1 |
| Kanäle | mono | mono | stereo | mono |
| DSP-Ausgabe | 14h (Einzelblock) | 1Ch/48h (Auto-Init) | C6h (8 Bit, Auto-Init) | 1Ch/48h |
Belege: Musterabgleich der Module (DSP-Befehle, Mischschritt `inc di` vs. `add di, 4`,
Voreinstellungen im Modulabbild); Kartenzuordnung über die Sprungtabelle in `sys_init`.
Abgleich Befehl für Befehl und Port der Module 1/2/4: [dma.md](dma.md#module-1-2-4-abgleich-mit-modul-3-2026-12-01).

- **Qualität** (Einsprung 24, `DMA3 132D`, `DMA1 0FFD`): *q* in % (≥ 100 = Maximum),
  liefert die alte. Modul 3: Rate = 11025 + 11025·q/100 (Sprünge kurz unterhalb von
  Vielfachen von 256 an vier Stellen auf das nächste Vielfache gerundet, `1372…13A8`).
  Module 1/2/4: tc = 0x90 + 64·q/100, Rate = 1 000 000 / (256 − tc). `sys_init` setzt
  nur für Kartentyp 0 q = 70 → tc 0xBC = 14 706 Hz.
  Periode für den Mischer: Modul 3 `1 192 800 / Rate`, Module 1/2/4 `(256 − tc)·11928/10000`
  (gleiche Einheit 1/1 192 800 s).
- **Geräuschlautstärke** (Einsprung 22, `DMA3 23E1`): `CS:1D28 = v << CS:0284`
  (1…0x2000), `sys_init`: v = 0x50. Gilt für Samples mit `+04 = 0x100` (alle).
- **Ausgabe** (`DMA3 06CE`): Mischpuffer 16 Bit + 0x80, auf 0…255 begrenzt, als 8 Bit
  vorzeichenlos in den Doppelpuffer (`068C ^= 0690`); 0x80 Ausgabewerte je Stimme und
  Durchlauf (Modul 3: 0x80 Stereo-Paare = 0x100 Byte). Ohne aktive Stimme Stille (0x80).
- **Überlast** (`DMA3 1FBA…2032`): Kommt der nächste Puffer-Interrupt, bevor das
  Mischen fertig ist, wird gezählt; nach 32 Überläufen Rate −1000 Hz (Low-Byte gelöscht,
  min. 11025, `074E`) und Zähler auf 16; ist die Rate schon minimal, wird die
  Musik-Stimme mit der kleinsten Priorität (MDH `+1`) abgeschaltet. Hängt von der CPU ab –
  im Port nicht nachbilden (Option), Abweichung dokumentiert.

## Auswahl der Treiber (`sys_init`)
Ablauf `XP01 1104:01AF…030E` (Felder von PSMCFG4.DAT: [../STRUCTURES.md](../STRUCTURES.md#konfigurationsdatei-psmcfg4dat-36-byte)):
1. `timer_init`; DTC-Modul (PSMDRV 0) mit `psm_dtc_init` laden, sonst Abbruch (`DS:0733`).
   DTC-Einsprung 11 (`2975:0343`) ≤ 0xFF → `DS:02AE = 1` (Bedeutung UNVERIFIED); danach
   wird das DTC-Modul wieder entladen (`psm_dtc_shutdown`, Speicher frei).
2. Timer: Grundrate 2386, Rückrufstack, Zählerblock (siehe [timer.md](timer.md)).
3. War `02AE > 0`: `1D16 = 1` → MUS (PSMDRV 5) mit Port `1D18`, Fehler → Abbruch
   (`DS:075E`); `DS:02AC = 1`.
4. `1D1A = 1` → DMA-Modul nach Kartentyp `1D22` (Sprungtabelle `1104:0612`):

   | `1D22` | 0 | 1 | 2 | 3 | 4 | 5 | sonst |
   |---|---|---|---|---|---|---|---|
   | PSMDRV-Eintrag | 1 | 4 | 4 | 2 | 3 | 1 | Abbruch `DS:070A` |

   `psm_dma_init(modul, 1D1C, 7, 1, 6)` (Bedeutung der Konstanten UNVERIFIED), Fehler →
   Abbruch (`DS:07DC`). Bei `1D22 = 0` zusätzlich DMA-Einsprung 24 mit 0x46, dann für alle
   Einsprung 22 mit 0x50; `DS:02B0 = 1` (digitale Ausgabe aktiv).
   Kartentyp-Kodierung, belegt in PSMCFG4.EXE (Anzeige der gewählten Karte,
   image-relativ `0000:0A96…0B3C`, Sprungtabelle `CS:05CC` mit CS = 0050): Musik aus
   (`DS:14AA = 0`) → „keine Karte“; Digital aus (`DS:14AE ≠ 1`) → AdLib; sonst nach
   `DS:14B6` = 0 SB 1.x, 1 SB 2.0, 2 SB Pro, 3 SB 16 mono, 4 SB 16 stereo,
   5 SB-kompatibel (> 5: nichts). Die Wörter `14AA…14B6` entsprechen in Reihenfolge und
   Bedeutung `1D16…1D22` in XP01 (Gleichsetzung über die Dateiposition UNVERIFIED).
   Damit: SB 1.x/kompatibel → Modul 1, SB 2.0/Pro → Modul 4, SB 16 mono → Modul 2,
   SB 16 stereo → Modul 3.

## Offen
- Teilnehmer der Dienstkette `2975:0006`; Rückruf-Ziel in XP01, Prüfung des Formats an echten Stücken aus PSMP2L.
- DMA-Module (Mischung digitaler Samples, Kartentypen), DTC-Modul (Timer),
  Geräusche (`snd_play_sfx` → SND/DMA?).
- DMA-Einsprung 18 und übrige; Stereo-Zuordnung
  links/rechts in Modul 3; Messungen im Original.
