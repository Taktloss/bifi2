# Abspann (XP01 `1D84:0008` `outro_play`)

Aufgerufen am Ende von `room01_main` (`207A`, Schlussszene) nach `room_unload` und
`snd_stub(0x044A, 0x50)`. Alle Nummern hexadezimal. Port: `src/engine/m1d84.cpp`
(`palette_fade_out` in `src/engine/m1b7e.cpp`). Test: `tests/re/test_outro_vs_original.py`.

Lokale Variablen (Port: Scratch `D000:0E00…0EF7`, vorher nur von `sys_init` benutzt):
`bp-E4h` Palettenkopie (20h Farben aus `DS:1BC8`), `bp-84h` skalierte Palette, `bp-FCh`/`bp-114h`
zwei `rect_lerp`-Blöcke (Position, Größe), `bp-20h` Oberflächenbeschreibung des Schlussbilds.

## Ablauf
1. `surf_set(DS:02C0)`, `clip_reset_full`, `cursor_hide`; Musikstück 0Bh laden
   (`p2l_get_song`). Bildpuffer = `*DS:1D24` als Bild `{w, h, Pixel}`.
2. **Panel schließt**: Zeilen 80h…8Bh schwarz, Panel (y 8Ch, 140h×3Ch) in den Puffer; Sample 0
   mit Argument 4. `di` = A0h…1: `1CF6 = 0`; Palette 20h Farben ab A0h mit Faktor `di + 60h`
   (`pal_scale`, `pal_set`, je nach Retrace); schwarze Senkrechten bei `A0h − di` und `di + 9Fh`;
   nach `di−−` (falls > 0) linke/rechte Panelhälfte (Breite `di`) zur Mitte versetzt neu
   zeichnen; warten bis `1CF6 ≥ 2`. Danach Panel schwarz, Sample stoppen/freigeben.
3. **Raumbild schrumpft**: Sample 1; 64-KB-Puffer (`xalloc(FFDCh)`) mit dem Raumbild
   (0,0, 140h×80h). Schleife: `t = min(1CF6 · 4, 100h)` (vorzeichenbehaftet); bei `t ≥ 20h` einmal
   Sample 1 erneut; `rect_lerp` Position (0,0)→(67h,11h), Größe 140h×80h→72h×35h; Puffer
   löschen, `scale_block` an die Position, nach Retrace ganzes Bild zeigen; bis `t ≥ 100h`.
   Sample stoppen, Puffer und Sample freigeben.
4. **Schlussbild**: Musik starten (Modus −1); Dateigruppe `DS:0B7E` (`RESOURCE\INTROS…`),
   Eintrag 6 = Bild, 7 = Palette (Byte 0 Startfarbe, ab +2 20h Farben). Verkleinertes Raumbild
   (67h,11h, 72h×35h) in das Schlussbild kopieren (`surf_set` auf das Bild); Palette schwarz,
   Bild zeigen, Einblenden mit Faktor 0…100h (257 Schritte, je ein Retrace).
5. **Rolltext**: `*DS:1D24` wird zur Oberfläche 140h×C8h (Pixel ab +8), Clip `*DS:19E4` +0C/+0E
   darauf; `roll_build` (Zeilenzahl), `cursor_unfreeze`, `kbd_flush2`. Je Zeile: warten bis
   `1CF6 ≥ roll_seek(Zeile) · 4` oder Ereignis `DS:19A6`; Rahmen (67h,11h, 72h×35h) aus dem
   Schlussbild wiederherstellen, `roll_draw`, Rahmen auf den Bildschirm; ohne Ereignis noch
   bis `1CF6 ≥ 4` warten; Zeile + 1, am Ende wieder 0. Ende bei einem Ereignis (Klick/Taste).
6. `cursor_hide`, `roll_free`, Musik ausblenden (7D0h), `palette_fade_out`, Musik und Sample
   stoppen, Datei schließen, Bild/Palette/Dateigruppe/Stück freigeben.

## `palette_fade_out` (`1B7E:0A70`)
32 Schritte `di` = 100h, FCh … 84h: `input_get_event`, Schattenpalette `DS:19E8` in place mit
`di/256` skalieren (die Faktoren multiplizieren sich auf), in vier Blöcken zu 40h Farben je nach
einem Retrace setzen. Dann Bildschirm aus (`video_disable`), Palette schwarz, setzen, Bildschirm
an. `video_enable/disable` (INT 10h/12h, BL = 36h) haben im Port keine Wirkung.

## Nebenbefund
`snd_play_sfx` (`1104:080B`) gibt das **vierte** Argumentwort (`[bp+0Ch]`) an den Treiber
(`2975:0431`), nicht das dritte; die übrigen Aufrufer übergeben 0, 0, der Abspann 0, 4.

## Prüfstand
Differenztest mit echten Daten: Raum 1 laden und entladen, `PSMP2L.DAT` mit zufälligen
Musik-/Sample-Schaltern öffnen, `DS:02B2` zufällig; Ende des Rolltexts über ein vorab gesetztes
Maus-Druckbit (`DS:0474`) oder den Klick-Countdown des Prüfstands (`SCRATCH:0F18`, Watchdog setzt
bei 0 `DS:0474 |= 10h`). 8 Fälle, 0 Abweichungen; abgedeckt alles außer der Begrenzung
`t > 100h` (bei +1 je Watchdog-Aufruf unerreichbar). `palette_fade_out` zusätzlich in
`test_m1b7e_fx_vs_original.py`.
