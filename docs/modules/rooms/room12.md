# Raum 12 (Modul `23CD`)

Raumtabelle: Handler `23CD:0009`, ANI-Ereignis `23CD:00FF`, Dialogereignisse `23CD:0172`; keine
Aktionen. Alle Nummern hexadezimal. Port: `src/engine/m23cd.cpp`. Test: `tests/re/test_room12_vs_original.py`.

## Betreten (`23CD:0009`)
`2EBC = 0`. `2BA8 = 1`: Panel sperren, `2EB8 = layer_group_show(0x8D)`, Sequenz 0,
`verb_set_target(0xFA0, 2, 4)`, `2BA8 = 2`; sonst 0x8D verstecken. `2BD0 = 1`: Panel sperren,
`2EB4 = show(0xF0)`, `2EB0 = show(0x8E)`, Baum 5. Schleife: `2EBC ≠ 0` und gleich dem Knoten der
Spielfigur → Sprecher 0 fortsetzen, `2EBC = 0`.

## ANI-Ereignis
0x64: Geräusch 0xE, dann nach `rnd_range(0, 5)` (Tabelle `0166`): 0/1 → 0x13, 2/3 → 0x14,
4 → 0x13 zweimal, 5 → 0x14 zweimal. 0x65: Geräusch 0xA, Gruppe 0x12 zeigen.

## Dialogereignisse (Sprungtabelle `02C4`)
`2EAA` Wunsch, `2EAC` aktuell, `2EAE` Versatz/Modus (−2 inaktiv, −1 Spielerin, 0 Figur, 4 nach Abschluss).
- Typ 0: `2EAA = 2EAC = −1`; `a & 2` → `2EAE = −1`, `a & 4` → 0, sonst −2.
- Typ 5/6: `2EAE = −2` nichts; −1 → Wechsel Raum 1/Eingang 5; sonst Raum 1/Eingang 6.
- Typ 8: `2EAE > −1` → `2EAA = max(a, 0)`.
- Typ 9: bei Änderung `2EAC = 2EAA`, 0x8E Sequenz `2EAC`, 0xF0 Sequenz `2EAE + 2EAC`.
- Typ 7 (Tabelle `02BA`): 0xA 0x8D Sequenz 1; 0xB/0xC Spielfigur nicht auf 0xFA0/0xFA1 →
  `2EBC` = Knoten, Sprecher pausieren; 0xD `2EAE = 2EAA = 4`, Geräusche 0xC, 0xA, Gegenstand 0x27
  abgeben; 0xE Spielfigur zu 0xFA1 (Richtung 0).

## Prüfstand
ANI- und Dialogereignisse per Differenztest (vollständige Abdeckung); Betreten nur per Codelesen
(UNVERIFIED gegen das Original).
