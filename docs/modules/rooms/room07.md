# Raum 7 (Modul `21B0`)

Raumtabelle: Handler `21B0:0223`, ANI-Ereignis `21B0:0662`, Dialogereignisse `21B0:06B4`.
Alle Nummern hexadezimal. Port: `src/engine/m21b0.cpp`. Test: `tests/re/test_room07_vs_original.py`.

## Variablen
| Var | Bedeutung (aus dem Code) |
|---|---|
| `2BA6` | Szenenfortschritt; 3–6 wählen den Aufbau beim Betreten (Sprungtabelle `065A`) |
| `2BA3`, `2BA4`, `2BA5` | Dialogzähler |
| `2BA7` | 0 → mit Gegenstand 0x18 Ablauf 6, sonst 8 |
| `2DD2` | Ablaufzustand der Figur 0xF2 (`2DBA`), 0–15 |
| `2DD0` | Figur trug Gegenstand 0x18 (1) bzw. 0x17 (0) |
| `2DCE` | Geräuschkulisse 0x10 oder 0x1F (0 = aus) |
| `2DB4` | Anzahl mitsprechender Gruppen (0, 1, 3); Zeiger `2DC2/2DC6/2DCA` = Gruppen 0xF3, 0x98, 0x94 |
| `2DB6`, `2DB8` | zuletzt gesetzte Sequenz von Figur 0xF2 bzw. der Gruppen |
| `2DBE` | Sprite von Ebene 0xF1 |

## Betreten (`21B0:0223`)
`2DD2 = 0` (vor `room_enter`), `room_setup`, dann nach `2BA6`:
- 3: Panel sperren, 0xF3/0x98/0x94/0xF6 zeigen. Mit Gegenstand 0x18 oder 0x17: `2DD2 = 3`,
  `2D4A = 0xFA0`, Spielfigur zu 0xFA0 (Richtung 0); sonst `2DD2 = 2`, Baum 2.
- 4: Panel sperren, die vier Gruppen verstecken, `2DBE = layer_set_frame(0xF1, −1)`, `2BA6 = 5`, Baum 0xB.
- 5: 0xF1 Sequenz 1, Gruppe 0xF0 zeigen, Sequenz 0. 6: 0xF1 Sequenz 1, 0xF0 verstecken.
- sonst: Panel sperren, `2DD2 = 1`, `dlg_say_next_obj(0xFA1, 1, &2BA3, {0, 1})`, 0xF3 zeigen,
  0x98/0x94/0xF6 verstecken, `2BBE` 0 → 1.

## Schleife
Nach `2DD2` (Sprungtabelle `0642`), Knoten = Wort +28h der Figur:
- 3: Spielfigur auf 0xFA0 → Figur 0xF2 holen, Sprecher 0, auf Graph 1 Knoten 0xBB8; Gegenstand 0x18
  abgeben (`2DD0 = 1`, `2DD2` = 6 oder 8 nach `2BA7`) oder 0x17 (`2DD0 = 0`, `2DD2 = 4`); Figur zu 0xBB9 (Richtung 2).
- 4/6/8 an 0xBB9: `2DD2` 5 mit nächstem aus {3, 8} (`2BA4`) / 7 mit {4, 5, 6} (`2BA5`) / 9 mit Baum 7.
- 10 an 0xBBA: `2DD2 = 0xB`, Sprecher 0 fortsetzen.
- 13 an 0xBB8: Sprecher 0 = Spielfigur, Figur lösen, Gegenstand zurück (0x18 oder 0x17), `exit_walk_start(0x6E)`, `2DD2 = 0xE`.
- Geräusche: `2DCE = 0x1F` und `1CF6 > 0x1E`: 0x25, bei `rnd_range(0, 5)` ≤ 2 zusätzlich 0x26 + r;
  `2DCE = 0x10` und `1CF6 > 0x14`: 0x22. Danach jeweils `1CF6 = rnd_range(0, 0xA)`.
Beim Verlassen: Gegenstand 0x2E → 0x2D.

## Aktionen (Rückgabe immer 10)
| Handler | Wirkung |
|---|---|
| `000F` | Baum 0xC, Gegenstand 0x14 → 0x2C, Geräusche 0x25–0x27 |
| `0043` | Baum 0xD, benutzten Gegenstand (`2D3C`) entfernen, Geräusche 0x25–0x27, 0x14 aufnehmen |
| `007D` | mit 0x1B: Baum 0x12, 0x2C/0x2D/0x2E entfernen, 0x14 aufnehmen, Geräusche 0x25–0x28; sonst Baum 0xE, 0x2C/0x2D entfernen, 0x2E aufnehmen |
| `00FA` | Baum 0xF, Geräusche 0x28, 0x27, 0x29 → 0x2A |
| `012A` | Baum 0x10, Geräusch 0xA, 0x2A → 0x29 |
| `0152` | Baum 0x11, 0x2A → 0x29 |
| `0172` | Baum 9, 0x1A → 0x1B |
| `0192` | Baum 0xA |
| `01A2`, `01ED`, `0208` | `rnd_range(−0x33, −0x32)`, `(−0x20, −0x1E)`, `(−0x25, −0x23)` |
| `01BD`, `01CD`, `01DD` | Baum −0x18, −0x17, −0x19 |

## ANI-Ereignis
0x64: Geräusche 0x22, 0x23, 0xF0 Sequenz 1, `2DCE = 0`. 0x66: Geräusch 0x25, Panel freigeben.

## Dialogereignisse (Sprungtabelle `0A71`)
- Typ 0: `2DB8 = 2DB6 = −1`, `2DB4 = 0`; Rollenbits nach `2DD2` (Tabelle `0A57`, 1–13:
  4, 0, 0, 14, 16, 14, 16, 14, 16, 14, 29, 29, 14; sonst 0). Bit 1/2: Figur `walk_stop` 3/2;
  Bit 4/8: 0xF3 Sequenz 0/4, `2DB4 = 1`; Bit 0x10/0x20: 0x98 und 0x94 Sequenz 0/4, `2DB4 = 3`.
- Typ 5/6: `2DB4 = 0`; `2DCE = 0x1F` → 0.
- Typ 9 (a < 0 → 0; Tabelle `0A3D`): Zustände 1, 2, 4–8, 13: Gruppen auf a; 9: zusätzlich Figur
  `sprite_play_seq_any(a)`; 10: Gruppen auf 4; 11: Figur 4 (a = 0) oder 5, Gruppen auf 4;
  12: a = 0 → a = 4, Figur 4; sonst Figur 5 (bei `2DB6 ≠ 5`), gespeichert wird aber a (Original);
  Gruppen auf a. Die Gruppen werden nur gesetzt, wenn der Wert sich gegenüber `2DB8` ändert.
- Typ 7 (Tabelle `0A11`): 0xA `exit_walk_start(0x6E)`; 0xB Figur zu 0xBB8, `2DD2 = 0xD`;
  0xC Gegenstand 0x18, `2BA6 = 4`, Wechsel Raum 1/Eingang 1; 0xD Figur zu 0xBBA (Richtung 3),
  Sprecher 0 pausieren, `2DD2 = 0xA`; 0xE `2DB8 = −1`, `2DD2 = 0xB`; 0xF `2DD2 = 0xC`;
  0x10 `2DD2 = 0xF`, `2DCE = 0x10`, `1CF6 = 0`, 0xF1 Sequenz 0, Geräusch 0x22;
  0x1E Geräusche 0x25, 0x23, 0x23, 0xF0 verstecken, `2BA6 = 6`; 0x1F Geräusch 0x25, `2DCE = 0x1F`, `1CF6 = 0`.

## Prüfstand
Aktionen, ANI- und Dialogereignisse per Differenztest. Betreten und Schleife (Ablauf der Figur
0xF2, Geräusche) sind nur per Codelesen portiert (UNVERIFIED gegen das Original). Im Engine-Lauf
startet die Begrüßung.
