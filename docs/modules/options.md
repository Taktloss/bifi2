# Optionsmenü (XP01 Modul `1C5E`)

Aufgerufen von `xp01_main` (`1060:0144`, vor dem ersten Raum) und `action_escape`
(`19B6:04B1`, Esc bzw. Optionsknopf). Port: `src/engine/m1c5e.cpp`; die Textfunktionen
`1B7E:0570`/`059C` in `src/engine/m1b7e.cpp`. Test: `tests/re/test_options_vs_original.py`.
Alle Nummern hexadezimal. Texte stehen nur in den Originaldaten (hier nur Adressen).

## Daten
- `DS:1506` Liste von Far-Zeigern auf die Menüpunkte (NULL-terminiert, 8 Einträge);
  `DS:1502` ist dieselbe Liste um einen Eintrag verschoben (Index 1-basiert, so benutzt
  das Original sie für die Hervorhebung).
- Menüpunkt (`DS:14B6 + 0Ah·i`): `+0` Textfarbe, `+1` Hintergrundfarbe, `+2` y, `+4` aktuelle
  Auswahl, `+6` Far-Zeiger auf eine NULL-terminierte Liste von Textzeigern.
  Reihenfolge: Musik, Maus (Auswahl `DS:14C4`), Textanzeige (`DS:14CE`), Spielerbewegung
  (`DS:14D8`, vierte Auswahl nur mit Debug-Bit `DS:1F38 & 10h`), Speichern, Laden,
  Beenden, „Zum Spiel“.
- Überschrift `DS:0F0A`; Abfragen (je drei Textzeiger: Frage, Ja, Nein) `DS:1486`
  (speichern), `1492` (laden), `149E` (beenden), `14AA` (vorher speichern).
- Textzeiten `DS:1532`: drei Sätze zu vier Wörtern (langsam, normal, schnell) → `DS:175C…1762`;
  Bewegung `DS:154A` (3 Byte) → `DS:1782`. Palette `DS:152A`.
- Schrift `*DS:19E0`: `+2` Höhe, `+4` Farbe.

## `options_draw_frame` (`0009`)
Rechteck (0,0,140h×80h) Farbe 51h, (0,0Fh,140h×62h) Farbe 50h, Überschrift Farbe 74h bei y 2
zentriert, dann jeder Punkt in seiner Farbe mit der aktuellen Auswahl (`text_draw_centered(A0h, y, …)`).

## `options_confirm(texte)` (`00BD`) → 1 = Ja
Rahmen neu, `dirty_mark(0,0,140h,80h)`. Breite `di` = größte der drei Textbreiten + 10h,
Höhe 3Ch, `x = (140h − di) sar 1`, `y = 22h`. Zonen (je 12h Byte, lokal): Zone 0 = ganzer
Bildschirm (Kennung 0), Zone 1/2 bei (x, y + 14h·i, di, 14h), Kennung i; alle vorn einhängen.
`rect_set_bit7(0,0,140h,80h, *DS:1D24)`; Kasten: (x−2,y−2,di+4,h+4) Farbe 7Eh,
(x−1,y−1,di+2,h+2) 7Fh, (x,y,di,14h) 51h; Frage Farbe 7Eh bei y+0Ah.
Schleife: Watchdog, `input_get_event`, Kennung der Zone unter dem Zeiger (`*DS:19B8 + 10h`, ohne
Zone 0). Bei Wechsel: (x, y+14h, di, 28h) Farbe 50h, Rahmen 6Eh um die gewählte Antwort
(x+3, y+17h bzw. y+2Bh, di−6, 0Eh), Antworten Farbe 78h (y+1Eh) und 7Ah (y+32h), Kasten
markieren, `screen_present`, `dirty_clear_all`. Ereignis (`DS:19A6`, Tabelle `0424`):
Klick (5–7) → Ende mit der aktuellen Kennung (0 = weiter); Taste (−1) mit `DS:19AA = 105h` →
Zeiger auf die Mitte der jeweils anderen Antwort. Ende: Rahmen neu, Bereich markieren,
`zone_drop_first(3)`.

## `options_menu` (`0436`) → 1
1. `cursor_hide`, Grafikzustand sichern (`gfx_state_save`, lokal 20h Byte), Zone `3334:0000`
   vorn einhängen, `panel_draw`, `panel_reset(2)`, alles markieren, `rect_set_bit7` auf den
   Raumbereich, `screen_present`, Palette `DS:152A`.
2. Auswahlen aus dem Zustand: Maus = `DS:17CE`; Text: `DS:175C` < `DS:153A` → 2, > → 0, sonst 1
   (vorzeichenbehaftet); Bewegung: Byte `DS:1782` < 0Bh → 2, > → 0, sonst 1.
3. `*DS:1D24` wird Oberfläche 140h×C8h (Pixel ab +8), Clip `*DS:19E4` +0C/+0E darauf.
4. Je Punkt: Auswahl ≥ `wstrlen(Liste)` → 0; Zone (0, y, 140h, Schrifthöhe), Kennung i+1, vorn
   einhängen. `options_draw_frame`.
5. Einblenden: `DS:1CF6 = 0`; bis `1CF6 ≥ 64h`: `r = rnd_range(0, 5000h)`, Byte r und Byte
   `9FFFh − r` aus dem Puffer auf den Bildschirm, Watchdog. Danach ganzes Bild (A000h Byte) kopieren.
6. `cursor_show`, `cursor_set_select(2)` (alter Wert gemerkt), `mouse_speed_apply`, `kbd_flush2`.
7. Schleife: Watchdog, `input_get_event`, Kennung unter dem Zeiger. Bei Wechsel alten Punkt in
   seiner Farbe, neuen in 7Eh neu zeichnen (Breite + 2, mittig markiert).
   - Mit Zone: Ereignis (Tabelle `0C36`). Klick (5–7) auf Punkt (Tabelle `0C28`):
     1 Musik: `DS:02B2 ^= 1`; aus → mit gemerktem Stück und Musik (`DS:02AC`) Treiber `0253`,
     bei Digitalton `0445(0,0,0,0)`; an → gemerktes Stück neu (`snd_play_music(*DS:02B6, DS:02B4)`).
     2/3 Maus/Text: `DS:1F2E = 1` (Optionsdatei schreiben). 4 Bewegung: bei Auswahl 2 ohne
     Debug-Bit einmal mehr weiterschalten (überspringt die vierte). 5 Speichern: Abfrage →
     `savegame_save`, Ende. 6 Laden: Abfrage → `savegame_goto_loaded`, Ende. 7 Beenden: Abfrage,
     dann „vorher speichern?“ → `savegame_save`; `DS:200C = −2`, `DS:200A = −1`, Ende.
     8 und sonst: Ende. Punkte 1–4 werden danach weitergeschaltet (Hintergrund füllen, Auswahl + 1,
     am Listenende 0, neu zeichnen, markieren); geänderte Maus → `DS:17CE` und `mouse_speed_apply`.
     Taste: 100h → Ende; 105h → Zeiger auf die Mitte des nächsten Punkts.
   - Ohne Zone: Taste 100h → Ende; 105h → Zeiger auf „Zum Spiel“.
   - `screen_present`, `dirty_clear_all`.
8. Ende: Textzeiten aus `DS:1532[4·Auswahl]`, Bewegung `DS:154A[Auswahl]` (Auswahl 3 liest das
   Byte hinter der Tabelle, `DS:154D`), `input_get_event`, `zone_drop_first(9)`, Grafikzustand
   zurück, alles markieren, `panel_show(2)`, alten Zeigerzustand setzen; Rückgabe 1.

## Eigenheiten (Original)
- **Stapelreste nach der Abfrage:** `options_confirm` hängt seine drei Zonen (lokal auf dem
  Stapel) mit `zone_drop_first(3)` aus, `DS:19B8` zeigt aber bis zur nächsten Zonenprüfung
  (nächster Timer-Slot, `DS:0396 = FFFFh`) weiter auf die Antwortzone. Das Menü liest dann
  `+10h` dieser Zone, also einen Stapelrest der zuletzt aufgerufenen Funktionen. Beobachtet
  (Emulator, nach „Nein“): 14DEh, dann 2D2Eh (= DGROUP), geschrieben von `2819:040C` bzw.
  `2C3C:2271` innerhalb von `screen_present`. Mit dieser Kennung zeichnet das Menü über
  `DS:1502/1506 + 4·Kennung` (wilde Zeiger) und wertet Ereignisse aus (Kennung > 7 → Ende).
  Der Port bildet das **nicht** nach (Stapel nicht emuliert): nach der Abfrage gilt die
  Kennung 0 (keine Zone). Im Spiel dauert das Fenster höchstens einen Timer-Slot (20 ms).

- Tastenpfade am Original bestätigt (DOSBox-X, `re/private/obs/optkey`, XP01 direkt gestartet):
  Tab setzt den Zeiger auf die Mitte des nächsten Punkts (Zeiger-y `DS:0488` 64h → 79h → 16h,
  also „Spiel beenden“ → „Zum Spiel“ → „Musik ein“), Esc beendet das Menü und das Spiel läuft
  weiter. Der Port (`bifi2 --engine`, Eingabeskript Tab/Tab/Esc) zeigt dieselbe Folge. Im
  Prüfstand kommen die Tasten nicht an, weil dort nach dem Raumladen der Spieltasten-Handler
  `2819:050A` aktiv ist, der den Ring `CS:06D0` nicht füllt; der Differenztest prüft die
  Tastenpfade deshalb nicht.

Port: lokale Zonen und Grafikzustand im Scratch `D000:0500…05E5` (sonst nur von
`game_init_resources` beim Start benutzt). Zeiger auf diese Zonen (Zonenliste, `DS:19B8`)
unterscheiden sich daher vom Original (Stapel); nach dem Menü sind die Zonen wieder ausgehängt.
