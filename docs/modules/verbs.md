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
Rückgaben der Bewertung nach Hover/Klick (`0A2F`): 0xFFFF oder 2 → `2D44 = 1`
(keine passende Aktion), 5 → 4, 7 → 5, sonst 3 bzw. bei Hover 2.
Verb 4 hat einen Sonderfall: findet sich keine Ein-Objekt-Aktion, wird Verb 5
(Zwei-Objekt-Variante) probiert (`0781`). UNVERIFIED: 4 = Benutzen, 5 = Benutzen mit.

## Laufen zum Objekt (`068A`)
Zonenwort `+10`: Bits 15/14 = Art. `0x4000`: Laufziel = Knoten `& 0x3FFF`.
`0x8000`: Objektkennung `& 0xFF`, Blickrichtung Bits 12–13; steht die Figur
(`DS:1796`) schon dort, nur drehen (`walk_stop`). Sonst `walk_start(Figur DS:176E, Ziel,
Richtung)`, Ziel in `2D4A`. Inventargegenstände (< 0x30) brauchen kein Laufen.
