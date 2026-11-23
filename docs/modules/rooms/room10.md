# Raum 10 (Modul `2340`)

Raumtabelle: Handler `2340:0018`, Dialogereignisse `2340:012A`, eine Aktion `2340:0008`
(Verb 0, Maske 0080: Baum −0xD, Rückgabe 10). Alle Nummern hexadezimal.
Port: `src/engine/m2340.cpp`. Test: `tests/re/test_room10_vs_original.py`.

## Betreten (`2340:0018`)
Sprites der Ebenen 0xF4, 0xF0, 0xF2, 0xF6 nach `2E60 + 4i` (Figur i = 0–3). `DS:2BC0 ≥ 4`: alle vier
Gruppen verstecken. Sonst: Sprecher 1 auf (0xC8, 0x46), Sprecher 3 auf (0x118, 0x46), Knoten
0x3E8 und 0x3E9 der Spielfigur sperren, `dlg_say_slot1_random(0, 4, 1)`. Standardschleife.

## Dialogereignisse (`2340:012A`)
Nur bei Slot ≠ 0. Pro Figur i: besetzt `2E42 + 2i`, vorgemerkt `2E4A + 2i`, Sequenz `2E52 + 2i`.
`2E5A` = Wert des letzten Typ-8-Ereignisses, `2E5C` = zuletzt angewandter Wert, `DS:18A8` = Modus.
- Typ 0: Modus 1, `2E5C = 0`, alle Figuren nicht besetzt, Sequenz 0.
- Typ 8: `2E5A = a`.
- Typ 9 nach Modus (Tabelle `0379`):
  - 1 und 4: bei geändertem Wert alle Figuren auf `2E5A`.
  - 2: bei geändertem Wert freie Vormerkungen der Figuren 0–2 auf `2E5A`. Danach für vorgemerkte
    Figuren: nicht besetzt → abspielen; Vormerkung = `2E5A`, falls verschieden, sonst 0.
  - 3: bei geändertem Wert Figur `2E5A − 1` auf Sequenz 5. Der Index wird nicht geprüft
    (Original; bei 0 liegt das Ziel bei `2E50`/`2E5C`).
- Typ 7 (nur Modus ≠ 0, Tabelle `0369`): 0xA Modus 2, Figur 3 Sequenz 5; 0xB `2E5C = 0`, Modus 3;
  0xC Modus 4; 0xD/0xE Figur 2 besetzt, Sequenz 7/6; 0xF Figur 2 frei, vorgemerkt `2E5A`;
  0x10 Figur 1 besetzt, Sequenz 6; 0x11 Figur 1 frei, vorgemerkt `2E5A`.

## Prüfstand
Aktion und Dialogereignisse per Differenztest; Betreten nur per Codelesen (UNVERIFIED gegen das Original).
