# Raum 22 (Modul `256B`)

Raumtabelle: Handler `256B:02A5`, Dialogereignisse `256B:0379`, kein ANI-Ereignis.
Alle Nummern hexadezimal. Port: `src/engine/m256b.cpp`. Test: `tests/re/test_room22_vs_original.py`.

## Variablen
| Var | Bedeutung (aus dem Code) |
|---|---|
| `2BBF` | Zustand von Objekt 0x95 (0–4; Bild von Ebene 0x95 nach Tabelle `036F`) |
| `2BC6` | Bedingung für Zustand 4 beim Betreten (0 → `2BBF = 4`) |
| `2BD5`, `2BDB`, `2BC4` | Dialogzähler |
| `2BD4` | Gegenstand 9 bereits genommen |
| `2BA8` | 2 → Gruppe 0x8D sichtbar (`2F20`); Dialog Typ 4 Wert 0x19 setzt 3 |

## Betreten (`256B:02A5`)
`room_setup`; `2BA8 = 2` → `2F20 = layer_group_show(0x8D)`, Sequenz 0, sonst verstecken.
`2BC6 = 0` → `2BBF = 4`, Ebene 0x95 Bild 2. Danach Bild von 0x95 nach `2BBF`:
0 → 0, 1 → 1, 2 → −1, 3 → 1, 4 → 2, größer: unverändert. `room_show`, Standardschleife.

## Aktionen (Rückgabe 10, wenn nicht anders angegeben)
| Handler | Wirkung |
|---|---|
| `000A` | Baum nach `2BBF`: 0–3 → 0–3; 4 → 3 bei `2BC6 = 0`, sonst 4; größer: nichts |
| `0052` | 0 → nächster aus 5–8 (`2BD5`); 1 → Gruppe 0x17 zeigen, 0x95 Bild −1, `2BBF = 2`, Geräusch 3, 1; 4 → `2BBF = 3`, 0x95 Bild 1, Geräusch 3, 1; sonst Baum −0x4D |
| `00CA` | 2 → `2BBF = 1`, Gruppe 0x17 verstecken, 0x95 Bild 0, Geräusch 4, 1; 3 → `2BBF = 4`, 0x95 Bild 2, Geräusch 4, 1; sonst Baum −0x4A |
| `011B` | `2BBF = 0` → `2BBF = 1`, Baum 9; sonst Baum 0xA |
| `013B` | `2BBF = 0` → nächster aus 0xB–0xE (`2BDB`), 10; sonst 1 |
| `0165` | `2BBF = 0` → `rnd_range(0xF, 0x12)`, 10; sonst 1 |
| `018C` | nächster aus 0x14–0x18 (`2BC4`) |
| `01AC` | `2BD4 = 0` → `2BD4 = 1`, Gegenstand 9, Baum 0x19, 10; sonst 0 |
| `01D4` | `2BA6 = 3`, `2BA4 ≠ 0` und Gegenstand 0x17 → Baum 0x1A, 10; sonst 0 |
| `0202` | Gegenstand 0x17 vorhanden → 0; sonst aufnehmen, `2BBF = 3`, Gruppe 0x17 verstecken, 0x95 Bild 1, Geräusche 0xA, 0xB, 0xC, 1 |
| `0254` | `rnd_range(−0x25, −0x23)` |
| `026F` | ohne Gegenstand 0x17: wie `0202`; Rückgabe immer 0 |
| `0289` | `2BBF = 0` → `2D48 = 2D38 = 5`, 6; sonst 0 |

## Dialogereignisse (`256B:0379`)
Nur Typ 4 mit Wert 0x19: `2BA8 = 3`, Gegenstand 4 aufnehmen.
