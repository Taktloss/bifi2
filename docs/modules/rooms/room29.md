# Raum 29 „08-15“ (Modul `26EB`)

Raumtabelle: Art 1, Aktionstabelle `3446:0AE0` (4 Einträge), Handler `26EB:0058`,
Dialogereignisse `26EB:014B`, ANI-Ereignis `26EB:010B`. Alle Nummern hexadezimal.
Port: `src/engine/m26eb.cpp`. Test: `tests/re/test_room29_vs_original.py`.
`26EB:0000…000C` gehört noch zum vorigen Modul.

## Variablen
| Var | Bedeutung (aus dem Code) |
|---|---|
| `2BDA` | Gegenstand 0x26 an 0xA2 benutzt |
Raumlokal: `2F7C` (zuletzt hervorgehobene Figur), `2F7E` Pausenzustand (−1/−2 Dialog wartet auf
ANI-Ereignis 100, 0xFA0 = wartet, bis die Spielfigur Knoten 0xFA0 erreicht), `2F80`/`2F84`/`2F88`
Gruppen 0xF2/0xF1/0xF0.

## Betreten (`26EB:0058`)
`room_enter`, `200E = 200C`, `room_setup(200C, 200A)`; Gruppen 0xF2, 0xF1, 0xF0 zeigen (Zeiger nach
`2F80`, `2F84`, `2F88`); `dlg_say_slot1_random(0, 1, 1)`; `room_show`, `200A = 0`. Schleife:
Eingabe; ist `2F7E > 0` und der Knoten der Spielfigur (`DS:1796`) gleich `2F7E`:
`dlg_slot_resume(0)`, `2F7E = 0`. `game_frame` bis `200A ≠ 0`; Ende wie üblich.

## Aktionen
| Handler | Verb, Objekt | Wirkung |
|---|---|---|
| `000D` | ansehen 0xA2; benutzen 0xA2 | Baum 4 (`2BDA = 0`) bzw. 5 |
| `0028` | benutzen 0x26 mit 0xA2 | `2BDA = 1`, Baum 6 |
| `003D` | benutzen 0x26 mit beliebigem Objekt | Zufallsbaum `rnd_range(−0x25, −0x23)` (globale Bäume) |
Rückgabe 10.

## ANI-Ereignis (`26EB:010B`)
- 100: ist `2F7E < −1`: `dlg_slot_resume(0)`. Dann `2F7E = 0`.
- 101: `2D4A = 0xFA0`, Spielfigur läuft zu Knoten 0xFA0 (Richtung 0).

## Dialogereignisse (`26EB:014B`, Sprungtabelle `0295`; `a` = Wert, `slot` = drittes Argument)
- Typ 0: ist `slot ≠ 0`: `2F7C = −1`.
- Typ 4: 0x27 → Gegenstand 0xE.
- Typ 7 (0xA–0xD, Tabelle `028D`): 0xA → `2F7E = −1`, Ebene 0xA2 Bild −1 und Sequenz 0, Geräusch 0x1C;
  0xB → ist `2F7E < 0`: `dlg_slot_pause(0)`, `2F7E = −2`, sonst `2F7E = 0`; dann zweimal Geräusch
  0x2B, Gegenstand 0x26 abgeben; 0xC → Sprite 0xA2 Sequenz 1, Geräusch 0x2C; 0xD → Sprite 0xA2
  Sequenz 2, Geräusch 0x1C, `2F7E = 0xFA0`, `dlg_slot_pause(0)`.
- Typ 8: ist `slot ≠ 0` und `a ≠ 2F7C`: für i = 2, 1, 0 (Schleife `di = 3; while (di--)`) Sequenz
  `(i + 1 = a) ? 1 : 0` auf Gruppe `DS:2F80 + 4·i` (0xF2, 0xF1, 0xF0); dann `2F7C = a`. Wert `a`
  1–3 hebt also eine der drei Figuren hervor.
- Typ 1–3, 5, 6: nichts.
