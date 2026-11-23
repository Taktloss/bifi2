# Raum 9 (Modul `22C1`)

Raumtabelle: Handler `22C1:0162`, Dialogereignisse `22C1:060B`, kein ANI-Ereignis.
Alle Nummern hexadezimal. Port: `src/engine/m22c1.cpp`. Test: `tests/re/test_room09_vs_original.py`.

## Variablen
| Var | Bedeutung (aus dem Code) |
|---|---|
| `2BAD` | Licht an (Aktion `011F` setzt 1); 0 → Figuren 0x88–0x8C sichtbar, Palette abgedunkelt |
| `2BAE` | Begrüßung erfolgt (dabei `2BBC = 1`) |
| `2BAF`, `2BB0`, `2BB1`, `2BB3`, `2BB2` | Erstkontakt mit Figur 0x88…0x8C |
| `2E0A` | Lichtorgel läuft (Dialog 7/0xA) | 
| `2E0C` | Dialogsprecher pausiert, bis `1CF6 > 0x190` |
| `2E0E` | Flackerzähler (0 = aus) |
| `2E10` | Maske der sprechenden Figuren (Bits aus `DS:1840 + i`, i = 0–5) |
| `2E12 + 2i` / `2E1E + 2i` | Sequenz zuletzt/neu der Figur i; `2E2A + 4i` Zeiger der Figur i (0x88–0x8C, 0xF5) |

## Paletten
- `3446:0438`: statische Tabelle mit 32 RGB-Tripeln (Ziel). Beim Betreten wird die Raumpalette
  (`*(2CFC)+1C`, ab +2) hineinkopiert und Grün je Eintrag verdoppelt (höchstens 0x3F).
- `DS:1846`: Palettenblock `{Start, Anzahl, RGB…}` mit den aktuellen Farben ab `DS:1848`.
- Licht aus: `pal_ramp_apply3(Raumpalette, DS:1848, 1, 1, 1, 0x20)`, Figuren zeigen, Begrüßung
  (Baum 0) oder `dlg_say_slot1_random(1, 5, 1)`, `2E0E = 0`.
  Licht an: Figuren und 0xF5 verstecken, `2E0E = 1`, Zieltabelle nach `DS:1848`.
  Danach `pal_load(DS:1846)`.

## Schleife (`22C1:033C`)
1. `2E0E ≠ 0`: erhöhen; bei `2E0E > 0x28` (vorzeichenbehaftet) oder `2E0A ≠ 0` ein Flackerschritt:
   - `2E0E = rnd_range(1, 0xA)`, Farbe `c = rnd_range(0, 0x1F)`.
   - Absteigend i = 0x1F…0 den ersten Eintrag suchen, dessen Rot oder Blau unter dem Ziel liegt.
     Hat c selbst Rot und Blau erreicht, wird c = i.
   - Rot und Blau von c je um 1 zum Ziel.
   - Grün: Abstand > 2 → +1, < −2 → −1, sonst `rnd_range(0, 3) − 2` (0 wird 2); Ergebnis auf 0–0x3F begrenzt.
   - Eine Farbe über einen lokalen Block `{c, 1, r, g, b}` laden.
2. `2E0A ≠ 0` und `1CF6 > si` (Start `si = 0x14`): Geräusch 0x29; `r = rnd_range(0, 6)`, bei r ≤ 3 Geräusch
   0x25 + r; `si = 1CF6 + rnd_range(0, 1CF6 >> 3) + 0x14`.
3. `2E0C ≠ 0` und `1CF6 > 0x190`: Spielfigur `walk_stop(…, 2)`, `dlg_slot_resume(0)`, `2E0A = 2E0C = 0`.

## Aktionen (Rückgabe 10)
| Handler | Wirkung |
|---|---|
| `0007`, `003F`, `0077`, `00AF`, `00E7` | Figur 0x88…0x8C: `dlg_slot_end(1)`; erstes Mal Baum 7/0xA/0xD/0x10/0x13, sonst zufällig der folgende oder übernächste |
| `011F` | Baum 6, `2BAD = 1` |
| `0134` | Baum 0x17 bei `2BAD = 1`, sonst 0x16 |
| `0152` | Baum −0x11 |

## Dialogereignisse (`22C1:060B`, Sprungtabelle `07E4`)
- Typ 0: `2E10 = a & ~0x40`; je Figur Wunsch 1 (in der Maske) oder −1; „zuletzt“ −1.
- Typ 5/6: Figuren der Maske Sequenz 0; alle Sequenzwerte −1; `2E10 = 0`.
- Typ 8: Figuren der Maske: Wunsch = Byte `3446:0390 + 7i + a` (a ≥ 0), sonst 0.
- Typ 9: Wunsch ≠ zuletzt → übernehmen und abspielen.
- Typ 7 (Tabelle `07D8`):
  - 0xA: Gegenstand 0x13 → 0x14, `2E0A = 1`, Gruppe 0x80 zeigen, `2E0E = 1`, `1CF6 = 0`.
  - 0xB: Sprecher pausieren, `2E0C = 1`.
  - 0xC: Spielfigur `walk_stop(…, 3)`, `2E10 |= 0x40`, 0xF5 Bild −1, `2E28 = 3`.
  - 0xD: `2E28 = 4`.
  - 0xE: `2E10 &= ~DS:1844`, `2E26 = 0`.
  - 0xF: Wechsel zu Raum 1, Eingang 3.

## Prüfstand
Aktionen und Dialogereignisse per Differenztest. Betreten und Schleife samt Flackern deckt der
Rahmen nicht ab (UNVERIFIED gegen das Original, nur per Codelesen portiert). Im Engine-Lauf ist die
Szene abgedunkelt und die Begrüßung läuft.
