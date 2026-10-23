# Datenstrukturen und globale Variablen (XP01, sofern nicht anders angegeben)

Adressen in Ghidra-Konvention (`350A` = DGROUP von XP01, Laufzeitsegment = PSP + 0x10 + 0x250A).
Stand: Phase 2, wird laufend ergänzt. Unsicheres ist als UNVERIFIED markiert.

## Raum-/Modultabelle `3181:0007` (Far-Datensegment)
92 Einträge (`< 0x5C`) zu je 0x44 Byte ab `3181:0007` (`3181:0000…0006` = Kopf, UNVERIFIED);
Zugriff z. B. `XP01 1060:0152` (`ES = 3181`, `BX = n·0x44`, Felder mit +7) und
`19B6:0237` (Zeiger `3181:0007 + n·0x44`). Aktueller Raum `DS:200C`, vorheriger `DS:200E`.
Offsets relativ zum Eintrag (in Klammern: relativ zu `3181:0000 + n·0x44`, wie im Code):

| Offset | Typ | Bedeutung | Beleg |
|---|---|---|---|
| +00 (+07) | word | Art: 0 = leer, 1 = Raum, 2 = Flur, 4 = Labyrinthzelle, 5, 7 (UNVERIFIED Bedeutung 5/7) | `1060:015E`, `1060:04BF` |
| +02 (+09) | 16 Byte | Ausgangskennungen (Werte 6Eh–77h, vgl. `19B6:0379`) | Dump |
| +12 (+19) | 16 Byte | Zielräume der Ausgänge (parallel zu +02) | Dump |
| +22 (+29) | 10 Byte | Objekt-/Sprite-Kennung je Sprecher 1–10 (0 = keiner) → `speaker_set_object` | `19B6:0274` |
| +2C (+33) | far code | Raumhandler (Hauptfunktion des Raums), aus der Hauptschleife | `1060:0189` |
| +30 (+37) | far char* | Name (DGROUP) | `1060:0287` |
| +34 (+3B) | far | Aktionstabelle ([modules/actions.md](modules/actions.md)), 0 = keine | `19B6:0248` |
| +38 (+3F) | far code | Dialogereignis-Handler → `DS:1ECE` (Standard `19B6:1BD2` = `retf`), aufgerufen aus `19B6:186C` | `19B6:02D3`, `19FC` |
| +3C (+43) | far code | ANI-Ereignis-Handler (Opcode 17) → `DS:1ED2`, aufgerufen aus `19B6:1A75` | `19B6:02FD`, `1B7A` |
| +40 (+47) | far code | Sequenz-/Objekt-Handler → `DS:2D1C`, aufgerufen aus `13F7:0281`, `16E3:03D3` | `19B6:0338` |

Übersicht aller Räume: [modules/rooms.md](modules/rooms.md). Alle Labyrinthzellen (Art 4)
teilen Handler `2746:0226` und Aktionstabelle `3446:0BA4`, außer 41 (`2776`) und 46 (`27A9`).

Ablauf eines Raumhandlers (Beispiel Raum 4, `20BC:0196`): `room_enter` → `room_setup`
(`19B6:0212`, Tabellenfelder übernehmen) → raumspezifische Initialisierung nach
Spielvariablen `DS:2B98…` → `19B6:00BB` → Schleife `input_get_event` / `19B6:0FB3` /
`19B6:01E9`, bis `DS:200A ≠ 0` (Raumwechsel) → Animationszustand nach
`DS:2018 + 32·Raum` sichern (`1F48:0611`) → `19B6:018E` → `room_unload`.

## Hauptschleife (`XP01 1060:000A`)
```
solange DS:200C >= 0:
    wenn DS:200C < 92 und Tabelle[DS:200C].Art != 0:
        (Option 0x4000 in DS:1F38: timer_set_base_rate(0xFFFF))
        Tabelle[DS:200C].Handler()
        wenn DS:200C == DS:200E: 1060:054A()   sonst wenn DS:200C == -3: 1060:05A3()
    sonst: 1060:04BF()   (Sonderzustände/Laden, UNVERIFIED)
```

## Timer-Zählerblock `DGROUP:1CE8`
Siehe [modules/timer.md](modules/timer.md).

## Eingabe-Ereignis `DGROUP:19A6`, Cursorzustand `DGROUP:0394…04A0`
Siehe [modules/input.md](modules/input.md).

## Zeichenfläche (Deskriptor)
`{ word breite; word höhe; far byte* pixel; }` – `surf_set`/`surf_get` (`2B72:0224`/`019A`).
Bildschirm-Puffer der Engine: Zeiger `DGROUP:1D24` (far), Deskriptor 320×200, Pixel ab +8
(`1104:00D9`, `1060:0106`).

## Konfigurationsdatei `PSMCFG4.DAT` (36 Byte)
`"PSM2CFG, VERSION 4.00\0"` (22 Byte), danach 7 Wörter. Gelesen von `sys_init`
(`XP01 1104:0101…0158`) nach `DS:1D00`; Länge ≠ 0x24 oder falsche Kennung → Abbruch
(`DS:070A`). Beobachtet für SB16-Vorschlag: `0001 0388 0001 0220 0028 0001 0004`.

| DS | Feld | Wert (Bsp.) | Verwendung in XP01 |
|---|---|---|---|
| `1D16` | Musik an | 1 | = 1 → MUS-Modul (PSMDRV 5) laden (`1104:0253`) |
| `1D18` | FM-Port | 0388 | Argument an `psm_mus_init` |
| `1D1A` | Digital an | 1 | = 1 → DMA-Modul laden (`1104:028C`) |
| `1D1C` | DAC-Port | 0220 | Argument an `psm_dma_init` |
| `1D1E` | ? | 0028 | in XP01 nicht gelesen (UNVERIFIED Bedeutung) |
| `1D20` | ? | 0001 | in XP01 nicht gelesen (UNVERIFIED) |
| `1D22` | Kartentyp 0–5 (0 SB 1.x, 1 SB 2.0, 2 SB Pro, 3 SB 16 mono, 4 SB 16 stereo, 5 kompatibel) | 4 | wählt das DMA-Modul, siehe [modules/sound.md](modules/sound.md#auswahl-der-treiber-sys_init) |
