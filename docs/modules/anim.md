# Sprite-Animation und ANIS-Interpreter (XP01 13F7, Bindung 1F48)

Port: `src/engine/m13f7.cpp` (13F7, dazu `15DC:0AE9 actor_sync_step`, `19B6:184D sfx_play_id`,
`303D rnd_range/rnd_seed` auf dem Originalzustand `303D:0002`), `src/engine/m1f48.cpp`
(Bindung, `ani_find_for_sprite`, `ani_sprite_reset`, `sprite_sync_zone`, Spielerbilder 1B73).
Bytecode-Format: [../formats/ani.md](../formats/ani.md).

## Tests
Beide Tests vergleichen den ganzen Speicher einschließlich RNG.

- **`tests/re/test_anim_vs_original.py`**: alle Räume über `room_enter`, mit `sprites_update`,
  `play_seq`/`_any`, `set_frame`, `ani_sprite_reset` und `room_redraw`. Ergebnis:
  1092 Fälle, 0 Abweichungen.
- **`tests/re/test_anis_synth_vs_original.py`**: Zufalls-Bytecode aus allen Opcodes und
  Varianten.
  - Ein eigenes Objekt liegt im globalen ANI (DS:1F30). Es ist einzeln, als Teilliste oder
    über `ani_find_for_sprite` gebunden.
  - Zusätzlich laufen die Spritemodi 2 und > 0Ah.
  - Programme, die im Original nicht zurückkehren, werden vorab verworfen.
  - Ergebnis: 1088 Fälle, 0 Abweichungen.

Abdeckung (Haken auf alle Sprungziele): Erreicht ist alles bis auf diese Pfade:
- `ani_frame_duration` mit Modus > 5, Rückgabe- und Schleifenende-Tabelle „sonst“: im Original
  unerreichbar. Modus 6/7 beendet die Sequenz vorher, und nur 03/04/0B/0C/0F legen etwas auf
  den Stapel.
- Teilliste mit Hauptbild FFh (`1AE4`): bewusst ausgelassen, weil der Pfad uninitialisierte
  Locals nutzt (s. u.).
- Spritemodus 6 (Figur): wird mit dem Laufen getestet.

Nicht beendete Rekursion: Ein ausstehender Auslöser auf eine Sequenz mit Offset 0 lässt
`op_end → start_sequence → op_end` im Original endlos laufen (Stapelüberlauf). Der Port bricht
nach 64 Ebenen mit einem Fehler ab.

## Sprite-Eintrag (20h Byte; Objekte 30h, verkettet über +20)
| Offset | Inhalt |
|---|---|
| 00 | Typ (0/1: Zustand wird gesichert, 4: Tür o. ä.) |
| 01 | animiert (+15 > 1 bzw. ANIS-gebunden); 0 = beim Dirty-Markieren übergehen, wenn sichtbar |
| 02 | Bit 0 sichtbar, Bit 1 versteckt (Bild FFh), Bit 6 gespiegelt, Bit 7 schmutzig |
| 03 | Anker: 1 Mitte, 2 Fuß |
| 04/06 | x, y |
| 08 | Bildsatz (DS:2D24 + 4·n) |
| 09 | Bild relativ zu +0C |
| 0A | Bild absolut |
| 0C | erstes Bild |
| 0E/10 | Skalierung (100h = 1, 0 = 1) |
| 12 | Modus (Tabelle `13F7:02BA`, s. u.) |
| 13 | Kennung (Zonen, ANIS) |
| 14 | Dauer je Bild |
| 15 | Bildzahl |
| 16 | Wartezeit (signed) |
| 18 | far ANIS-Objekt (Modus 7…0Ah) |
| 24 | far Laufgraph (Figur) |
| 2C/2E | Bildversatz der ANIS-Bindung (`ani_find_for_sprite`/`ani_sprite_reset`) |

## sprites_update(dt) (02D0)
- Für jede Ebene des Raums (`*DS:2CFC`: +0C Anzahl, +18 Ebenen à 14h) laufen erst alle
  Sprites (+02 Anzahl, +0C), dann die Objektliste (+10).
- Betroffen sind nur sichtbare Einträge mit Modus ≠ 0. Ihre Wartezeit +16 sinkt um dt.
- Bei ≤ 0 folgt `sprite_anim_step` (011C). Diese Funktion arbeitet so lange, bis +16 wieder
  positiv ist; hat sich das Bild geändert, markiert sie den Eintrag schmutzig.

| Modus | Wirkung |
|---|---|
| 0 | nichts |
| 1 | nächstes Bild (zyklisch) |
| 2 | Pendel (vor bis zur Hälfte, dann gespiegelt) |
| 3 | Zufall: Dauer += rnd_range(0, Dauer/2 + 1); gerade → zurück, ungerade → vor |
| 4/5 | Modus wird 0 |
| 6 | Figur: schmutzig, `actor_sync_step`, dann wie 1 |
| 7, 0Ah | ANIS-Objekt ausführen, dessen Bild übernehmen (`0C6B`) |
| 8 | ANIS mit Teil-Sprites (`0CF9` → `18CE`) |
| 9 | Wartezeit 7FFFh (angehalten) |
| > 0Ah | Rückruf `DS:2D1C` (Raummodul) mit (Sprite, 0), sonst Modus 0 |

Bei 7…0Ah wird die Dauer nicht addiert: Die Wartezeit setzen die Opcodes.

`actor_sync_step` übernimmt x/y/Skalierung aus dem Laufgraphen und spielt bei den Laufbildern
1 und 4 die Schrittgeräusche 0/1 (`sfx_play_id` → `snd_play_sfx`). Eigenheit: +10 bekommt
denselben Wert wie +0E (zweites `les` überschreibt den Zeiger, nachgebildet).

## ANIS-Zustandsmaschine (`anis_run`, 05F2)
Die Basis der Sequenz-Offsets steht in DS:1D32: das globale ANI (DS:1F30) bei +74 = 0, sonst
der Raum-ANI (DS:2D18).

Ist ein Auslöser gesetzt (+06), prüft `anis_check_trigger`:
- `> 0` → `anis_start_sequence(n − 1)`,
- `< 0` → Sprung über Tabelle +12 (Eintrag `~r`, Offset bei +3), Art +10 bekommt Bit 7.

Zustände (+07, Tabelle `CS:0C5D`):
- 0: Wartezeit +F0h.
- 1/2: Befehl ausführen (2 setzt zuerst 1).
- 3: Bildliste vorwärts.
- 4: Bildliste vorwärts, dann 5.
- 5: Bildliste rückwärts; Ende, sobald Index·Schritt ≤ Schritt.
- 6: Zufallsschritte ±1 (`(rnd_between(−15, 31) >> 4) | 1`), Anzahl +0B.

Am Ende einer Liste wird der Zustand 2 und der Befehlszeiger springt hinter die Liste.

Befehle ≥ 19h (Gruppe `op & F8`, Tabelle `CS:0C49`):
- 80h Bild:
  - Varianten 0/1: Dauer +0E bzw. Zufall +0C…+0D,
  - 2/4: Dauer im Befehl,
  - 3/5: Bereich im Befehl.
- 88h/90h/98h: Bildlisten (Zustände 3/4/6, Modus der Liste = `op & 7`, `ani_frame_duration`).
- A0h: Zufallsbild aus n (Varianten wie 80h, 4/5 mit Paaren/Tripeln).

Ein Bildbefehl beendet den Durchlauf (Zustand 2). Alle anderen Befehle laufen sofort weiter,
außer 00/01/02 am Stapelende.

Original-Eigenheit: Die ungültigen Varianten 6/7 von 80h/A0h beenden die Sequenz und
addieren dann DI auf den Befehlszeiger. DI ist das Register des Aufrufers, also der
Ebenenzähler von `sprites_update` (im Port `anis_caller_di`). Der synthetische Test belegt
das. Ob die Spieldaten diese Varianten je enthalten, ist offen (in den getesteten Räumen nicht).

Aufrufstapel +17/+18 (max. 20h, relativ zu DS:1D32), Schleifen +16/+58.

Opcode 03/0C legt nur die eigene Adresse ab und läuft weiter. Erst ein späteres 01 („Rückkehr“)
springt zum Ziel des gespeicherten 03. Opcode 04 legt ab und springt sofort; ein Ziel, das
selbst ein 03 ist, wird dahinter betreten.

## Teil-Sprites (`anis_update_parts`, 18CE)
Teilliste ab DS:1D32 + Objekt+00. Jeder Teil hat folgende Felder:
- `+0` nächster,
- `+2` Art (Low-Byte) bzw. 100h = Einträge je Bild,
- `+6` far Sprite,
- `+A`/`+C` Versatz,
- `+E` Bild je ANIS-Bild.

Bei Art 100h liegen die Einträge bei `+A + 8·f`: {Art, Bild, dx, dy}.

Der Hauptteil (Art 0) gibt das Bild des ANIS-Sprites vor. Danach werden die übrigen Teile
gestapelt:

| Art | Lage |
|---|---|
| 1 | unter den Stapel |
| 2 | unter den Hauptteil |
| 3 | über den Stapel |
| 4 | über den Hauptteil |
| 5 | relativ zur Oberkante |
| 6 | x absolut |

Bei Teilbild FFh wird der Teil versteckt.

Original-Eigenheiten (UNVERIFIED, im Port als „letzter Wert“ nachgebildet):
- Ist das Hauptbild FFh, bleibt x ([bp-6]) uninitialisiert.
- Teile, die weder Art 0 noch 100h haben, übernehmen Art, Position und y des vorigen Teils.

## Bindung beim Betreten (`room_enter` 19B6:0004 → `ani_room_bind` 1F48:0260)
1. **Prüfung und Bindung.** Jedes Raum-ANIS-Objekt muss die Kennung „ANIS“ tragen, sonst
   `fatal_exit(".ANI defekt")`. Objekte mit +02 > 0 werden gebunden:
   - einzeln an den ersten Ebenen-Sprite mit dieser Kennung (Modus 7),
   - zusammengesetzt: Hauptteil Modus 8, übrige Teile Modus 9.
2. **Gesicherte Zustände.** Pro Ebenen-Sprite der Typen 0/1 kommt je ein Byte aus
   DS:2018 + 20h·Raum:
   - Typ 0: 1/2 → sichtbar = Wert − 1.
   - Typ 1: 1 → unsichtbar; ≥ 2 → sichtbar mit Bild Wert − 2.
   - Typ 4 mit Bild 0 wird sichtbar mit Bild 1.
   - Modus 7 übernimmt sein Bild ins Objekt.
   - Modus 7/8/9 ohne Objekt wird 0.
   - Danach gleicht `sprite_sync_zone` die Zonen ab.
3. **Raumpaletten.** Je eine Palette nach einem Retrace; Start 0 macht Farbe 0 schwarz.
4. **Zeichenziel.** Rückpuffer, Clip auf die Raumgröße.
5. **Zonen und Dirty.** Die MBX-Zonen (2Eh) und die Zusatzzonen (12h ab MBX+8) kommen vorn in
   die Zonenliste, danach alles schmutzig.
