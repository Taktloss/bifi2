# DMA-Modul 3 (PSMDRV-Eintrag 3, „DMA 1.02“, SB 16 stereo)

Listing lokal: `re/private/asm/psmdrv/dma3.asm` (Ladebasis 1000:0000 = Modul-Offset).
Adressen hier: `DMA3 OOOO` = Offset im Modulsegment (nach dem Einbinden steht der Kopf bei
seg:0000). Mischer und MDH-Ereignisse: [sound.md](sound.md#samples-sm8-und-mischer-dma3).

## Kopf und Einsprünge
Kopf `"DMA\0"`, Version 0x102, 25 Einsprünge, 4 Importe (`CS:004A…0056`): `2975:0006`
(Dienstkette), `29C8:184F` (`timer_calibrate`), `29C8:1958` (`timer_is_installed`),
`29C8:1965` (`timer_watchdog`). Stubkopf in XP01 `2975:03D2`, Stub *i* bei `2975:03DC + 5·i`,
Modulsegment nach dem Einbinden in `2975:03D0`.

Vom Spiel benutzt (alle `lcall 1975:xxxx` in XP01 durchsucht):
| Stub | Einsprung | DMA3 | Aufrufer / Bedeutung |
|---|---|---|---|
| `2975:0469` | – | – | `psm_dma_init(modul, port, 7, dma, stimmen)`: `psm_dma_shutdown`, einbinden, Einsprung 0 mit den 6 Wörtern; Ergebnis 0 → wieder austragen |
| `2975:050B` | 2 | `1240` | `psm_dma_shutdown` (nur wenn `2975:03D0 ≠ 0`), danach austragen |
| `03DC` | 0 | `0FBE` | Initialisierung (s. u.) |
| `0431` | 17 | `2479` | Geräusch abspielen (`snd_play_sfx`) |
| `0436` | 18 | `25CB` | Geräusche stoppen (Argument 0/1, Bedeutung offen) |
| `0445` | 21 | `2A9A` | Sample-Teil des Musikstücks (MDH, Sampletabelle) |
| `044A` | 22 | `23E1` | Geräuschlautstärke, liefert die alte |
| `0454` | 24 | `132D` | Qualität in % (nur Kartentyp 0) |
Dazu: Rückruf für MUS `27C8` (über Dienstkette `8009`), Dienstknoten `CS:0012` mit Handler
`20A6`, IRQ-Handler `0A49`. Die übrigen Einsprünge (1, 3–16, 19, 20, 23) ruft XP01 nie auf.

## Initialisierung `0FBE` (Einsprung 0)
Argumente (bp+6 …): Modul (far), Port (`DS:1D1C`, 0x220), 7, DMA-Kanal (1), Stimmen (6).
Das Argument 7 liest `0FBE…123A` nicht (IRQ wird gesucht).
1. `timer_is_installed` = 0 → Ergebnis 0. Läuft schon ein DMA (`CS:027A ≠ 0`): erst `1240`.
2. DMA-Kanal > 3 → 0. `CS:06A3` = Kanal, `CS:06C8` = 1 << Kanal (TC-Bit im Statusregister 08h),
   `CS:06A2` = Seitenregister des Kanals aus Tabelle `CS:06A5` (87h, 83h, 81h, 82h).
3. `timer_watchdog`; Dienstkette `BX = 0202h` mit AX = Port: Antwortet ein anderes DMA-Modul
   (BX ≠ 0202h danach), werden dessen Port (AX) und IRQ-Maske (CX → `CS:027A`) übernommen
   und Schritt 4–6 entfallen (Port 0 = beliebig, sonst muss er passen, sonst Ergebnis 0).
   Sonst Port nur übernehmen, wenn ≥ 200h und durch 16 teilbar: `CS:0260` = Port | 0Ch
   (DSP-Schreib-/Statusport 2xCh; 2xAh, 2xEh, 2x6h relativ dazu).
4. `timer_calibrate` ≥ 80h → 0, sonst nach `CS:027A`.
5. DSP-Reset: PIT-Kanal 2 als Wartezeit (`out 43h, B2h/A2h`, Port 61h), `out 2x6h, 1`, warten
   bis Kanal 2 abgelaufen oder 100 Durchläufe, `out 2x6h, 0`; dann bis zu 1000 Runden
   (Kanal 2, Zählwert C8h): Bit 7 von 2xEh gesetzt und 2xAh = AAh → weiter, sonst Ergebnis 0.
   Warten auf Schreibbereitschaft (2xCh Bit 7 = 0, 1000h Runden), `D1h` (Lautsprecher an).
6. IRQ suchen (`0D73`), nur wenn `CS:0276:0278` (alter Vektor) leer: Vektoren 0Ah, 0Bh,
   0Dh, 0Fh, 71h–74h, 77h (IRQ 2, 3, 5, 7, 9–12, 15) per INT 21h/35h sichern und auf
   `0D14…0D4F` umlegen, PIC-Masken für diese IRQs frei (`and 6153h`), bis zu 5 Versuche:
   DSP-Befehl `F2h` (IRQ auslösen), dann 5 BIOS-Ticks (`0040:006C`) auf einen Treffer
   (`CS:0D12` = Bitmaske des IRQs) warten; ein Treffer muss 2 Ticks stabil und genau ein Bit
   sein. Ergebnis: `CS:027E` = Bitmaske, `CS:027C` = IRQ-Nummer; Masken und Vektoren zurück.
   Kein IRQ (`027E = 0`) → Ergebnis 0. Dann `0F29`: Vektor des IRQs sichern
   (`CS:0276`) und auf `0A49` setzen, PIC-Maske des IRQs frei (alte Masken `CS:0280`);
   `CS:26C0 = 0`, `0A2F`.
7. Dienstknoten `CS:0012` mit Handler `1D2C` eintragen (BX = 0).
8. Mischerzustand: Stimmen = Argument begrenzt auf 1…8, `CS:1A62/1A64` = n + 1,
   `CS:1622` = 2·n; Prioritätstabelle `1A66` (`01FE / 2n` absteigend, `1A67 = FFh`);
   Mischpuffer `CS:162E` (200h Byte) = 0, DMA-Puffer `CS:028A` (200h Byte) = 80h.
9. DMA-Puffer: linear `CS·16 + 028A`; liegt er näher als 200h an einer 64-KiB-Grenze,
   wird `CS:048A` benutzt (Stapel des IRQ-Handlers `CS:068A` dann `048A`). `CS:068C/068E`
   = Pufferhälfte, `CS:0690` = XOR-Wert zum Hälftenwechsel (Puffer ^ (Puffer + 100h)),
   `CS:0698/069A` = lineare Adresse (16 Bit + Seite).
10. `CS:1A34 = 1`; Dienstkette `0209h` (AX = Port, ES:DI = `27C8`) und `8009h` (MUS-Rückruf
    auf `27C8`), siehe [sound.md](sound.md#dienstkette-29750006-nachrichten-zwischen-den-modulen).
11. SB16-Mixer: für 8 Register (Indizes `CS:06A9`: 32h–35h, 44h–47h) Index nach 2x4h,
    alten Wert von 2x5h nach `CS:06B3 + k` lesen, neuen Wert `CS:06BD + k` schreiben:
    D0h D0h F8h F8h 80h 90h 90h 80h (nach SB16-Registerbelegung: Voice L/R, MIDI L/R,
    Höhen L/R, Bässe L/R).
12. `CS:1D28 = 80h` (Geräuschlautstärke). Ergebnis AH = 1, AL = IRQ (oder 0).

## Abschluss `1240` (Einsprung 2)
`timer_watchdog`; `CS:027A` = 0 (war es schon 0: fertig). `0A2F`, Ausgabe beenden
(`0BD3` bis 0, sonst `0C99`), DMA-Kanal maskieren (`out 0Ah`), Modus 48h, Mixer-Register
zurück (`CS:06B3`), IRQ-Vektor und PIC-Masken zurück (`0F73`), Dienstkette `020Ah`,
`800Ah`, Knoten austragen (BX = 1).

## Ausgabe (Puffer-Interrupt `0A49`)
Zwei Betriebsarten:
- **Mischen** (Auto-Init, `090A…0A23`): DMA Modus 58h (Auto-Init, lesen), Adresse
  `CS:0698`, Länge 1FFh (512 Byte), DSP `41h` Rate `CS:06A0` (Hz, high/low), `C6h` (8 Bit,
  Auto-Init, FIFO), Modus `20h` (Stereo, vorzeichenlos), Länge FFh+1 = 256 Byte je IRQ.
  Je IRQ mischt `1FBA` die nächste Hälfte (`06CE`: 16-Bit-Summen + 80h, auf 0…255 begrenzt).
  Stopp: DSP `DAh` (Auto-Init beenden).
- **Direkt** (`0843…0908`, `078B`): ein Sample ohne Mischen, DMA Modus 48h (Einzel), DSP
  `40h` Zeitkonstante, `14h` Länge (8 Bit Einzelblock); Teilblöcke über 64-KiB-Grenzen.
  Für SM8 mit Lautstärke ≤ 0 (in den Spieldaten nicht vorhanden, alle `+04 = 0x100`).

IRQ-Handler `0A49`: bei `CS:06CB ≠ 0` Statusregister 08h auf das TC-Bit prüfen; DSP-IRQ
quittieren (`in 2xEh`), EOI an PIC (bei IRQ ≥ 8 auch Slave); dann nach `CS:1A36`:
< 0 → Mischen (verschachtelt: `CS:0696` zählt, ein Aufruf während des Mischens setzt nur
`CS:1A37` = Überlast, siehe [sound.md](sound.md#ausgabe-der-dma-module)); 0 → Ende
der Direktausgabe (Rückruf `CS:1A3C`); > 0 → nächster Teilblock der Direktausgabe.

## Portstand
- **Portiert** (`engine/psm_dma.cpp`, `// orig: DMA3 XXXX`):
  - Einrichten/Abschluss: `0FBE` samt IRQ-Suche `0D73`, DSP-Reset `1058–10ED`, `0F29/0F73`,
    `0A2F`, `0BD3/0C4F`, `0BFF`, `0C99`, `1240`, Dienstknoten `1D2C`, ISRs `0D14…0D4F`.
  - Ausgabe: Puffer-IRQ `0A49` (mit `0B11`, `0B27`, `0B46…0BD2`), Mischstart `090A`,
    Ausgabe `06CE`/`071E`, Rate `074E`/`076A`, Direktausgabe `0843`/`078B`, Mischer `1D83`
    mit Stimmen `1E0B`/`1E11`, `1FBA`, `2034`, `25AE`.
  - Einsprünge 17 `2479` (`2490`, `24B6`), 18 `25CB`, 21 `2A9A`, 22 `23E1`, 24 `132D`.
  - MUS-Rückruf `27C8` mit `27D5`, `27D9`/`29B6`, `27F2` (`2971`, `2978`, `29B0`), `28B5`/`2932`, `28F4`.
  - 2975-Seite `psm_dma_init` (`2975:0469`), `psm_dma_shutdown` (`2975:050B`), Stubs
    `2975:03DC + 5·i`. Hardware: [pchw.md](pchw.md).
- **Nicht portiert** (vom Spiel nicht erreichbar, im Port als Fehler gemeldet): Einsprünge 1,
  3–16, 19, 20, 23; Stimme `1F69` (Datenstrom über Rückruf `CS:1A44`, nur nach Einsprung
  `2186`); Dienstknoten-Tabelle `20A6` (Antwort auf `0209h`/`8006h` an andere Module).
- **Nachgebildete Eigenheiten** (per Differenztest bestätigt):
  - Die IRQ-Suche setzt nur CL = 5; CH bleibt aus der Warteschleife FFh (Zähler FF05h).
  - `0BFF` vergleicht stets den Zustand von Stimme 0 (`CS:1B26`) statt der gezählten Stimme.
  - `1E11`, langsamer Zweig: Am Ende eines wiederholten Samples (`1E9C je 1EE7` vor
    `dec cx`) wird nach dem Neustart ein Wert mehr gemischt (0x81 statt 0x80). Der letzte
    landet hinter dem Mischpuffer, also bei `CS:1620/1622`, der Weiterzählung der
    Geräuschstimmen.
  - Einsprung 17: Lautstärke = `CS:1D28`, wenn SM8 `+04 = 100h`, **sonst 100h** (nicht
    der Wert aus `+04`); `+04 ≤ 0` → Direktausgabe.
  - Überlast `2002…2029` (nicht erreichbar, s. u.): Der gefundene Index liegt in DX, das
    Schreiben geht aber über BX (nach der Schleife −2), also auf `CS:1A64`.
- **Abweichungen** (keine Originalfunktion):
  - Der IRQ-Handler schaltet im Original auf den Modulstapel `CS:068A`
    (SS:SP in `CS:0692`). Der Port schreibt diesen Stapel nicht, der Test lässt
    `CS:0660…0689` und `0692…0695` aus.
  - Warteschleifen auf einen IRQ (`2590…25A4`, `2A88…2A91`: Ausgabe läuft aus) lassen im
    Port virtuelle Zeit vergehen (`cpu_spin`).
  - Überlast (ein weiterer Puffer-IRQ während des Mischens: `0AF6`, `1DFB`, `1FDF`,
    `1FEB…2032`, `074E`) entsteht im Port nicht, weil das Mischen keine virtuelle Zeit
    verbraucht und die PIC keine verschachtelten Unterbrechungen zustellt. Der Code ist
    portiert, aber nicht getestet.
  - Abstürze des Originals sind als Fehler gemeldet. In den Spieldaten kommen sie nicht vor:
    Periode 0 (`1EA9`, `ret` ohne `pop bx`), MDH-Ereignis 21h–3Fh bzw. 20h mit Argument
    ≥ 1 (`28B2 → 29B0`, `ret` auf das gesicherte BP).
- **Differenztest** `tests/re/test_dma_vs_original.py`: 63 Fälle, 0 Abweichungen. Verglichen
  werden Speicher, Rückgaben und jeder Portzugriff samt jeder Unterbrechung. Testschritt
  `HWTIME`: Gerätezeit vorstellen, IRQs an den Blockenden auf oberster Ebene.
  - Einrichten: Ladeadressen, DMA-Kanäle, Stimmen, Ports ohne Karte, zweifach, MUS vor DMA.
  - Geräusche: echte SM8 aus PSMP2L Tabelle A, Wiederholungen, mehr Geräusche als
    Stimmen, Stopp, Lautstärke.
  - Qualität: alle Prozentwerte, Samples mit Verhältnis ≥ 2.
  - Musik: echte Stücke aus Tabelle C mit Samples und MUS-Takten (Rückruf `27C8`),
    Vorspulen bis zum Endebefehl, Blende je Sample und für alle, fehlende Samples,
    PLX ohne Sample-Teil.
  - Direktausgabe: eine Stimme, Lautstärke 0/negativ, Periode > FFh, über eine
    64-KiB-Grenze, im Wechsel mit dem Mischen.
  - Abdeckung der Originalbefehle in den Ausgaberoutinen ≈ 90 %. Es fehlen nur die oben
    genannten, nicht erreichbaren Pfade, außerdem IRQ ≥ 8 (`0A79`), DSP-Zeitüberschreitungen
    (`0837`, `0A24`) und lange MDH-Wartezeiten `11xxxxxx` (`282D`, in keinem Stück
    vorhanden).

## Folgerungen für den Port (Plan)
Nach der Entscheidung „1:1 auf dem Modulspeicher, Differenztest mit Speicher und
Portzugriffen“ braucht der Port nachgebildete Hardware, die sich wie die echte verhält:
- **SB16-DSP**: Reset/AAh, Schreibbereitschaft, `D1h`, `F2h` (IRQ sofort), `40h/41h`, `14h`,
  `C6h`/`20h`, `DAh`, IRQ-Quittung 2xEh; Mixer 2x4h/2x5h (Register lesen/schreiben).
- **8237-DMA** Kanal 0–3 (Maske 0Ah, Modus 0Bh, Flipflop 0Ch, Adresse/Zähler, Seite,
  Status 08h mit TC-Bits) – liest die Bytes aus dem DOS-Speicher.
- **PIC** (Masken 21h/A1h, EOI) und Interruptvektoren im DOS-Speicher (INT 21h/25h, 35h);
  ein IRQ ruft den eingetragenen Handler (portiert: `0A49`, `0D14…0D4F`).
- **PIT-Kanal 2 / Port 61h** für die Reset-Wartezeit (wie im MUS-Prüfstand).
- Zeit: IRQs der Karte als Ereignisse in virtueller Zeit (alle 128 Stereo-Abtastwerte bei
  `CS:06A0` Hz); die Ausgabe des Puffers geht mit Zeitstempel an die Tonausgabe.
- Warteschleifen auf BIOS-Ticks (IRQ-Suche) verbrauchen virtuelle Zeit wie andere
  Warteschleifen (`Machine::spend_cpu`).

## Module 1, 2, 4 (Abgleich mit Modul 3, 2026-12-01)
Listings `re/private/asm/psmdrv/dma{1,2,4}.asm`. Werkzeug `tools/re/modmap.py A.asm B.asm`:
- Es richtet die Befehlsfolgen mit normalisierten Konstanten aus und ordnet über gleiche
  Befehle jeden Offset von A einem Offset in B zu (Mehrheit, Gegenstimmen werden gelistet).
- Es listet abweichende Blöcke (`--code`) und gibt die Offsettabelle aus (`--table`).

| | Modul 1 | Modul 2 | Modul 4 |
|---|---|---|---|
| Befehle (Modul 3: 4096) | 3741 | 3918 | 3936 |
| davon gleich wie in Modul 3 | 3624 | 3786 | 3731 |
| abweichende Blöcke | 56 | 36 | 48 |

„Widersprüche“ der Zuordnung sind Werte, keine Adressen (100h, 200h, 3E8h, 2000h, 2B11h).
Außerdem vertauscht Modul 2 an `0738/073E` zwei Befehle gegenüber Modul 3 `0943/0949`. Die
Mehrheit der Fundstellen ergibt `06C5→04C4`, `06C6→04C5` und `26B6→2326`.

### Modul 2 (SB 16 mono) gegenüber Modul 3
Alles Übrige ist befehlsgleich, die Offsets sind verschoben.
- **Rate als Zeitkonstante** (Byte `CS:04A0`, Standard D0h) statt Hz-Wort `CS:06A0`:
  - Absenken bei Überlast (`054C…0567` statt `074E…0772`): Bei tc = 90h bleibt es beim
    Minimum, sonst tc − 1, aus C8h wird C7h. Die Periode für den Mischer ist
    (256 − tc)·10000h/2710h.
  - Qualität (Einsprung 24, `10F8…1167`): tc = 90h + 40h·q/100, wobei C8h übersprungen
    wird (C7h). Bei gleicher tc gibt es keine Änderung.
- **Ausgabestart** (`07A9…07FA`):
  1. DSP `40h` mit der Zeitkonstante.
  2. `48h` mit der Blocklänge 7Fh/00h (80h Byte).
  3. `1Ch` (8 Bit, Auto-Init).

  Modul 3 schickt stattdessen `41h` mit der Rate (Hz, High-Byte zuerst) und `C6h 20h` mit der
  Länge FFh/01h. Die Wartezeit auf DSP-Bereitschaft ist 1000h statt 0 (= 10000h).
- **Mono:** 40h Ausgabewerte je Durchlauf (`0543` statt 80h).
  - Puffergröße und Zeiger `0FAA` +80h statt +100h.
  - Mischpuffer fest `CS:11A0` (`1A36`) statt `1420 + (bx & 2)` (Kanalwahl).
  - Mischschritt 2 Byte (`inc di; inc di`) statt 4 (`1AD7`, `1B12`, `1B47`, `1BF9`).
  - Mischlänge `1A14` 80h statt 100h.
  - Direktausgabe `078B` mit FFh statt 1FFh.
- Kopf: Version, Einsprungtabelle (Daten, Offsets verschoben).

### Module 4 (SB 2.0/Pro) und 1 (SB 1.x/kompatibel), Übersicht
- **Modul 4** wie Modul 2 (Zeitkonstante, `48h`/`1Ch`, mono), zusätzlich:
  - Initialisierung `0FFE…1030`: DSP-Version abfragen (`E1h` → `CS:04B3`/`04B2`).
    Ist die Hauptversion kleiner als 3, wird `CS:0284 = 0` gesetzt und der Mixer
    übersprungen.
  - Mixer der SB Pro (`103A…106B`): Register 04h, 26h und 0Eh werden gesichert
    (`CS:04A9…04AB`) und neu gesetzt (AAh, CEh, 20h). Beim Abschluss (`10C6…10F0`) werden
    sie wiederhergestellt. Modul 3 sichert stattdessen 8 SB16-Register aus der Tabelle
    `CS:06A9`.
  - DSP-Hilfen `0D90…0DC0` (Lesen mit Wartezeit, Warten auf AAh).
  - UNVERIFIED: Bedeutung von Register 26h/0Eh im Einzelnen (Ausgangsfilter/Stereo der
    SB Pro).
- **Modul 1** gibt Einzelblöcke aus (`14h`, kein Auto-Init). Abgleich mit Modul 4
  (`modmap.py dma4.asm dma1.asm`: 3650 von 3741 Befehlen gleich, 39 Blöcke), siehe unten.

### Modul 1 (SB 1.x) gegenüber Modul 4
Wie Modul 4 mono mit Zeitkonstante; die Zuordnung zu Modul 3 stimmt bis auf die Merker der
Auto-Init-Ausgabe (`06C5`/`06C6`), die es in Modul 1 nicht gibt (`modmap` ordnet `06C5`
fälschlich `1596` = `1A36` zu). Abweichungen (Adressen Modul 1):
- **Ausgabestart `06D8…0793`:** Ist `04A8` (= `0697`, Neustart) gesetzt: `04AC` (= `06CA`)
  = 3, `04A8` = 0, 8237 wie Modul 4 (Modus 58h, FFh/00h). Danach **immer** DSP `40h` tc,
  `14h` 7Fh 00h (80h Byte, ein Block), Wartezeit je 1000h. Erfolg: `1596`/`1592` = FFh
  (Modul 4 setzt zusätzlich `04AC` = `06C5`). Kein Laufmerker, kein `DAh`: jeder
  Puffer-IRQ startet über `mix_irq` (`090A`-Gegenstück) den nächsten Block neu.
- **Puffer-IRQ `07A7`:** keine Prüfung auf laufendes Auto-Init (`06C5`, Modul 3
  `0B04`/`0B46` → `end_auto`); Direktausgabe und Ende gehen sofort weiter.
- **Rate:** Absenken (`0530…0558`) und Qualität (`0FFD…105F`) wie Modul 4 (kein Sprung über
  C8h), aber ohne `06C6 = 1` (Modul 4 `055D`, `11DE`).
- **`stop_flags` `0794`:** ohne die Prüfung von `2210` (= `26C0`); Einrichten und Abschluss
  setzen `26C0` vorher nicht auf 0 (Modul 4 `0F0A`, `109A`).
- **Auslaufabfrage `0908`:** Ende ohne Mischbetrieb liefert FFFEh (`0980` zweimal `dec ax`)
  statt FFFFh.
- **Einrichten:** kein DSP-Leeren/`E1h`, kein Mixer, **`1D28` (= `19F8` in Modul 4) wird
  nicht gesetzt** – die Geräuschlautstärke bleibt beim Wert im Modulabbild.
- **Abschluss `0F3F…0F99`:** kein Mixer; DX = DMA-Kanal, SI vom Aufrufer (wie Modul 4 bei
  DSP < 3).
- `1060…1073` (Pufferhälfte umschalten, `retf`) wird nirgends angesprungen (kein Operand, nicht
  in der Einsprungtabelle) – UNVERIFIED, ob über einen berechneten Sprung erreichbar.
- Probe-Einsprung `0FB0…0FDD` (Sample skalieren) ohne Verdopplung und Grenze 100h (Modul 3
  `12EB…12F1`); in keinem Modul portiert, im Spiel nicht aufgerufen (UNVERIFIED).

### Portstand Module 1, 2, 4
- **Gemeinsamer Code:** `engine/psm_dma.cpp` arbeitet auf den Offsets von Modul 3.
  - `Dma::o()` rechnet sie über `engine/psm_dma_map.h` (erzeugt mit
    `tools/re/gen_dma_map.sh`) in das geladene Modul um. Fehlt ein Offset, bricht der Port mit
    Fehler ab.
  - Erkannt wird das Modul am Kopfwort `+18h` (Einsprung 0): 0CF3h, 0DA6h, 0FBEh, 0DC1h für
    Modul 1 bis 4.
  - Einsprünge und Handler werden über die Rückrechnung `o3()` verteilt (`drv_far_call`).
- **Module 1, 2 und 4 portiert** (`mono()`-Zweige mit `// DMA2 XXXX`, `mod == 4` mit
  `// DMA4`, `mod == 1` mit `// DMA1`):
  - Rate als Zeitkonstante (`set_tc`, `rate_down`, `quality`).
  - Ausgabestart `40h/48h/1Ch`.
  - Puffer und Mischung mono.
- **Wertabweichungen** in sonst gleichen Befehlen: `modmap.py --imm`.
- **Registerstände:** `06B1` (SI nach 8× `lodsb`) und `06BD` (`[di+9]` nach `stosb`) sind keine
  Operanden. Im Port sind sie als `06A9+8` und `06B3+0Ah+k` geschrieben.
  - Modul 4: DSP-Version (`E1h`), SB-Pro-Mixer beim Einrichten/Abschluss, `in al, 08h` vor
    dem Ausgabestart, kein Sprung über C8h.
  - Modul 1: eigener Ausgabestart `mix_start_single` (`06D8`), sonst Abfragen von `06C5`/
    `06C6` übersprungen, `26C0`-Abweichungen, Auslaufabfrage FFFEh, kein Mixer und kein
    `1D28` (Abschnitt oben). `06C5` fehlt in der Tabelle (`gen_dma_map.sh --drop`), ein
    Zugriff bricht ab.
- **Differenztest** `test_dma_vs_original.py --module 1`, `2` und `4`: je 66 Fälle,
  0 Abweichungen. Die Fälle sind dieselben wie für Modul 3, die POKE-Ziele und der
  ausgelassene Modulstapel kommen über dieselbe Tabelle. Gegenprobe vor dem Port von Modul 4:
  65 von 66 Fällen scheiterten am Hinweis „nicht portiert“.
- Nicht geprüft: Pfad DSP-Version < 3 von Modul 4 (die nachgebildete Karte meldet 4.05).
- Im Spiel mit Kartentyp 3 (Modul 2), 1 (Modul 4) und 0 (Modul 1) gelaufen; Lautstärke über
  die SB-Pro-Register siehe [pchw.md](pchw.md). Modul 1 setzt keinen Mixer, die Ausgabe
  bleibt bei 0 dB.
- **UNVERIFIED:** `rate_down` von Modul 2 nimmt für AH vor `neg al; mul bx` den Wert 0. Im
  Original kommt AH vom Aufrufer, dem Überlastpfad, der im Port nicht erreichbar ist.
- `sys_init` (XP00 und XP01) lädt das DMA-Modul für alle Kartentypen wie das Original.

### Plan Port (umgesetzt 2026-12-01)
1. `engine/psm_dma.cpp` verallgemeinern:
   - Offsets über eine Tabelle je Modul, erzeugt mit `modmap.py --table` (eigene
     Symboltabelle, keine Originaldaten).
   - Abweichender Code als eigene Zweige mit `// orig: DMAn XXXX`.
2. Nachgebildete Karte: weiter die SB16. Sie versteht auch `40h`, `48h`, `1Ch` und `14h`;
   eine echte SB16 nimmt die Module 1/2/4 genauso an.
3. Differenztest je Modul gegen den Modulcode.
4. Danach gilt die Kartenwahl aus `PSMCFG4.DAT` wie im Original. Die Abweichung „nur Modul 3“
   in `sys_init` entfällt.
