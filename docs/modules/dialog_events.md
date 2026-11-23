# Dialogereignisse an die Raummodule (XP01 `180C` → Raumtabelle +38)

Die Dialogmaschine (`180C`, Format: [../formats/resources.md](../formats/resources.md)) ruft
über den Zeiger `DS:1EAC` den Rückruf `room_dialog_event` (`19B6:186C`), der an den
Handler des aktuellen Raums (`DS:1ECE`, Raumtabelle +38) weitergibt:
`handler(int typ, int a, int b)` (far, cdecl). `b` ist meist der Sprechblasen-Slot
(0 oder 1, Slotfelder je 0x4A Byte ab `DS:1E18`; Slot 0 = Auswahl/Spielerdialog; es gibt nur
zwei Slots, siehe [dialog.md](dialog.md)).

| Typ | a | b | Auslöser (Beleg) |
|---|---|---|---|
| 0 | Sprecher-Bitmaske des Baums (Bit *n*−1 = Sprecher *n*) | Slot | Baum gestartet; vorher Typ 6 für verdrängte Slots (`dlg_tree_speakers` `180C:0194`) |
| 1 | Slot | Slot | Auswahlmenü erscheint (`dlg_step` `0D84`, Modus 4) |
| 2 | Sprecher des Knotens − 1 (Knotenflags & 0x0F, minus 1) | Slot | Sprechblase eines Knotens erscheint (`dlg_step` `0D93…0DCF`) |
| 3 | 0 | Slot | Auswahl beendet (`0BFD`, nach Typ 9 mit a = −1) |
| 4 | Ereigniswert des Knotens (`DS:1764`) | Slot | Knoten mit Ereignis erreicht (`09BC`, `0C90`, `0D53`) |
| 5 | Slot | Slot | Baum regulär zu Ende (`dialog_update` `1265`) |
| 6 | Sprechermaske (bei Verdrängung) bzw. Slot | Slot | Slot abgebrochen/beendet (`017A`, `1354`) |
| 7 | *n* | Slot | Steuercode `03 n` mit *n* = 0 oder > 4 im Text (`dlg_text_ctrl` `0262`, auch in `DS:1766`) |
| 8 | Sprecher des Slots (`1E1C`), bei Menü −1 | Slot | Textzeile beginnt (`01DF`; Menü `0AFB`) |
| 9 | wie 8 | Slot | Textzeile zu Ende (`\0`, `0214`; Menü `0BE8`) |

## Globale Vorverarbeitung in `room_dialog_event` (`19B6:186C`)
Vor dem Raumhandler (der danach **immer** mit denselben Argumenten aufgerufen wird,
`19F7…19FC`) behandelt der Rückruf die Typen 4–8 (Sprungtabelle `19B6:1A6B`):
| Typ | Bedingung | Wirkung |
|---|---|---|
| 4 | a = 10 / 11 / 12 | Gegenstand 9 entfernen / 10 hinzufügen / 10 entfernen |
| 5, 6 | b = 0, `DS:1ECC ≠ 0`, Figur im Zustand 10 (`DS:1780`) | Laufen stoppen (`walk_stop`, Richtung `DS:1ECA`), `DS:1ECC = 0` |
| 7 | n = 50…59 | Geräusch abspielen (`19B6:184D` → `snd_play_sfx`, Tabelle `DS:1F4A`): Geräusch 5, 6, 7, 8, 9, 10, 12, 11, 13, 14 (56/57 vertauscht) |
| 7 | n = 90…93 | Blickrichtung n−90 → `DS:1ECA`; läuft die Figur (`DS:1796 ≠ −1`), sofort anhalten, sonst `DS:179C` setzen; `DS:1ECC = 0` |
| 7 | n = 94…97 | wenn `DS:1796 ≠ −1` und Zustand 0 oder 10: zu Knoten n−94 laufen; gelingt das: `DS:1ECC = 1`, `DS:1ECA = DS:179A / (DS:1783 + 1)` (`19B9 → 19E6`) |
| 7 | n = 98, 99 | wie oben zu Knoten n−98, `DS:1ECC = 2` |
| 8 | b = 0, `DS:1ECC = 2`, Zustand 10 | Laufen stoppen, falls `DS:1796 ≠ −1`; `DS:1ECC = 0` |

Port: `Xp01::room_dialog_event` (`m19b6.cpp`), geprüft über `test_glob_actions_vs_original.py`.
(Genaue Bedeutung von `DS:1780`/`1796`/`179A`/`1783` siehe Wegesystem, UNVERIFIED im Einzelnen.)

Typische Nutzung in den Raummodulen: 0/8/9 schalten Sprechanimationen der Figuren (Sprite-
Phasen), 4 löst Spielfolgen aus (Gegenstände geben/nehmen, Zustandsvariablen setzen),
7 setzt Gesten mitten im Text. Beispiel: [rooms/room04.md](rooms/room04.md).

## ANI-Ereignisse (`room_ani_event`, `19B6:1A75`)
ANI-Opcode 17 ruft `room_ani_event(sprite, wert)`. Zuerst wirkt die globale Vorverarbeitung,
`t = Sprite-Kennung (+13h) − 72h` (Türen 72h…7Bh):
| Wert | Wirkung |
|---|---|
| 1 | `dlg_set_1ec2(1)` |
| 2 | Türgeräusch: Kennung 72h/73h → Geräusch 11h, 7Bh → 12h |
| 3 | t 0/1: 11h, 14h; t 7: 18h, 0Eh; t 9: 12h |
| 5 / 6 | Dialog-Slot 0 anhalten / fortsetzen |
| 8 | t 7: 1Fh. Sonst t 0/1: 10h, t 9: 12h, dann jeweils 3. Danach weiter wie Wert 2 (Durchfall im Original). |
| 9 | t ≠ 7: t 0: 11h; t 0/1: 10h; t 9: 12h; dann 4 |

Danach gilt: `DS:2D6C = 0`, falls gleich dem Wert. Zum Schluss wird **immer**
`DS:1ED2(sprite, wert)` aufgerufen (Raumtabelle +3C, Standard `19B6:1BD2`).
Port: `Xp01::room_ani_event`.
