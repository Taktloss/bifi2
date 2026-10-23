# Datenstrukturen und globale Variablen (XP01, sofern nicht anders angegeben)

Adressen in Ghidra-Konvention (`350A` = DGROUP von XP01, Laufzeitsegment = PSP + 0x10 + 0x250A).
Stand: Phase 2, wird laufend ergänzt. Unsicheres ist als UNVERIFIED markiert.

## Raum-/Modultabelle `3181:0000` (Far-Datensegment)
92 Einträge (`< 0x5C`) zu je 0x44 Byte; Zugriff `ES = 3181`, `BX = n * 0x44`
(z. B. `XP01 1060:0152`). Index des aktuellen Eintrags: `DS:200C`, vorheriger: `DS:200E`.

| Offset | Typ | Bedeutung | Beleg |
|---|---|---|---|
| +00 | 7 Byte | UNVERIFIED (Eintrag 0 enthält „/TEXT:“, sonst einzelne Bytes; evtl. Laufzeitzustand) | Dump |
| +07 | word | Art: 0 = leer, 1 = Raum, 2 = Durchgang?, 4 = Labyrinthzelle, 5, 6, 7 (UNVERIFIED Bedeutung) | `1060:015E`, `1060:04BF` |
| +09 | 16 Byte | Ausgangskennungen (Werte 6Eh–72h) | Dump |
| +19 | 16 Byte | Zieleinträge der Ausgänge (parallel zu +09) | Dump |
| +29 | … | UNVERIFIED | |
| +33 | far code | Raumhandler, wird in der Hauptschleife aufgerufen (Raummodul `20BC`…`27A9`) | `1060:0189` |
| +37 | far char* | Name (DGROUP), z. B. „Kaffee“ | `1060:0287`ff (XP01STAT.DMP) |
| +3B | far ptr | Aktionstabelle des Raums (Segment `3446`, Format [actions.md](modules/actions.md)), 0 = keine | `19B6:0248` |
| +3F | far code | zweiter Handler (UNVERIFIED Zweck) | Dump |
| +43 | byte/word | UNVERIFIED | Dump |

Alle Labyrinthzellen (Art 4) teilen Handler `2746:0226` und Aktionstabelle `3446:0BA4`,
außer 41 (`2776`) und 46 (`27A9`). Übersicht je Raum: [modules/rooms.md](modules/rooms.md).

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
`"PSM2CFG, VERSION 4.00\0"` (22 Byte), danach 7 Wörter. Beobachtet für SB16-Vorschlag:
`0001 0388 0001 0220 0028 0001 0004` (Bedeutung der Felder UNVERIFIED; Leser: `XP01 1104:010E`ff).
