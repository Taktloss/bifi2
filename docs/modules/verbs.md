# Verb-/Objektsteuerung (XP01 `19B6`)

Belege: `input_process` (`19B6:0FB3`), `object_hover` (`0A2F`), `object_select` (`0C7A`),
Hilfsfunktionen `0042`, `064B`, `068A`, `0768`, `07EF`, `085E`, `08A7`, `098D`.
Aktionstabellen und Dispatcher: [actions.md](actions.md). Gesamtbild: [../GAMELOGIC.md](../GAMELOGIC.md).

## Zustand (DGROUP)
| Adresse | Inhalt |
|---|---|
| 2D38 | aktuelles Verb (1–14; 0 = keins) |
| 2D3A | Modus (s. u.) |
| 2D3C / 2D3E | Objekt 1: Nummer (< 0x30 Inventar, sonst Zonen-Kennung; 0x7FFF = „nichts“) / Zonen-High-Byte & 0F |
| 2D40 / 2D42 | Objekt 2 (wie oben) |
| 2D44 | Bewertung des Objekts unter dem Cursor (Rückgabe des Dispatchers, s. u.) |
| 2D46 | Warte-/Sperrbits (0x02 Leiste aus, 0x10/0x20/0x40/0x80/0x100 Wartebedingungen, gesetzt über Rückgabewerte 8–12) |
| 2D48 | gemerktes Verb (für Rücksprung nach Hover) |
| 2D4A | Laufziel (Knoten bzw. Objekt), 0 = keins |
| 2D4E/2D50 | zuletzt behandelte Zone (far) |
| 2D56/2D58, 2D5A/2D5C | Texte (Namen) von Objekt 1/2 (far) |
| 2D5E/2D60, 2D62/2D64 | Zone von Objekt 1/2 (far) |
| 2D66/2D68 | Abbruch-Rückruf für laufende Aktionen (Modus ≥ 4), z. B. `19B6:0465` |
| 2D6E | Neuzeichnen der Statuszeile anfordern (1/2/3) |

`verb_state_reset` (`0042`) setzt alles auf 0, `2D46 &= 0xFE0E`, `2D6E = 2`.

## Verbnummern
Belegt über die Formattabelle der Statuszeile `DS:116A` (14 far Zeiger, Index `2D38`,
`19B6:14CD…14D8`); hier funktional umschrieben:
| Verb | Bedeutung | Verb | Bedeutung |
|---|---|---|---|
| 1 | ansehen | 8 | einschalten |
| 2 | nehmen | 9 | geben (Objekt 1 an Objekt 2) |
| 3 | sprechen mit | 10 | essen |
| 4 | benutzen | 11 | werfen |
| 5 | benutzen mit (zwei Objekte) | 12 | durchgehen (Ausgang) |
| 6 | öffnen | 13 | drücken |
| 7 | schließen | 14 | Sonderfall Optionsmenü (Text statt Format) |
Verb 4 → 5 bei Ein-Objekt-Fehlschlag siehe unten. Die Zonen-Standardtexte 2–6 passen dazu
(Verben 6, 4, 1, 7, 2 = öffnen, benutzen, ansehen, schließen, nehmen).

## Modus `2D3A`
| Wert | Bedeutung (aus den Übergängen) |
|---|---|
| 0 | kein Verb gewählt |
| 1 | Verb gewählt (Klick auf Verb, `19B6:108B`/`1375`) |
| 2 | Verb gewählt, Objekt 1 erneut angeklickt (`0CCE`) – UNVERIFIED Unterschied zu 1 |
| 3 | wartet auf Objekt 2 (Rückgabe 6, `08F8`; nach `0768`) |
| 4, 5 | Figur läuft zu Objekt 1 (`07EF`: 4, bei Modus 2 → 5) |
| 6 | Figur läuft zu Objekt 2 (`07EF` bei Modus 3) |
| 7 | Aktion wird ausgeführt (Handler läuft) |
| 8 | Aktion läuft nach: wartet, bis die Bedingungen aus `2D46` erfüllt sind (s. u.) |

Je Bild prüft `verb_poll` (`098D`, Sprungtabelle `0A25`) mit dem Ergebnis von `180C:0F22`
(Dialog aktiv, UNVERIFIED): Modus 4–6 und Figur auf einem Knoten (`DS:1796 ≠ −1`) und
Ergebnis ≤ 0 → Ankunft (`08A7`); Modus 7 → 8; Modus 8 → Reset (`064B(0)`), sobald
**eine** Bedingung gilt (`09BE…09FF`, in dieser Reihenfolge geprüft): `2D46 & 0x10` und
Ergebnis ≤ 0; `0x20` und `DS:2D6A = 0`; `0x100` und `DS:2D6C = 0`; `0x80` und Figur auf
einem Knoten (`DS:1796 ≠ −1`); kein Bit aus `0x1F0` gesetzt. Bit `0x40` allein wird hier
nie erfüllt (muss von anderer Stelle gelöscht werden; Stelle UNVERIFIED).
Übergänge bei Ankunft (`08A7`): Modus 4/5 → 7, Dispatch mit Ereignis **4** (Ausführen); Rückgabe 6 → Modus 3
(zweites Objekt nötig); Modus 6 → 7, Dispatch mit Ereignis **0x20** (Ausführen mit zwei
Objekten); ohne Laufziel aber laufender Figur: Ereignis **0x1080**, sonst **0x80**.
Der Rückgabewert geht an `085E`: 8 → `2D46 |= 0x40`, 9 → `0x80`, 10 → `0x10`,
11 → `0x20`, 12 → `0x100`, sonst `verb_state_reset`.

## Ereignisbits beim Dispatch (Parameter von `actions_dispatch`)
| Bits | Anlass | Beleg |
|---|---|---|
| 0x0001 | Objekt 1 wird überfahren (Hover, ohne Verbvergleich) | `0ACA` |
| 0x0002 | Objekt 1 angeklickt | `0B4E` |
| 0x0010 | Objekt 2 angeklickt | `0C2A` |
| 0x0008 | Prüfen, ob Verb sofort mit zweitem Objekt weiterläuft | `0768` |
| 0x2030 | Abfrage (ohne Handleraufruf) mit Verb 5 statt 4 | `078E` |
| 0x1004 / 0x1020 | Abfrage: gibt es eine Aktion für 1 bzw. 2 Objekte? | `0810`, `0836` |
| 0x0004 | Ausführen (ein Objekt) | `08E0` |
| 0x0020 | Ausführen (zwei Objekte) | `094E` |
| 0x0080 / 0x1080 | Ankunft ohne Objekt | `096B`, `0978` |

Bits 0x1000/0x2000 (bzw. 0x3000): nur prüfen, Handler nicht aufrufen (`1E40:019E`).
Rückgaben der Bewertung in `object_hover` (`0A2F`), Ergebnis nach `2D44`:
| Modus | Ereignis | Rückgabe → `2D44` |
|---|---|---|
| 0 | 1 | 0xFFFF oder 2 → 1 (keine Aktion, Gruppe und Name gelöscht); sonst 2 |
| 2 | 2 | 2 → 1; 5 → 4; 7 → 5; sonst (auch 0xFFFF) 3 |
| 3 | 0x10 | 2 → 1; 5 → 4; 7 → 5; sonst 3 |
Verb 4 hat einen Sonderfall: findet sich keine Ein-Objekt-Aktion, wird Verb 5
(Zwei-Objekt-Variante) probiert (`0781`). UNVERIFIED: 4 = Benutzen, 5 = Benutzen mit.

## Laufen zum Objekt (`068A`)
Zonenwort `+10`: Bits 15/14 = Art. `0x4000`: Laufziel = Knoten `& 0x3FFF`.
`0x8000`: Objektkennung `& 0xFF`, Blickrichtung Bits 12–13; steht die Figur
(`DS:1796`) schon dort, nur drehen (`walk_stop`). Sonst `walk_start(Figur DS:176E, Ziel,
Richtung)`, Ziel in `2D4A`. Inventargegenstände (< 0x30) brauchen kein Laufen.

## Eingabeschritt `input_process` (`0FB3`)
1. `timer_watchdog`, `di = dlg_input()` (`180C:0F22`), `verb_poll(di)`.
2. `DS:200A ≠ 0` (Spielende) → 1.
3. Leiste gesperrt (`2D46 & 2`): nur Debug (`1F38 & 1`, Taste `0x303`) entsperrt; → 1.
4. `panel_hit` > 0: `2D4E = 0`, Statuszeile neu.
   - Verbknopf (> 0x100, Verb = Low-Byte), Sprungtabelle `13C4` nach Modus:
     - 0/1/3 → Modus 2, Verb setzen, Objekt 1 löschen.
     - 2: anderes Verb → setzen; gleiches Verb → Modus 1.
     - 4–6 bzw. 8: Abbruch `064B(1)` bzw. `064B(2)`, bei Erfolg Modus 1 mit dem Verb.
     - 7: nichts.
   - Gegenstand (1…0x100) → `object_select(id, NULL)`.
   - Rückgabe 0.
5. Sonst Ereignisart `DS:19A6` (Tabelle `13B2`, Index `19A6 + 1`):
   - −1 = Taste `DS:19AA`, Tabelle `CS:139A` (6 Tasten) mit Sprungzielen dahinter:

     | Taste | Wirkung |
     |---|---|
     | 0x100 | Esc: `064B(1)`; bei Erfolg `panel_lock`, Verb 14, Rückruf `2D66 = 19B6:0465`, `2D6E = 3`, Modus 7, Wartebits gelöscht; steht die Figur nicht auf einem Knoten, `2D46 |= 0x80` |
     | 0x105 | Tab: `cursor_next_zone` |
     | 0x302 | Debug (`1F38 & 1`): `debug_room_select` (`04CA`); ≠ 0 → Rückgabe 0 |
     | 0x30A | Debug (`1F38 & 1`): `200A = −1`, `200C = −2` (Spiel beenden) |
     | 0x401 | `0DA7`: `timer_set_base_rate(−1)` (`29C8:166D`) |
     | 0x402 | Debug (`1F38 & 4`): alle Gegenstände 1…0x2F ins Inventar (`inv_add`) |

   - 5, 6, 7 = Klick (UNVERIFIED welche Taste): Zone unter dem Cursor (`DS:19B8`) mit Bit 15 → `object_select(id, Zone)`.
6. Hover: Hat `dlg_input` > 0 geliefert oder ist die Zone `19B8` dieselbe wie `2D4E` → 0.
   - `inv_hit`:
     - −1 → 0.
     - > 0 (Gegenstand) bzw. < 0 (Verbknopf `~v`) → `2D4E = 19B8`. Gegenstand: `object_hover(id, NULL)`. Verb < 15: in Modus 0/1 Reset, Verb setzen, Modus 1.
   - 0 (Raum): in Modus 1 Reset.
     - Zone mit Bit 15: `2D4E` = Zone, Zonentext `+16h` über `dlg_show_text(t, 0…)` (0 → `2D4E` löschen), ohne Text bei `di < 0` Slot 0 beenden; `object_hover`.
     - Keine Objektzone: bei `di ≠ 0` Slot 0 beenden, Modus ≤ 1 → Reset. Bei neuer Zone wird Zustand 4 zurückgenommen und Objekt 1 (Modus 0/2) bzw. 2 (Modus 3) samt Name gelöscht.

## Abbruch mit Esc (`action_escape`, `0465`)
Als Rückruf `2D66` eingetragen und von `064B` aufgerufen:
- Argument ≠ 0 (Klick auf anderes Objekt/Verb) → 0, die Aktion läuft weiter.
- Mit 0 aus `verb_poll`: Dialogslot 0 beenden. Ist die Aktion überspringbar (`2D46 & 8`, gesetzt von `1820`) und der Raum nicht 0x24, wird der globale Baum `~0x4B` gesprochen. Dann gilt Warten auf Dialog (`2D46 = (2D46 & FE0F) | 0x10`), der Rückruf wird entfernt, die Leiste entsperrt, Rückgabe 0.
- Sonst: ohne Bit 3 erst das Optionsmenü (`1C5E:0436`), dann `verb_state_reset`, Leiste entsperren (außer bei Spielende) und Rückgabe 1.

## Tab (`cursor_next_zone`, `0E8E`) und Zonenhilfen
- `room_exit_index(id)` (`0DB0`): `1 +` Index von `id` in den 16 Ausgangskennungen der Raumtabelle `3181:(Raum·44h + 9…)`, sonst 0.
- `zone_find_by_id(id)` (`0DE4`): aktive Zone (`+4` Bit 0) im MBX `DS:2D04` (Zonen 2Eh Byte, Anzahl `+6`) mit `(+10h & 80FFh) = id | 8000h`.
- `zone_next_nonexit(p)` (`0E40`): ab `p` entlang `+0` die erste aktive Objektzone, die kein Ausgang ist.
- Tab:
  - Steht der Cursor auf einer Objektzone, geht es zur nächsten Nicht-Ausgangszone dahinter.
  - Am Listenende, auf einem Ausgang oder ohne Zone geht es zum nächsten Ausgang ab dem aktuellen Ausgangsindex, dann zur ersten Objektzone der Liste `DS:0496`, dann zum ersten Ausgang.
  - Der Cursor springt auf die Zonenmitte (`+8 + (+0Ch >> 1)`, `+0Ah + (+0Eh >> 1)`).

## Port und Test
Port: `src/engine/m19b6.cpp`. Test: `tests/re/test_verbs_vs_original.py`.
- Der Test lädt Räume, setzt die Spielfigur und erzeugt synthetische Aktionstabellen. Die Handler sind Testrümpfe `mov ax, imm; retf` mit den Ergebnissen 0…13 (Probe: `Xp01::test_stubs`).
- Zufällig belegt werden Verbzustände, Zonen und Eingabeereignisse.
- Rückgabe 0xFFFF eines Handlers startet die Suche endlos neu und ist deshalb ausgenommen.
- Fälle, in denen `action_escape` den Baum `~0x4B` spricht, laufen im Original über das Befehlsbudget hinaus (`dlg_say` wartet Bild für Bild). Sie werden übersprungen.
- Noch nicht portierte Ziele brechen im Port ab: `debug_room_select`, Optionsmenü, `timer_set_base_rate`.

