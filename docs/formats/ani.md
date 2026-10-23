# ANI – Animationsskripte (Raumteil ANI, global `RDAT\GLOBAL.ANI`)

Stand: Entwurf aus XP01 `13F7` (Interpreter) und `1F48` (Lader/Verknüpfung). Was nicht
ausdrücklich belegt ist, ist UNVERIFIED. Zeilengenaue Semantik wird beim Portieren aus dem
Listing übernommen (`tools/re/lst.py xp01 13F7 …`).

## Datei/Block
```
+0  "AN"                  2 Byte
+2  uint16                Offset des Bytecode-Bereichs (Raum 1: 0x0218) – UNVERIFIED Zweck
+4  uint32 offset[n]; 0   Offsets der ANIS-Objekte (relativ zum Blockanfang)
…   ANIS-Objekte (je 0x78 Byte, Kennung "ANIS" bei +74)
…   Bytecode (Sequenzen)
```
Der Lader (`12D5:04EB`) rechnet die Liste mit `reloc_offset_list` in Zeiger um (auch den
Kopf-Eintrag „AN“, der aber übersprungen wird: Schleifen beginnen bei Eintrag 1,
`1F48:0375`). `1F48:0260` prüft jedes Objekt auf „ANIS“ (sonst Abbruch „.ANI defekt“).
Basis für Sequenz-Offsets: `DS:1D32/1D34` = ANI-Block des Raums (`DS:2D18`) bzw. globaler
Block (`DS:1F30`), je nach Objektfeld `+74` (0 = global).

## ANIS-Objekt (0x78 Byte, Laufzeitzustand liegt im Objekt selbst)
| Offset | Inhalt (Stand) |
|---|---|
| 00 | uint16: Offset einer Teilliste (Teil-Sprites), 0 = keine (`1F48:02AE`) |
| 02 | int16: Verknüpfung mit Sprite-ID (negativ = −ID, `1F48:00AC`) |
| 04 | uint8: Anzahl Sequenzen |
| 05 | uint8: aktuelle Sequenz |
| 06 | uint8: Auslöser aktiv |
| 07 | uint8: Zustand (0–6, Tabelle `13F7:0C5D`) |
| 08 | uint8: Bildfolgen-Modus (0–5, `13F7:16AE`, Tabelle `13F7:1792`) |
| 09 | uint8: aktuelles Bild |
| 0A, 0B | uint8: Zähler für Bildfolgen |
| 0C, 0D | uint8: Zufallsbereich Dauer (min, max) |
| 0E | uint8: Standard-Dauer |
| 10 | uint8: Auslöserart (0–4), Bit 7 gesetzt = ausgelöst |
| 11 | uint8: Priorität |
| 12 | far: Auslösertabelle (Art 3/4) bzw. Byte (Art 2) |
| 16 | uint8: Schleifentiefe; 58+i: Schleifenzähler |
| 17 | uint8: Aufruftiefe (max. 0x20); 18+2i: Rücksprung-Offsets |
| 68 | far: Befehlszeiger |
| 6C | far: Daten der aktuellen Bildfolge |
| 70 | far: zugeordneter Sprite (Eintrag 0x20+) |
| 74 | "ANIS" im Datenbestand; zur Laufzeit 0 = globales ANI (UNVERIFIED) |
| 78 | uint16 sequenz_offset[+04] |

## Befehle
Opcode < 0x19: Tabelle `DS:0514` (Handler in `13F7`):

| op | Handler | Länge | Bedeutung (Stand) |
|---|---|---|---|
| 00 | 0D37 | 1 | Ende: ggf. Sequenz nach Auslöser wechseln, sonst Zustand 0 und Sprite-Wartezeit 0xF0 |
| 01 | 0D7D | 1 | Rückkehr (Aufrufstapel) bzw. Ende |
| 02 | 0E66 | 1 | Schleifenende (Zähler `+58`) |
| 03 | 0F95 | 3 | Unterprogramm-Aufruf (Offset uint16) |
| 04 | 0FD0 | 3 | Aufruf mit Sonderfall Ziel = op 03 |
| 05/06 | 1025/1039 | 1 | Auslöserart 0 bzw. 1 |
| 07 | 104D | 2 | Auslöserart 2, Byte |
| 08 | 1076 | 2+n | Auslöserart 3, Tabelle n Byte |
| 09 | 10A9 | 2+4n | Auslöserart 4, Tabelle n×4 Byte |
| 0A | 10DF | 2 | Priorität setzen |
| 0B | 1103 | 4 | Schleifenbeginn (Zähler Byte) |
| 0C | 116C | 3 | Aufruf (Variante) |
| 0D | 11A7 | 3 | Sprung (Offset) |
| 0E | 11C8 | 2+2n | Sprung zu Zufallsziel aus n |
| 0F | 1200 | 2+2n | Aufruf zu Zufallsziel aus n |
| 10 | 1279 | 2 | Standard-Dauer `+0E` |
| 11 | 129D | 3 | Dauerbereich `+0C/+0D` |
| 12–15 | 12D3…1375 | 3 | Sprite-Position setzen/verschieben (x/y relativ bzw. absolut) |
| 16 | 13A3 | 9 | Zone (MBX-Eintrag mit Sprite-ID) auf Sprite-Rechteck setzen |
| 17 | 1585 | 3 | Rückruf `DS:1F3E` mit Wort (Spielereignis) |
| 18 | 15BE | 2 | Spiegelung (Sprite-Flag 40h): 0 aus, 1 an, 2 umschalten |

Opcode ≥ 0x19: Gruppe `op & F8` (Tabelle `13F7:0C49` → `0C53`), Variante `op & 7`:
`80` Bild setzen (Varianten `0C3D`: Bild[, Dauer][, Zufallsdauer]), `88`/`90`/`98`
Bildfolgen (Modi 3/4/6 über `179E`), `A0` Zufallswahl unter n Bildern (Varianten `0C31`).
Sonst Ende der Sequenz (`163B`).

Zufall: `13F7:181E rnd_between(a, b)` = `a`, falls `a >= b`, sonst `a + rnd_range(0, b − a)`
(`303D:0024`) – die Aufrufreihenfolge bestimmt die RNG-Folge und muss erhalten bleiben.
