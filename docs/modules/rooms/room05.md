# Raum 5 (Modul `2117`)

Raumtabelle: Art 1, Aktionstabelle `3446:00B0` (19 Einträge). Alle Nummern hexadezimal
(Handlernamen zählen dezimal). Objekte: 0x82, 0x83 (Gerät, Sprite `DS:2D98`),
0x84 (Behälter mit Bildzustand), 0x85 (Figur C: Sprite `DS:2DA0`, laufende Figur
`DS:2D9C`), 0x86. Bezüge: [../gamevars.md](../gamevars.md), [../verbs.md](../verbs.md#verbnummern),
[../dialog_events.md](../dialog_events.md).

## Variablen
| Var | Bedeutung (aus dem Code) |
|---|---|
| `2B9C` | Hinweis an Objekt 0x82 gefunden (einmalig Gegenstand 0x0D) |
| `2B9D` | Zustand Gerät 0x83: 0 aus, 1 eingeschaltet, 2 nach Ereignis 9, 3 nach Benutzen mit Gegenstand 1 |
| `2B9E` | (aus Raum 0x18 gesetzt) wählt die Antwort beim Benutzen des eingeschalteten Geräts |
| `2B9F` | Bits: 0 = Behälter 0x84 offen, 1 = Gegenstand 6 erhalten |
| `2BA0` | Dialogzähler Figur C (Begrüßung beim Betreten: Bäume 8, 0x0A; Gespräch: 8, 0x0A–0x0E) |
| `2BA1` | Figur C ist gegangen (nach Ereignis 8) |
| `2BA2` | gesetzt beim Benutzen von Gegenstand 1 mit dem Gerät (gelesen von der globalen Aktionstabelle) |
Raumlokal, **nicht** im Spielstand: `DS:2DA8` (Gegenstand 0x10 gegessen, steuert Sequenzen von C),
`DS:2D94/2D96` (Sprechzustand C), `DS:2DA4` (Geräuschfolge), `DS:2DA6` (C läuft).

## Betreten (`room05_main`, `2117:02A6`)
1. `room_enter`, `room_setup`; Sprite und Figur 0x85 suchen; `2DA4 = 2DA6 = 0`; Sprite 0x83.
2. `2BA1 = 0` (C anwesend): C Sequenz 0; Knoten 1000–1002 im Graphen der Spielfigur
   sperren (`nod_block`). Sonst Gruppe 0x85 ausblenden.
3. Gerät: `2B9D = 1` → Gruppe 0x83 zeigen, Sequenz 1; `2B9D = 2/3` → Sequenz 3.
4. `room_show`. Ist `2BA0 = 0`: C begrüßt (`dlg_say_next_obj(0x85, −1, &2BA0, 8, 0x0A)`).
5. Schleife: `input_get_event`, `input_process`; dann
   - läuft C (`2DA6`): erreicht C Knoten 3001 → Sprite 0x6F Sequenz 1, C läuft zu 3002,
     Spielfigur stoppt (Richtung 1), `dlg_set_1ec2(0)`; bei 3002 → Sprite 0x6F Sequenz 0,
     `2DA6 = 0`.
   - Geräuschfolge: ist `2DA4 > 0` und der 1/100-s-Zähler `DS:1CF6 > 10`: `2DA4−−`,
     **`DS:1CF6 = rnd_range(0, 5)`** (der Spielzähler wird überschrieben), Geräusch
     `rnd_range(5, 7)`.
   - `game_frame`, bis Raumwechsel; danach `ani_save_state`, `room_leave`, `room_unload`.

## Aktionen
| Handler | Verb, Objekt(e) | Wirkung |
|---|---|---|
| `017B` | ansehen 0x82 | einmalig (`2B9C = 0`): Baum 0, Gegenstand 0x0D, `2B9C = 1`; danach Rückgabe 0 (Standard) |
| `0212` | ansehen 0x83 | Baum 1–4 nach `2B9D` (0–3) |
| `00B3` | benutzen 0x83 (Abfrage, Maske 0002) | `2B9D = 0` → Verb wird „einschalten“ (8), Rückgabe 5; sonst 1 |
| `00CD` | einschalten 0x83 | Baum 0x11, `2B9D = 1`, Gruppe 0x83 zeigen, Sequenz 2 |
| `00FD` | benutzen 0x83 | `2B9D = 1`: Baum 0x12 (`2B9E = 0`) bzw. 0x13; `2B9D > 2`: Baum 0x17; sonst 0x14 |
| `0131` | benutzen 1 mit 0x83 | Sprecher 1 = Gerät; `2B9D < 2` → Baum 0x15; `= 2` → Baum 0x16, `2B9D = 3`, `2BA2 = 1`; `> 2` → Baum 0x17 |
| `01A5` | öffnen 0x84 | Ebene 0x84 Bild −1, Geräusch 0x17, Bit 0 von `2B9F` setzen |
| `01C7` | schließen 0x84 | Ebene 0x84 Bild 0, Geräusch 0x18, Bit 0 löschen |
| `01E9` | ansehen 0x84 | zu: Baum 5; offen: Baum 6 (Bit 1 nicht gesetzt) bzw. 7 |
| `007B` | sprechen 0x85 | nächster Baum aus 8, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E (Zähler `2BA0`) |
| `009D` | essen 0x10 | `DS:2DA8 = 1`, Baum 0x0F |
| `0001` | benutzen 0x0E mit 0x86 | Baum 0x1A, Gegenstand 0x0E abgeben, 0x0F und 0x0B erhalten |
| `0029` | benutzen 0x86 mit Objekt 2 | Objekt 2 = 0x0E: wie oben; = 0x0F: Baum 0x1B; sonst Baum 0x18 (Zonen-High-Byte von Objekt 2 = 6) bzw. 0x19 |
| `028B` | benutzen 1 mit beliebigem Objekt | Zufallsbaum `rnd_range(−0x25, −0x23)`, als `~n` = globale Bäume 0x22–0x24 |
| `024B`/`025B`/`026B`/`027B` | Ankunft (Verb 0, Maske 0080) bei 0x84 / 0x83 / 0x86 / Objekt 0 | Baum 0x1E / 0x1D / 0x1C / 0x1D |
Rückgabe 10, außer `00B3` (5/1), `017B` (0 beim zweiten Mal), `01A5`/`01C7` (1).

## Dialogereignisse (`room05_dialog_event`, `2117:050A`, Tabelle `06F5`)
- Typ 0: `DS:2D96` = Sprecher 2 (C) beteiligt (`a & 2`), `2D94 = 0`.
- Typ 1, 3: C (falls beteiligt und nicht in einer Geste `2D94`) Sequenz 5 (`2DA8`) bzw. 2; danach immer `2D94 = 0`.
- Typ 2: wie Typ 1 mit Sequenz 4 bzw. 1; `2D94` wird nur zurückgesetzt, wenn keine Sequenz gesetzt wurde.
- Typ 5, 6: Geste beenden; ist C noch da (`2BA1 = 0`), Sequenz 0.
- Typ 4 (Knotenereignis): 7 → Gegenstand 6 erhalten, Bit 1 von `2B9F`; 8 → Gegenstand
  0x10 abgeben, `2BA1 = 1`, C Sequenz 8 (Geste), Knoten 1000–1002 wieder frei;
  9 → `2B9D = 2`, Gerät Sequenz 3.
- Typ 7 (Steuercode, Werteliste `06DD`): 5 / 6 / 7 → C Sequenz 6 / 9 / 0x0A (Geste);
  8 → Spielfigur läuft zu 0x85; 9 → C Sequenz 0x0B; 0x1F → Geräuschfolge starten
  (`2DA4 = 6`, Geräusch 5, `DS:1CF6 = rnd_range(0, 5)`).

## Animationsereignis (`room05_ani_event`, `2117:048F`)
- −1: Gruppe 0x85 ausblenden, Sprecher 1 = laufende Figur C (`speaker_set_object2`), C auf
  Knoten 3000 setzen (`actor_place_on_graph`), zu 3001 laufen, Spielfigur stoppt, `2DA6 = 1`.
- 100: Geräusch 11.

## Zufall
`2117:0292` (`rnd_range(−0x25, −0x23)`), `0444`/`0453` (Geräuschfolge, je Schritt zwei
Aufrufe), `0632` (Start der Folge). Die Geräuschfolge koppelt den RNG an den
1/100-s-Zähler (Wartezeit 10 − rnd Ticks) – zeitabhängig wie im Original.

## Auffälligkeiten
- Die Geräuschfolge setzt den globalen 1/100-s-Zähler `DS:1CF6` zurück, den auch andere
  Module lesen (siehe [../timer.md](../timer.md)); für den Port so nachbilden.
- `DS:2DA8` (gegessen) wird nicht gespeichert: nach Laden wieder 0 (Original-Verhalten).

## Port
`src/engine/m2117.cpp` (alle Funktionen des Moduls), dazu `19B6:164D dlg_say_next_obj` und
`19B6:16C4 verb_set_target` in `m20bc.cpp`. Test `tests/re/test_room05_vs_original.py`.
- Die Aktionstabelle `3446:00B0` enthält 18 Einträge (`0001` doppelt: benutzen 0x0E mit 0x86 und
  benutzen 0x86 mit 0x0E) plus einen Null-Endeintrag.
- `room05_main` hat eine eigene Schleife (C-Lauf, Geräuschfolge) statt der gemeinsamen
  `room_main_loop`.
- `dlg_say_next_obj` zählt den Zähler bis zur Anzahl der Bäume hoch, `dlg_say_next` nur bis
  Anzahl − 1. Die Auswahl ist gleich, der gespeicherte Zählerstand nicht.
