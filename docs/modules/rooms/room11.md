# Raum 11 (Modul `2379`)

Raumtabelle: Handler `2379:0015`, ANI-Ereignis `2379:0175`, Dialogereignisse `2379:01CE`, eine
Aktion `2379:0005` (Verb 0, Maske 0080: Baum −0xD, Rückgabe 10). Alle Nummern hexadezimal.
Port: `src/engine/m2379.cpp`. Test: `tests/re/test_room11_vs_original.py`.

## Variablen
Figur i = 0–4 (Ebenen 0xF2, 0xF0, 0xF4, 0xF6, 0xF8): Grundwert `2E70 + 2i`, Wunsch `2E7A + 2i`,
aktuell `2E84 + 2i`, Sprite `2E96 + 4i`. `DS:18AA` Modus (0 aus), `2E8E` letzter Typ-8-Wert,
`2E92` Gegenstand-0x11-Ablauf (0, 1 vorgemerkt, 2 ausgelöst, 3 fertig), `2E94` Sprecher wartet
auf Knoten 0xFA2, `2BB4` erster Besuch erledigt.

## Betreten (`2379:0015`)
Sprites holen. Erster Besuch (`2BB4 = 0`): Knoten 0x3E8–0x3EB sperren, `verb_set_target(0xFA0, 3, 0)`,
`2BB4 = 1`, Byte +12h des Sprites von `layer_set_frame(0xF9, 0)` = 0. Sonst Gruppen 0xF2, 0xF0,
0xF4, 0xF6, 0xF9 verstecken. Schleife: `2E94 ≠ 0` und Spielfigur auf 0xFA2 → `2E94 = 0`, Sprecher 0 fortsetzen.

## ANI-Ereignis
−2: `2E92 = 0`, Gegenstand 0x11. −1: bei `2E92 = 2` Figur 0 Sequenz 6; `2E92 = 3`, Geräusch 7,
Gruppe 0xF9 verstecken, `dlg_set_1ec2(1)`.

## Dialogereignisse (Sprungtabelle `0535`)
- Typ 0: a > 1 (vorzeichenbehaftet): Modus 1, `2E90 = 2E92 = 0`, alle Figuren Grundwert 0, aktuell 0,
  Sequenz 0; Grundwert Figur 1 = 1. Sonst Modus 0.
- Typ 4: a = 0xD → Wunsch Figur 0 = 6.
- Typ 5/6 (Modus ≠ 0): offener Gegenstand-Ablauf → Gegenstand 0x11, `2E92 = 0`; Modus 0; Wechsel Raum 1/Eingang 4.
- Typ 8: `2E8E = a`.
- Typ 9, Modus 1/3: `2E8E` ∈ {1, 3, 4} → Wort `2E78 + 2·2E8E` 0 → 1. Figuren 3…0: Wunsch ≠ aktuell →
  abspielen; Wunsch = Grundwert.
- Typ 9, Modus 2: Figur 1 bei Änderung abspielen, dann Wunsch = Grundwert. `2E8E = 2` → Figuren 4
  und 0 Wunsch 0, sonst 1 bzw. 4. Figur 4 abspielen. Figur 0 bei Änderung: `2E92 = 0` → abspielen,
  Wunsch 0; `2E92 = 1` → `2E92 = 2`. Figur 2 abspielen.
- Typ 7 (Modus ≠ 0, Tabelle `0517`): 0xA Modus 2, Figur 1 Grund/Wunsch 2, Figur 3 aktuell 0 und
  Sequenz 0, Byte +12h von 0xF9 = 1, Geräusch 5; 0xB Modus 3, Figur 1 Grund/Wunsch 1; 0xC Figur 1
  Wunsch 0; 0xD/0xE Figur 1 Grund/Wunsch 3/2; 0xF Figur 0 Wunsch 3; 0x10 `2E92 = 1`, Geräusch 0x1A,
  Figur 0 Wunsch 5; 0x11–0x15 Figur 2 Wunsch 2–6; 0x16 Byte +12h von `layer_set_frame(0xF9, 0)` = 0,
  Geräusch 6, Figur 2 Wunsch 7; 0x17 Spielfigur zu 0xFA1 (Richtung 1); 0x18 Spielfigur zu 0xFA2
  (Richtung 0), Sprecher 0 pausieren, `2E94 = 1`.

## Prüfstand
Aktion, ANI- und Dialogereignisse per Differenztest; Betreten nur per Codelesen (UNVERIFIED gegen das Original).
