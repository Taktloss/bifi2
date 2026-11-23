# Raum 4 (Modul `20BC`)

Raumtabelle: Art 1, Aktionstabelle `3446:0000` (11 Einträge), Handler in `20BC`
([../rooms.md](../rooms.md)). Objekte: Zone/Sprite **0x81** (Figur A),
Zone **0xA6** (Figur B, Sprecher 3). Gegenstände als Nummern (Inventar `1751`).
Alle Nummern hexadezimal (die Handlernamen `room04_act_v9_o21_o129` zählen dezimal: 21 = 0x15, 129 = 0x81, 166 = 0xA6). Dialogbäume als Raum-DLG-Nummern (`dlg_say`). Variablen: [../gamevars.md](../gamevars.md).
Verben: [../verbs.md](../verbs.md#verbnummern). Ereignisse: [../dialog_events.md](../dialog_events.md).

## Variablen
| Var | Bedeutung (aus dem Code) |
|---|---|
| `2B98` | in diesem Besuch schon mit A gesprochen (bei Betreten 0) |
| `2B99` | Zustand A: 0 Anfang, 1 nach Ereignis 3, 2 nach Übergabe von Gegenstand 0x15 |
| `2B9A` | Dialogzähler Gespräch mit A (Bäume 0–6); 0 = noch nie mit A gesprochen (löst beim Betreten das Gespräch aus) |
| `2BD1` | Fortschritt mit B, zugleich Dialogzähler (0–2 Einleitung, 3–9 Handlung) |

## Betreten (`room04_main`, `20BC:0196`)
1. `room_enter`, `room_setup(Raum, Ziel)`, `2B98 = 0`.
2. Sprite 0x81: `2B99 < 2` → Bild 5, Sequenz 0; sonst Bild 0x12, Sequenz 1.
3. Gruppe 0xA6 (`layer_group_show`):
   - `2BD1 ≤ 3`: Sequenz 1; besitzt man Gegenstand 0x21 → `2BD1 = 3`.
   - `4 ≤ 2BD1 ≤ 8`: aus 4 wird 5; Sequenz 2; hat man 0x29, aber nicht 0x2A → `2BD1 = 8`.
   - `2BD1 = 9`: Sequenz 0.
4. `room_show`. War `2B9A = 0` (erster Besuch): Figur läuft zu 0x81 (`walk_start`,
   Modus 7, Wartebit 0x10) und das Gespräch mit A startet automatisch
   (`room04_act_v3_o129`).
5. Hauptschleife bis Raumwechsel; danach `ani_save_state`, `room_leave`, `room_unload`.

## Aktionen (Aktionstabelle `3446:0000`)
| Handler | Verb, Objekt(e) | Wirkung |
|---|---|---|
| `00AB` | ansehen 0x81 | Baum 0x0D (`2B99 < 2`) bzw. 0x0E |
| `00C9` | sprechen 0x81 | `2B99 ≥ 2` → Baum 0x0B; sonst wenn `2B9A > 5` oder `2B98 = 1` → zufällig Baum 6–8 (`rnd_range(6, 8)`); sonst `2B98 = 1`, nächster Baum aus 0–6 (`dlg_say_next`, Zähler `2B9A`) |
| `0120` | geben 0x15 → 0x81 | `2B99 < 1` → Baum 9; dann Baum 0x0A in die Warteschlange; `2B99 = 2` |
| `0144` | geben (anderes) → 0x81 | Baum 0x0F (`2B99 < 2`) bzw. 0x10 |
| `0162` | benutzen 0x15 | wird zu „geben“ (Verb 9), Rückgabe 6 = zweites Objekt wählen |
| `0173` | benutzen (beliebig) | besitzt man Objekt 1: wie oben, sonst 0 (weiter mit Standard) |
| `000E` | sprechen 0xA6 | nach `2BD1` (Sprungtabelle `20BC:0087`): 0–2 → nächster aus Bäumen 0x11–0x13; 3, 5–7 → nächster aus 0x11, 0x12, 0x13, 0x14, 0x1A, 0x15, 0x16, 0x17 (Zähler läuft mit, bleibt bei 7); 4, 9 → Baum 0x1A; 8 → Baum 0x18 (hat 0x29) bzw. 0x19 (hat 0x2A) |
| `009B` | geben → 0xA6 | Baum 0x1B |

Rückgabe 10 (Aktion fertig, auf Dialogende warten) außer `0162`/`0173` (6 bzw. 0),
siehe [../verbs.md](../verbs.md).

## Dialogereignisse (`room04_dialog_event`, `20BC:030C`)
- Typ 0: merkt, ob Sprecher 3 (B) beteiligt ist (`DS:2D88`); Sequenzzustände `2D84/2D86 = −1`.
- Typ 5/6 (Ende): sprach A (`DS:2D8A`), Sequenz von A auf 3 (`2B99 < 2`) bzw. 4;
  war B beteiligt, Sequenz von B nach `2BD1` (Tabelle `0589`): 0–3 → 1, 4 → 0, 5–8 → 2, 9 → 0.
- Typ 8 (Zeile beginnt): gewünschte Sequenz `DS:2D84` berechnen – für A 5 (Sprecher > 0)
  bzw. 6; für B nach `2BD1` (Tabelle `0575`: 0–3 → 1, 4 → 0, 5–8 → 2, 9 → 0), +3 bei
  Sprecher > 1. Typ 9: Sequenz anwenden, falls geändert (`DS:2D86`).
- Typ 7 (Steuercode): 5 → `2D84 = 7`; 10 → A spricht (`2D8A = 1`, `2D84 = 2`);
  11 → A hört auf (`2D8A = 0`, Sequenz 3).
- Typ 4 (Knotenereignis), Werteliste `20BC:054D`:
  | Wert | Wirkung |
  |---|---|
  | 1 | Gegenstände 1 und 2 erhalten |
  | 2 | Gegenstand 0x15 abgeben |
  | 3 | `2B99 = 1` |
  | 4 | A Sequenz 8, Gruppe 0x16 einblenden |
  | 5 | A Sequenz 4 |
  | 6 | Gruppe 0x16 ausblenden, Gegenstand 0x16 erhalten |
  | 0x2B | Gegenstand 0x21 abgeben |
  | 0x2C | Gegenstand 0x1E erhalten, B Sequenz 3 |
  | 0x2D | Gegenstand 0x2A abgeben |
  | 0x2E | Gegenstand 0x2B erhalten, B Sequenz 3, `2BD1 = 9` |

## Animationsereignis (`room04_ani_event`, `20BC:02F7`)
Wert 100 → Geräusch 14 (`sfx_play_id`).

## Zufall
Eine RNG-Stelle: `20BC:00EF` (`rnd_range(6, 8)`, Wiederholungsgespräch mit A).

## Port
`src/engine/m20bc.cpp` (alle Funktionen des Moduls), Test `tests/re/test_room04_vs_original.py`.
- `room04_main` endet wie alle Raumhandler mit der gemeinsamen Schleife (`20BC:02C3…02F6`).
  Im Port ist das `Xp01::room_main_loop`.
- Dialogereignis-Tabellen aus dem Listing:
  - Typ 4: Werteliste `20BC:054D`, Sprungziele ab `0561`.
  - Typ 5/6: B-Sequenz nach `2BD1` über `0589`.
  - Typ 8: über `0575`.
  - Bei `2BD1 > 9` wird keine Sequenz gesetzt. Typ 8 addiert trotzdem 3, wenn Sprecher > 1.
- `0173` prüft `inv_has(DS:2D3C)`, also Objekt 1 der Aktion.
