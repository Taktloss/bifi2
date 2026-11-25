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
- **Portiert** (`engine/psm_dma.cpp`, `// orig: DMA3 XXXX`): Initialisierung `0FBE` samt
  IRQ-Suche `0D73`, DSP-Reset `1058–10ED`, IRQ einhängen/aushängen `0F29/0F73`,
  `0A2F`, `0BD3/0C4F`, `0BFF`, `0C99`, Abschluss `1240`, Dienstknoten `1D2C`, ISRs der
  IRQ-Suche `0D14…0D4F`, Standardrückruf `2158`; 2975-Seite `psm_dma_init` (`2975:0469`)
  und `psm_dma_shutdown` (`2975:050B`). Hardware: [pchw.md](pchw.md).
- Nachgebildete Eigenheiten: Die IRQ-Suche setzt nur CL = 5, CH bleibt aus der
  Warteschleife FFh (Schleifenzähler FF05h). `0BFF` vergleicht stets den Zustand von
  Stimme 0 (`CS:1B26`) statt der gezählten Stimme.
- Differenztest `tests/re/test_dma_vs_original.py`: 25 Fälle, 0 Abweichungen (Speicher,
  Rückgaben, jeder Portzugriff und jede Unterbrechung). Abgedeckt: verschiedene
  Ladeadressen (auch Puffer jenseits einer 64-KiB-Seite), DMA-Kanal 0/3/4, Stimmen 0…FFFFh,
  Port 0/210h/22Ch/1F0h (kein DSP: offener Bus), zweifaches Einrichten, Abschluss ohne
  Einrichtung, MUS vor DMA mit Dienstkette, Abschluss bei laufender Ausgabe (per POKE).
- Offen (Schritt 3): Mischer `1D83/1FBA/06CE`, IRQ-Handler `0A49`, Einsprünge 17/18/21/22/24,
  Rückruf `27C8` (MUS nach DMA eingerichtet ruft ihn), Direktausgabe.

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
