# Raum 8 (Modul `2258`)

Raumtabelle: Handler `2258:0005`, ANI-Ereignis `2258:0252`, Dialogereignisse `2258:035E`; keine
Aktionen. Alle Nummern hexadezimal. Port: `src/engine/m2258.cpp`. Test: `tests/re/test_room08_vs_original.py`.

## Variablen
| Var | Bedeutung (aus dem Code) |
|---|---|
| `2BA8` | < 3: erster Besuch (nur Figur 0xF1, Bäume 0–2 über `2BA9`) |
| `2BAC` | Szenenstand 0/1/2 |
| `2BAA`, `2BAB` | Dialogzähler; `2BAB` dient zugleich als Merker (0 → Baum 9/0xD) |
| `2DEA + 4i` | Sprite der Gruppe 0xF1 + i (i = 0–3) |
| `2DFA + 4i` | Zeiger auf Sequenztabelle (Bytes in `3446:0360…037E`) oder null |
| `2DE0 + 2i`, `2DD8 + 2i` | Sequenz gewünscht/aktuell |
| `2DD4` | Abschluss beim nächsten Dialogende (Dialog 7/0x13) |
| `2DD6` | Countdown für ANI 0x65/0x66 |
| `2DE8` | Sprecher pausiert, bis die Spielfigur einen Knoten > 0 erreicht |

## Betreten (`2258:0005`)
- `2BA8 < 3`: Panel sperren, Tabelle 0 = `3446:0360`, nächster aus {0, 1, 2} (`2BA9`), Gruppe 0xF1 zeigen.
- sonst nach `2BAC`:
  - 0: Panel sperren, Tabelle 0 = `3446:0360`, Gruppen 0xF1–0xF4 zeigen, nächster aus {6, 7, 8} (`2BAA`), `2BAB = 1`.
  - 1: wie 0 ohne Dialog. Mit Gegenstand 0x1D: Wort +0C des Sprites von 0xF5 in +0A/+0C der Sprites
    0xC8–0xCE (falls vorhanden) kopieren, Baum 0xD (`2BAB = 0`) oder 0xE, `2BAC = 2`.
    Ohne: `2BAB = 0` → Baum 9, `2BAB = 2`; sonst nächster aus {9, 0xA, 0xB, 0xC} über `2BAB`.
  - 2: Tabellen null, Gruppen 0xF1–0xF4 verstecken.
- Schleife: `2DE8 ≠ 0` und Knoten der Spielfigur (`1796`, vorzeichenbehaftet) > 0 → Sprecher 0 fortsetzen, `2DE8 = 0`.

## ANI-Ereignis
- 0x64: Geräusch `0x20 + rnd_range(0, 2)`.
- 0x65: Geräusch 0x23 (bei `rnd_range(0, 4)` ≤ 1) oder `0x20 + rnd_range(0, 3)`; dann Countdown
  `2DD6` (Wert vor dem Herunterzählen > 0 → fertig). Abgelaufen: `2DD6 = 7`, 0xF5 und 0xC8–0xCE
  Sequenz 1, Geräusch 0x15 zweimal, Gruppe 0xF6 zeigen, Gruppe 0 Sequenz 6, Tabelle 0 = `3446:0366`.
- 0x66: Countdown wie oben; abgelaufen: Cursor zeigen, Baum 5.

## Dialogereignisse (Sprungtabelle `0683`)
- Typ 0: `a & 0x1C` → Tabellen 1–3 = `0372` (Spielfigur auf Knoten 0xF0) bzw. `036C`, `0378`, `037E`;
  Gruppen 1–3 Sequenz 0 und Werte 0. Sonst Tabellen 1–3 null. `a & 2`: Gruppe 0 Werte = erstes Byte
  der Tabelle 0 (ohne Nullprüfung, Original); sonst Tabelle 0 null.
- Typ 5/6: Gruppen mit Tabelle auf deren erstes Byte, Tabelle null; alle Werte −1. Bei `2DD4 ≠ 0`:
  `cursor_disable`, `2DD6 = 7`, Spielfigur `walk_stop(…, 3)`, alle Gruppen/0xF5/0xC8–0xCE Sequenz 0, `2DD4 = 0`.
- Typ 8: Gruppen mit Tabelle: Wunsch = Byte `Tabelle[a + 1]`. Typ 9: Wunsch ≠ aktuell → abspielen.
- Typ 7 (Tabelle `0667`): 0xA `exit_walk_start(0x6F)`; 0xB Wechsel Raum 1/Eingang 2; 0xC–0xE
  Spielfigur zu 0xF0 (Richtung 1), 0xF1 (3), 0xFA0 (1) mit `2D4A`; 0xF–0x11 Sprecher pausieren,
  `2DE8` = 0xF0/0xF1/0xFA0; 0x12 Gruppe 0x1D zeigen, Gegenstand 0x1D abgeben; 0x13 `2DD4 = 1`;
  0x14/0x15 `2DE2` = 7/6; 0x16 `2DE0 = 0xC`; 0x17 `2DE4 = 6`.

Dazu portiert: `19B6:1826 cursor_disable` (`DS:1ED6 = 0`, `cursor_hide`, `cursor_unfreeze`).

## Prüfstand
ANI- und Dialogereignisse per Differenztest (vollständige Abdeckung). Betreten nur per Codelesen
(UNVERIFIED gegen das Original); im Engine-Lauf startet der Dialog.
