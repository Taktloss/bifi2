# Bildschleife und Zeitschritt (XP01)

## Ablauf je Bild – `XP01 19B6:01E9` (`game_frame`)
```
dt = DS:1CEA            // 1/120-s-Zähler aus dem Timer-Zählerblock (+02)
DS:1CEA -= dt           // Rest bleibt erhalten, falls währenddessen ein IRQ zählt
world_update(dt)        // 19B6:1588
room_redraw()           // 16E3:01E1: Hintergrundkacheln + Sprites in den Rückpuffer (DS:1D24)
1751:0067()             // Leiste/UI zeichnen (UNVERIFIED)
180C:15F2()             // Dialog-/Textebene (UNVERIFIED)
screen_present()        // 1B7E:000E: Dirty-Spans + Mauszeiger -> A000
dirty_clear_all()       // 2C3C:1FA4
```
`world_update(dt)` (`19B6:1588`): Hinweistext-Zähler `DS:2D6E`, dann `180C:1109(dt)`,
`15DC:0838(dt)`, `13F7:02D0(dt)`, Zähler `DS:2D6A -= dt` (bei Flag `DS:2D46 & 20h`).

## Zeitverhalten
- **Kein Warten auf VSync** in `screen_present` – die Bildrate ist ungebremst und hängt von
  der Rechnergeschwindigkeit ab.
- Die Logik erhält einen **variablen Zeitschritt** in 1/120 s. Die Spielgeschwindigkeit ist
  dadurch an Echtzeit gebunden, die Abfolge der Zwischenzustände aber nicht.
- Gemessen (DOSBox-X, `cycles=fixed 20000`, erster Raum, Haltepunkt auf `19B6:01E9`):
  dt-Folge `0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,1,…` – die Schleife läuft dort rund 8× pro Tick.

## Folgen für Port und Verifikation
- Normalbetrieb: Bildtakt frei wählbar (z. B. 70 Hz), dt aus der virtuellen PIT-Zeit
  ableiten (Zähler-Regeln in [timer.md](timer.md)).
- Differenztests: dt je Bild aus dem Original aufzeichnen (`tools/dbx`, Haltepunkt auf
  `19B6:01E9`, `DS:1CEA` lesen) und im Port einspeisen; erst dann sind Zustände Bild für Bild
  vergleichbar.
- Weitere Zeitquelle: `DS:1CF6` (1/100 s) in 1B7E/1C5E/1D84/Räumen – getrennt analysieren.

## Raumwechsel-Übergang (`1B7E:0215 room_transition`)
Aufruf aus `room_leave` (`19B6:01D4`) mit `rnd_range(1, 6)` als Farbmaske
(Bit 0 = Rot, Bit 1 = Grün, Bit 2 = Blau; 0 würde zu 7 = Weiß).
1. 16 Paletteneinträge `0x50…0x5F` als Rampe 0, 4, …, 60 in den gewählten Kanälen.
2. Raumbild auf diese Rampe abbilden (`1DE4:0158`, `1DE4:01B7`, Parameter 4/4).
3. Schleife, bis `di < 0` (Start `di = 0x9B`, je Schritt −5, also 32 Schritte): Palette um
   den Faktor `si` (Start 0xFC, je Schritt −4) skalieren (`10D7:002B`), auf Retrace warten,
   setzen, dann vier Balken von den Rändern zeichnen (`1B7E:0186`; Rahmenmaße wachsen je
   Schritt um 2/10/4). Jeder Schritt dauert mindestens 3/100 s (`DS:1CF6 ≥ 3`, Zähler
   vorher 0).
Zeitbedarf damit ≥ 32 · 30 ms ≈ 1 s; mit Retrace-Wartezeit länger.

## Raumaufbau und Einblendung (`19B6:00BB room_show`)
Ablauf: Cursor aus, `sprites_update(0)`, `room_redraw`, `panel_draw`, dann Einblendeffekt
und Musik nach Raum bzw. Raumart (`room_kind`, Raumtabelle +00):
| Fall | Effekt | Raummusik (`DS:2D08`) starten |
|---|---|---|
| Raum 1 | Vorhang (`1B7E:039F screen_curtain_in`) | ja |
| Raum 0x24 | keiner | nein |
| Art 2 (Flur), 7 (Zwischensequenz) | Vorhang | nein (läuft weiter) |
| Art 4 (Labyrinth) | Bänder (`1B7E:0C80 screen_bands_in`) | nein |
| sonst | Bänder | ja (`snd_play_music(…, −1)`) |
Danach Cursor wieder frei, Tastaturpuffer leeren, zwei `input_get_event`, Statistik des
kleinsten freien Speichers (`DS:1EDC`/`1EDA`, nur für `#MemStat`), Leiste zeigen (falls
`2D46` Bit 1 frei), `DS:1CEA = 0` (dt-Zähler zurück), `180C:1A6D(1)`.

**Vorhang** (`039F`): 24 Schritte (Startzeile −0x40, +8 je Schritt bis 0x80); je Schritt
werden 8 Bänder zu 8 Zeilen von oben/unten mit schwarzen Linien (mittig, Breiten
0xA0 − di, …) maskiert und aus dem Engine-Puffer (`DS:1D24`) nach A000 kopiert; zwischen
den Schritten Warten bis `DS:1CF6 ≥ 4` (≥ 4/100 s, Zähler vorher 0) → ca. 0,96 s.
**Bänder** (`0C80`): 32 Schritte, je Schritt `copy_band_interlaced` von links (Engine-Puffer)
und rechts (Puffer `DS:02C4`) mit wachsender Breite (10 + 10·i), Warten bis
`DS:1CF6 ≥ 2`; am Ende ganzer Puffer nach A000 → ca. 0,64 s.
Beide Effekte hängen am 1/100-s-Zähler und laufen daher im Port mit derselben Dauer;
Einzelheiten der Linienmaske beim Portieren aus dem Listing übernehmen.
