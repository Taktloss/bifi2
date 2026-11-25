# Raum 1 – Zwischenszene (Modul `207A`)

Raumtabelle: Handler `207A:0020`, Dialogereignisse `207A:01AA`; Lauf-Rückruf `207A:0008`.
Keine Aktionen. Alle Nummern hexadezimal. Port: `src/engine/m207a.cpp`.
Test: `tests/re/test_room01_vs_original.py`.

Die Szene zwischen zwei Filmsets: Der Eingang `200A` (0–8) ist zugleich die Nummer des
Dialogbaums; danach geht es in den Raum aus der Tabelle `DS:182C + 2·Eingang`.

## Betreten (`207A:0020`)
1. Eingang < 0 oder ≥ 9 (vorzeichenbehaftet): `200C = −2`, sofort zurück.
2. `room_enter`, `room_setup(200C, Eingang)`; Sprites der Ebenen 0xF2, 0xEA, 0xEE, 0xE6 nach
   `2D72 + 4i`. Für i = 3…0: Sequenz `i ^ 2`, `speaker_set(i, 0, 0xA0, 0x50)`.
3. Panel sperren, `dlg_say(Eingang)`, `cursor_disable`, `room_show`, Panel sperren, `2D3A = 7`,
   `2D46 = 0x13`, Lauf-Rückruf `2D66 = 207A:0008`, `200A = 0`; Schleife bis `200A ≠ 0`.
4. `200C = DS:182C[Eingang]`, `200E = 1`. Ist `200C ≠ −1`: `room_leave`, `room_unload`.
5. Sonst Spielende: Sequenzen wie in 2., `panel_hide(1)`, `snd_fade_music(0x7D0)`, 200 Ticks
   (`1CF6 < 0xC8`) `game_frame`, `snd_stop_music`, `room_unload`, Treibereinsprung `2975:044A`
   mit 0x50 (DMA-Einsprung 22, Geräuschlautstärke, [../sound.md](../sound.md)), dann der
   Abspann `1D84:0008` ([../outro.md](../outro.md)). Eingang 6 ist der einzige mit
   `DS:182C[6] = −1`. Die Warteschleife ruft keine Wartefunktion auf; im Port lässt `cpu_spin()`
   darin virtuelle CPU-Zeit vergehen (sonst stünde die Zeit, weil nach `panel_hide` nichts mehr
   zu zeichnen ist).

## Lauf-Rückruf `207A:0008`
Argument ≠ 0 → 0. Sonst `200A = 0x7F` (Raum verlassen), Rückgabe 1.

## Dialogereignisse (`207A:01AA`)
Typ 0: `2D70 = −1`. Typ 9 mit Wert ≠ `2D70`: Sprecher-Slot pausieren, alle vier Figuren auf
Sequenz a, `2D70 = a`.

## Prüfstand
Rückruf und Dialogereignisse per Differenztest (vollständige Abdeckung); Betreten nur per
Codelesen (UNVERIFIED gegen das Original). Im Engine-Lauf (`--entry 1`) startet das Gespräch.
