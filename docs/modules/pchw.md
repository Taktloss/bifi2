# Nachgebildete Hardware für die Soundtreiber (`core/pchw.h`, `tests/re/pchw.py`)

Keine Originalfunktion. Die portierten PSM-Module (z. B. [DMA-Modul 3](dma.md)) greifen wie
das Original über Portzugriffe auf die Hardware zu; der Port beantwortet sie mit diesem
Modell. Dasselbe Modell gibt es in Python für den Prüfstand (`Xp01Diff.enable_pchw()`), damit
der Originalcode im Emulator und der Port dieselbe Hardware sehen. Beide Fassungen prüfen
dieselben Fälle (`tests/test_pchw.cpp`, `python3 tests/re/pchw.py`).

## Ausgangszustand (gemessen)
DOSBox-X, XP01 direkt gestartet, SB16 eingerichtet (`re/private/obs/dma1`), Werte, die das
Original nach seiner Initialisierung gespeichert hat (DMA3 `CS:0276…0280`, `CS:06B3`):
- PIC-Masken vor dem Treiber: Master F8h, Slave 0Ch (`CS:0280 = 0CF8h`).
- IRQ-7-Vektor vor dem Treiber 0070:000E (DOS-Standardhandler; im Port bedeutungslos).
- SB16-Mixer: Register 32h–35h = F8h, 44h–47h = 00h.
- Karte: Port 220h, IRQ 7, DMA 1 (gefunden vom Original: `CS:027C = 7`, `CS:027E = 0080h`).
Mit diesem Modell liefert die Initialisierung des Originals im Emulator dieselben Werte
(`psm_dma_init` → AX = 0107h).

## Modell
- **PIC** (8259-Paar, voll verschachtelt): Masken 21h/A1h, Anforderungen (IRR, gelesen über
  20h/A0h), In-Service, unspezifisches EOI (20h). Eine Anforderung wird zugestellt, sobald sie
  frei ist und IF gesetzt ist; der Handler läuft bis zu seinem Ende (IF während des Handlers
  aus). Im Port setzt der portierte Code IF über `Pic::set_if` (cli/sti); im Prüfstand nimmt die
  emulierte CPU die Unterbrechung zwischen zwei Befehlen.
- **DMA** (8237, Kanal 0–3): Adresse/Zähler mit Flipflop (Schreiben setzt Basis und aktuellen
  Wert), Maske 0Ah/0Fh, Modus 0Bh, Statusregister 08h (TC-Bits, beim Lesen gelöscht),
  Seitenregister 87h/83h/81h/82h. Übertragung *Zähler + 1* Byte, bei TC Auto-Init (Modus
  Bit 4) oder Kanal maskiert.
- **PIT-Kanal 2 / Port 61h**: Steuerwort (Zugriffsart LSB/MSB/beide, Latch), Gate = Bit 0 von
  61h (Modus 1/5 lädt bei steigender Flanke). **Annahme:** jeder Lesezugriff auf 42h liegt
  einen PIT-Takt später (≈ Dauer eines ISA-`in`), damit Warteschleifen festgelegt enden.
- **SB16-DSP**: Reset (2x6h: 1, dann 0 → AAh in der Lesewarteschlange), Lesestatus 2xEh
  (Bit 7 = Daten da, quittiert den 8-Bit-IRQ), Daten 2xAh, Schreibstatus 2xCh wie DOSBox
  (je 8 Lesezugriffe frei, 8 belegt). Befehle: 14h, 1Ch, 40h, 41h/42h, 48h, Cxh (8 Bit,
  Bit 2 = Auto-Init, Modusbyte Bit 5 = Stereo), D0h/D4h (Pause/weiter), D1h/D3h, DAh (Auto-Init
  nach dem laufenden Block beenden), E0h, E1h (Version 4.05), F2h (IRQ sofort). Andere
  Befehle werden mit ihrer Parameterzahl angenommen und haben keine Wirkung.
- **SB16-Mixer**: 2x4h Index, 2x5h Wert; 80h/81h/82h liefern IRQ, DMA und IRQ-Status.
- **Wiedergabe**: blockweise. Beim Blockstart holt die Karte den ganzen Block per DMA
  (die Bytes des Blocks sind zu diesem Zeitpunkt fertig, der Treiber füllt im IRQ die andere
  Hälfte) und gibt ihn mit Startzeit, Kanälen und Rate aus (`on_output`). Blockende =
  Start + ⌈Rahmen · 1 193 182 / Rate⌉ PIT-Takte; dort wird der nächste Block geholt, dann der
  IRQ ausgelöst. Fehlen DMA-Daten (Kanal maskiert), bleibt die Karte stehen (kein IRQ mehr).
  Zeit: `Sb16::set_now` vor Portzugriffen, `run_until` bis zur nächsten Grenze.

## Einbindung ins Spiel
- `core::Machine` besitzt die Hardware (`Machine::hw`). `Machine::enable_hw()` schaltet sie ein,
  der Runner tut das bei Ton (`Xp01::attach_pchw`). Die Karte ist fest auf 220h, IRQ 7, DMA 1
  eingestellt, wie die DOSBox-Messung. `sys_init` übergibt immer DMA 1, der Port kommt aus
  `PSMCFG4.DAT`.
- **Zeit:** `Machine::advance` hält an jedem Blockende der Karte (`Sb16::next_event`) an und
  stellt dort den IRQ zu. Der Handler (`DMA3 0A49`) läuft damit im Logik-Thread zur exakten
  virtuellen Zeit. Die Timer-IRQs (`VirtualPit`) dazwischen laufen wie bisher. Portzugriffe der
  Treiber setzen die Zeit der Karte auf `pit.elapsed()`.
  **Annahme:** Das Hauptprogramm läuft mit gesetztem IF. Vor dem Zustellen wird IF gesetzt,
  auch wenn ein Treiber es (wie das Original in Fehlerpfaden) gelöscht zurückgelassen hat.
- Lässt ein Treiberaufruf innerhalb eines Timer-Rückrufs selbst Zeit vergehen (Warten auf den
  Karten-IRQ, `DMA3 2A88`), kann die Zeit danach hinter der Bildgrenze liegen.
  `Machine::advance` holt die Bildgrenzen dann nach.
- **Tonausgabe** (`core::PcmOut`, keine Originalfunktion):
  - Jeder geholte Block (8 Bit vorzeichenlos, mono oder stereo links/rechts) wird mit seiner
    Startzeit gespeichert.
  - An jeder Bildgrenze wird er linear auf die Ausgaberate der FM-Ausgabe (49 716 Hz)
    umgesetzt und zu ihr addiert, Wert = (s − 80h) · 256 · Verstärkung.
  - Ist der Folgeblock noch nicht geholt, wird der letzte Wert gehalten. Nach dem letzten
    Block (Karte steht) ist Stille.
  - Verstärkung links/rechts aus den Mixer-Registern 32h/33h (Voice, 5 Bit, 2 dB je Stufe
    unter 1Fh). Das Original setzt D0h, also −10 dB; FM (34h/35h = F8h) bleibt bei 0 dB.
  - **UNVERIFIED:** Vollausschlag des 8-Bit-DAC = Vollausschlag der FM-Ausgabe. Master
    (30h/31h) und Klangregelung (44h–47h: Höhen/Bässe) werden nicht angewendet.
  - Zuordnung erster Wert = links nach der SB16-Konvention; welcher Mischkanal (`CS:1420`
    oder `1422`) im Original links lag, ist UNVERIFIED.
  - Getestet in `tests/test_pchw.cpp` (Zeitlage, Stereo, Verstärkung, Interpolation, Stille).

## Prüfstand
`Xp01Diff.enable_pchw()` leitet die Ports der Geräte an das Python-Modell, nimmt
Unterbrechungen über einen globalen Befehls-Hook an (langsam, daher nur auf Wunsch) und
lässt den BIOS-Tick `0040:006C` bei jedem 16. Lesezugriff um 1 weiterlaufen (Warteschleifen
der IRQ-Suche; der Port lässt stattdessen virtuelle Zeit vergehen). Ohne `enable_pchw()`
bleibt das bisherige Verhalten (MUS-Prüfstand: feste PIT-Messung).
Testschritt `HWTIME:0000` (Takte lo, hi): Gerätezeit vorstellen; an jedem Blockende den
nächsten Block holen und den IRQ auf oberster Ebene zustellen (Prüfstand: `_deliver_irqs`,
Port: `Sb16::run_until` mit gesetztem IF). `Xp01Diff.skip_extra` nimmt weitere Speicherbereiche
vom Vergleich aus (z. B. den Modulstapel des IRQ-Handlers).
