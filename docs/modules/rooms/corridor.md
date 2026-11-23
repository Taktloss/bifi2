# Flure (Modul `24F9`, Räume 18, 19, 30–35)

Gemeinsamer Raumhandler `24F9:00EB` für alle Flure (Art 2). Nur Raum 18 hat eine
Aktionstabelle (`3446:0660`, 9 Einträge). Jeder Flur hat eine Aufzugstür (Sprite/Zone 0xA4,
Stockwerksanzeige 0xA5) und Türen 0x64 + Stockwerk. Raum 0x24 (36) ist der Aufzug.
Port: `src/engine/m24f9.cpp`. Test: `tests/re/test_corridor_vs_original.py`.

## Variablen (DGROUP, nicht im Spielstand)
| Var | Bedeutung |
|---|---|
| `2F0E` | Aufzugsablauf: 3 = Ankunft mit dem Aufzug (Tür fährt auf Stockwerk), 2 = Tür öffnet, 1 = Figur tritt heraus, 0 = Ruhe |
| `2F8C` | Stockwerk des Flurs = zweite Ausgangskennung des Raums (Raumtabelle +03, Byte `3181:(200C·44h + 0Ah)`) − 64h; die Aufzugstür eines Flurs hat die Kennung 64h + Stockwerk |
| `2F8E` | angezeigtes Stockwerk der Aufzugsanzeige |

## Betreten (`rooms18_main`, `24F9:00EB`)
1. `room_enter`.
2. Kommt man aus dem Aufzug (`200E = 24h`):
   - `room_setup(200C, 200A + BB8h)`.
   - `2F0E = 3`, `panel_lock`.
3. Sonst:
   - `2F0E = 0`.
   - `2F8C = 2F8E = Byte 3181:(200C·44h+0Ah) − 64h`.
   - `room_setup(200C, 200A)`.
4. Anzeige 0xA5 auf Bild `2F8C` (`layer_set_frame`), Sprite 0xA4 Sequenz `2F8E`.
5. `room_show`, `200A = 0`, **erst jetzt** `200E = 200C` (anders als Raum 4), gemeinsame
   Schleife mit `ani_save_state`, `room_leave`, `room_unload`.

## ANI-Ereignis (`rooms18_ani_event(sprite, wert)`, `24F9:01E8`)
- `2F0E = 2` und Wert 2: Die Figur läuft zur Tür `2F8C + 64h`:
  - `walk_start(Spieler, 2F8C+64h, −1)`, `2D4A = 2F8C+64h`.
  - Rückruf `2D66 = 24F9:01B4`, Modus 7, `2D46 = (2D46 & FE0Fh) | 80h`.
  - `2F0E--`.
- `2F0E = 3` und Sprite-Kennung 0xA4 (Anzeige fährt):
  - `2F8C < 2F8E`: `2F8E--`, Sprite 0xA4 Sequenz `2F8E`, Geräusch 16h.
  - `2F8C > 2F8E`: `2F8E++`, ebenso.
  - Gleich: `2F0E--`, Sprite `2F8E+64h` Sequenz 1 (Tür öffnet).
- Rückgabe: AX unbestimmt (void).

## Rückruf `24F9:01B4` (Laufen beendet/abgebrochen)
- arg ≠ 0: Rückgabe 0.
- Sonst: Sprite `2F8E+64h` Sequenz 0 (Tür schließt), `2F0E--`, `panel_unlock`, Rückgabe 1.

## Aktionen Raum 18 (`3446:0660`)
| Handler | Wirkung |
|---|---|
| `0003` öffnen 0x78 | besitzt 3 → 0 (weiter mit Standard). Sonst Rückruf 0, `2D6E = 1`, Baum 13h, 10. |
| `0035` benutzen 3 mit 0x78 | offen → 1. Sonst Rückruf 0, Sprite 0x78 Sequenz 1, `1F3A = 78h`, `2D6C = 2`, Rückgabe 0Ch. |
| `007A` | `rnd_range(14h, 15h)` als Baum, 10 |
| `0095` / `00A5` | Baum 16h / 17h, 10 |
| `00B5` | `2BBF = 0` ? Baum 18h : 19h, 10 |
| `00D0` | `rnd_range(−25h, −23h)` als Baum, 10 |
