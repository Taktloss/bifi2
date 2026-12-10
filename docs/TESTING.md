# Verifikation (Phase 7) – Stand

Ziel: Der Port verhält sich wie das Original – Logik, Zeitverhalten, Zufall, Grafik, Klang.
Geprüft wird auf drei Ebenen.

Alles mit einem Befehl: `tests/check.sh [PRESET]` (Build über `CMakePresets.json`, Unit-Tests,
Differenztests, wenn `re/private/` vorhanden ist; `BIFI_DATA=…` für die Datentests; Durchspieltest, Abschnitt 4). Presets:
`debug`, `release`, `clang`, `asan` (Clang mit AddressSanitizer + UBSan, Abbruch beim ersten
Befund). Alle bauen mit Warnungen als Fehler (`BIFI_WERROR`); GCC und Clang ohne Warnung.
Die ASan-Laufzeit von GCC (`libasan`) ist auf dem Entwicklungsrechner nicht installiert, daher
Clang mit eigener Laufzeit.

Der Ordner des installierten Originals für die Differenztests (`re/private/run/c`) muss ohne
`SAVEGAME.SAV` sein: Eine dort liegengebliebene Datei (etwa aus einem Lauf des Originals unter
DOSBox-X) ändert das Verhalten der Originalseite beim Laden und Löschen
(`test_savegame` 93/200, `test_xp00_m1076` 1/121 Abweichungen, gefunden 2026-12-03).

## 1. Differenztests gegen das emulierte Original (Funktionsebene)
Einzelne Originalfunktionen laufen in Unicorn (`tools/re/emu.py`, entpacktes `XP01.EXE`
mit Relokationen bei Segment 1000h); dieselben Eingaben gehen an das Prüfprogramm
`build/bifi_probe`, das die portierte Funktion aufruft. Verglichen werden Speicherinhalte
(CRC-32) und Rückgabewerte nach jedem Schritt. Benötigt die lokalen Originaldateien in
`re/private/` (nicht im Repo).

```sh
cmake --build build && tests/re/run_all.sh
```

| Test | Original | Port | Umfang |
|---|---|---|---|
| `test_rib_vs_original.py` | `2E84:0000` RIB | `tools/extract/rib.py` (Referenz) | alle RIB-Dateien |
| `test_sprite_vs_original.py` | `2EA0:0E5F` sprite_draw_clip | `gfx/sprite.cpp` | Zufallsfälle mit allen Raumbildern, Clipping |
| `test_palette_vs_original.py` | `12AF:01A0` pal_ramp_build | `gfx/palette.cpp` | alle 4096 Parameter |
| `test_vpit_vs_original.py` | `29C8:0A3F` Zähler-ISR | `core/vtime.cpp` | 5 Perioden, 8300 IRQs, BIOS-Takt |
| `test_rng_vs_original.py` | `303D:0024` rnd_range | `core/rng.cpp` | 20 000 Aufrufe inkl. Grenzfälle |
| `test_dirty_vs_original.py` | `2C3C` Dirty-Blöcke | `gfx/dirty.cpp` | Zufallsfolgen aller 15 Operationen |
| `test_surface_vs_original.py` | `2B72` Zeichenfläche | `gfx/surface.cpp` | Rechtecke, Linien, Bilder, Ausschnitte |
| `test_heap_vs_original.py` | `307D:0081/0720/0750/0790/07D0/0840/0870` | `core/heap.cpp`, `core/dosmcb.cpp` | Zufallsfolgen mit/ohne Einrichtung, DOS-Block, zerstückelter DOS-Speicher (Regionen), Freigabereihenfolgen von Regionen, Freilisten; 1753 Fälle, 0 Abw. (Folgen mit zyklischer Regionsliste, Originalfehler `02D4`, enden vorzeitig); mit `--xp00` gegen XP00 `1D4F` (ohne `0790`/`0870`): 1511 Fälle, 0 Abw. |
| `test_m10d7_306f_vs_original.py` | `10D7`, `306F` | `engine/m10d7.cpp`, `m306f.cpp` | Relokation, Kopien, Vergleiche |
| `test_xp00_common_vs_original.py` | XP00 `11E8`, `1D47`, `1D22`, `1076:0907` | `engine::Program` (`m10d7`, `m306f`, `m3044`, `m1104`) | wie oben gegen XP00, dazu Palette (DAC), Zeichenketten, `ptrlist_append`; 765 Fälle, 0 Abw. |
| `test_xp00_m1311_vs_original.py` | XP00 `1311:0002/001E/0056/00DD/010B/0134/0243/02C1/0342/059D/0789/0BB5`, `1248:09CD` | `engine/xp00_m1311.cpp` | Intro-Hilfen mit INTROS.DAT (vorab im Emulator über das Original geladen): Abbruch über `DS:141C`, Blenden, Warten, Einzelbildfolge (Eintrag 8), Standbilder; Hauptmenü mit Ereignisskript (Zeiger, Klicks, mit/ohne Spielstand; Schrift/Cursortabelle wie im Systemstart; Zonenzeiger `DS:0284…0289`/`10AC…10AF` ausgenommen, Zonen liegen im Original im Stapel); `intro_sequence` ohne/mit P2L und früher Abbruch der Logos (zusätzlich `DS:109A…10AB` ausgenommen: Stapelreste, s. xp00.md), `jukebox` (Lieder anklicken, auch das laufende) und `jukebox_run`; diese langen Fälle je auf eigenem Prüfstand (`fresh`), weil verkettet spätere Fälle im Original nicht zurückkehrten und das Zurückschreiben des Speichers die Emulation abstürzen ließ (Ursache im Prüfstand nicht weiter untersucht); 65 Fälle, 0 Abw. |
| `test_xp00_m1076_vs_original.py` | XP00 `105C:00E4`, `1076:05FE/080C/1136/1496/161E/088F/08CC/094D/0A71/0C0E/0C74/0CE5/0DF9/0ECF/0FF8/1029/107E/1651`, `11E8:006F`, `1A97`, `1CEC`/`1D03`, `1D22:021C`, `1CB1:026E` | `engine/xp00_m1076.cpp`, `engine::Program`, `engine/dosfiles.cpp`, `engine/m1104.cpp` | Dateien laden (auch Fehler → `fatal_exit`), RIB/roh entpacken, `xalloc`, PSMDRV-Gruppe, `file_load` roh/RIB, `path_make`, Palette, `str_upper`, `cmdline_option`, `version_check` (mit Anzeige und Ende), `cursor_style`, `load_cfg` (SAVEGAME.CFG über `1CEC` geschrieben), FGROUP auf INTROS.DAT, `dos_handlers_install` (Speicherteil; IVT, gesicherte Vektoren und SS-Ablage `CS:011A` ausgenommen), `dos_remove` `1D03:0150` (Prüfstand-DOS: 3Ah immer Fehler 3, 41h löscht nur in der Folge geschriebene Dateien, Spieldateien Fehler 5); 121 Fälle, 0 Abw. |
| `test_m2ff3_vs_original.py` | `2FF3`, `3017` | `engine/m2ff3.cpp` | Dateien öffnen/lesen/positionieren, Fehler |
| `test_m1104_vs_original.py` | `1104`, `3044`, `2E84` | `engine/m1104.cpp`, `m3044.cpp` | Pfade, FGROUP, Räume laden, entpacken |
| `test_res_vs_original.py` | `1104:0AE4…`, `206F` | `engine/m1104.cpp` | Ressourcen laden (echte Dateien) |
| `test_m1e40_vs_original.py` | `1E40:000C/0031/005A` | `engine/m1e40.cpp` | Aktionstabellen verketten |
| `test_m1060_opts_vs_original.py` | `1060:05BA/067C/06C7`, `1104:0E6C`, `3044:010E/0272` | `engine/m1060.cpp` u. a. | versteckte Schalter, argv-Suche |
| `test_m1ec8_vs_original.py` | `1EC8`, `1000:0290` | `engine/m1ec8.cpp` | Geräusch-Slots global/Raum |
| `test_init_vs_original.py` | `1060:02CF` | `engine/m1060.cpp` | Ressourcen beim Start (ohne Entwicklerzweig) |
| `test_room_load_vs_original.py` | `12D5:010A`, `12AF:0000`, `1C59`, `1F48:082B` | `engine/m12d5.cpp` | alle Räume, Wechsel in Raumarten 2/4/7 |
| `test_room_redraw_vs_original.py` | `16E3:0005/01E1`, `1000:01C8/02B1` | `engine/m16e3.cpp` | Raum zeichnen (alle Räume mit Bild), Teil-Neuzeichnen |
| `test_m27c7_vs_original.py` | `27C7:0430/0470`; `--xp00`: `1840:0430` | `engine/m27c7.cpp` | Skalieren in allen Bereichen, gespiegelt; XP00 nur `scale_block` |
| `test_m2c3c_vs_original.py` | `2C3C` | `engine/m2c3c.cpp` + `gfx/dirty.cpp` | Zustand im Codesegment, Puffer über far Zeiger |
| `test_m2b72_vs_original.py` | `2B72` | `engine/m2b72.cpp` | Zeichenfläche im Speicher (Zustand CS:02EE), Puffer und A000; mit `--xp00` gegen XP00 `19D4` (Zustand CS:027E): 200 Fälle, 0 Abw. |
| `test_palette_mem_vs_original.py` | `10D7:0008/002B`, `1104:08D1/090E`, `12AF:01A0/01EF` | `engine/m10d7.cpp`, `m1104.cpp`, `m12af.cpp` | Palette im Speicher + DAC (Port-Modell 3C7h–3C9h) |
| `test_m1de4_vs_original.py` | `1DE4`; `--xp00`: `1215:004C/009E` | `engine/m1de4.cpp` | Bildeffekte (Graustufen, Mosaik, Bänder); XP00 nur Interpolation und Spannenbild (je 150 Fälle) |
| `test_fx_common_vs_original.py` | `1B7E:04E2/053C/0570/059C`; `--xp00`: `1248:039F/03F9/042D/0459` | `engine/m1b7e.cpp` (`Program`) | `screen_reset`, `clip_reset_full`, Text zentriert (Schrift/Palette aus CMBMOU.DAT wie im Systemstart; Video-BIOS `10D7/11E8:02AB/02BB` bzw. `02A7/02B7` gestubbt); je 47 Fälle, 0 Abw. |
| `test_m1b7e_fx_vs_original.py` | `1B7E:00F0…0D39` | `engine/m1b7e.cpp` | Raumübergang, Vorhang, Bänder, Abblenden (`0A70`), Grafikzustand (mit DAC und Warte-Stubs) |
| `test_m2819_vs_original.py` | `2819` | `engine/m2819.cpp` | Eingabe, Mauszeiger, Zonen, Tastatur-IRQ (INT-33h-Modell, BIOS-Stub, IVT); mit `--xp00` gegen XP00 `1888` (ohne `0000`/`09A1`/`09B0` und die XP01-Module `2C3C`/`1B7E`): 296 Fälle, 0 Abw. |
| `test_panel_vs_original.py` | `173C`, `1751`, `2EA0` (Schrift), `12AF:0217` | `engine/m173c.cpp`, `engine/m1751.cpp`, `engine/m2ea0.cpp`, `engine/m12af.cpp` | Leiste, Inventar, Statuszeile, Schrift mit echten Daten |
| `test_anim_vs_original.py` | `13F7`, `1F48`, `1B73`, `19B6:0004` | `engine/m13f7.cpp`, `engine/m1f48.cpp`, `engine/m19b6.cpp` | Sprite-Animation/ANIS in allen Räumen nach `room_enter` |
| `test_anis_synth_vs_original.py` | `13F7` (alle Opcodes) | `engine/m13f7.cpp`, `engine/m1f48.cpp` | Zufalls-Bytecode, Teil-Sprites, Bindung per Suche |
| `test_dialog_vs_original.py` | `180C`, `1D22`, `1E17`, `1104:0640` | `engine/m180c.cpp`, `engine/m1d22.cpp`, `engine/m1e17.cpp` | Dialogbäume (echt und synthetisch), Sprechblasen, Auswahlmenü, Eingabe, Textfunktionen |
| `test_walk_vs_original.py` | `15DC`, `12AF:0035`, `1000:01E2` | `engine/m15dc.cpp`, `engine/m1000.cpp` | Wegsuche, Laufen, Ebenenwechsel, Ausrichtung, Sperren, Platzieren in allen Räumen mit NOD |
| `test_m2ea0_vs_original.py` | `2EA0:0E1E…0F16`, `00F0`, `039B…0505` | `engine/m2ea0.cpp` | Sprite-Ziel im Speicher, drei Zeichenvarianten; synthetische Rohbilder mit Maßen über 255 (Bytezähler), Quelle am Segmentende, weit beschnitten; mit `--xp00` gegen XP00 `14EB`: 412 Fälle, 0 Abw. |
| `test_printf_vs_original.py` | `3177:0040/0068`, `3122:0034`, `3110:0007` | `engine/m3110.cpp` | Zufallsformate: Flags, Breite/Genauigkeit, `*`, Größen, alle Umwandlungen außer Gleitkomma, `%n`, ungültige Angaben |
| `test_world_update_vs_original.py` | `19B6:13FA`, `19B6:1588` | `engine/m19b6.cpp` | Statuszeile (Verb, Modus, Namen, Debug-Raumname), Bildschritt der Welt mit Laufen und Dialogen |
| `test_room_setup_vs_original.py` | `19B6:0212/01E9/018E`, `16E3:047E/04EF`, `1F48:074B/0784/08AA/096E` | `engine/m19b6.cpp`, `engine/m16e3.cpp`, `engine/m1f48.cpp` | Raum betreten mit allen Einstiegsarten (Knoten, Türen, −1, 0), Bildfolgen, Ebenen zeigen/verstecken, Raum verlassen; alle Räume |
| `test_actions_dispatch_vs_original.py` | `1E40:009C`, `1E40:0141` | `engine/m1e40.cpp` | Synthetische Raum-/Globaltabellen, Objekte/Gruppen/Platzhalter, Handler ohne Seiteneffekt |
| `test_verbs_vs_original.py` | `19B6:064B…0FB3`, `13D6`, `17D4/17E2`, `0465` | `engine/m19b6.cpp` | Verbsteuerung mit synthetischen Aktionstabellen (Handler-Testrümpfe `mov ax, imm; retf`), Zonen, Tasten, Klicks, Hover |
| `test_room_unload_vs_original.py` | `12D5:0D62`, `1F48:0611` | `engine/m12d5.cpp`, `engine/m1f48.cpp` | Raum verlassen und Folgeraum laden, gleiche/andere Art, Entwicklermodus |
| `test_glob_actions_vs_original.py` | `1FE3:000E…08C3`, `19B6:186C` | `engine/m1fe3.cpp`, `engine/m19b6.cpp` | Globale Standard-Aktionen in 11 Räumen mit zufälligem Objekt/Gruppe/Zone/Inventar/Merkern; 1122 Fälle, Abdeckung 139/149 (fehlt: erfolgreiches Laufen zum Ausgang, Zielraum mit Art 0, Nehmen eines Raumgegenstands) |
| `test_room04_vs_original.py` | `20BC:000E…0173`, `02F7`, `030C`, `19B6:15DB`, `186C`, `1A75` | `engine/m20bc.cpp`, `engine/m19b6.cpp` | Raum 4: Aktionen, Dialog- und ANI-Ereignisse über die globalen Rückrufe, `dlg_say_next`; 314 Fälle, 0 Abweichungen. Abdeckung: Aktionen und ANI-Ereignisse vollständig, Dialogereignisse 48/49, `186C` 34/39 (fehlt: Laufen zu Knoten, braucht Figur auf Graph), `15DB` ohne den Fehlerausgang. `room04_main` nur über den Engine-Lauf geprüft (Schleife endet im Prüfstand nicht) |
| `test_room05_vs_original.py` | `2117:0001…028B`, `048F`, `050A`, `19B6:164D`, `16C4` | `engine/m2117.cpp`, `engine/m20bc.cpp` | Raum 5: Aktionen, Dialog- und ANI-Ereignisse, `dlg_say_next_obj`, `verb_set_target`; 405 Fälle, 0 Abweichungen. Abdeckung: alles außer `room05_main` (Schleife, nur Engine-Lauf) und dem Fehlerausgang von `164D` |
| `test_room14_vs_original.py` | `2407:000F…00D7`, `0205`, `02C0` | `engine/m2407.cpp` | Raum 14 über `roomtest.py`: Aktionen, Rückruf `0067`, Dialog (übergangener Slot `2EC0`), ANI 100–103; 1507 Fälle, 0 Abweichungen. Abdeckung: alles außer `room14_main` und `dlg_slot_end` im Rückruf (braucht laufenden Dialog) |
| `test_room15_vs_original.py` | `245B:000D…00D1`, `019E` | `engine/m245b.cpp` | Raum 15 über `roomtest.py`; 403 Fälle, 0 Abweichungen. Abdeckung: alles außer `room15_main` |
| `test_room16_vs_original.py` | `2485:000B…00BF`, `0255`, `02C8` | `engine/m2485.cpp` | Raum 16 über `roomtest.py`, inkl. Dialogpause (`2F02`, `dlg_slot_pause`/`resume`); 604 Fälle, 0 Abweichungen. Abdeckung: alles außer `room16_main` und einem Zweig von Typ 7/0xE |
| `test_room17_vs_original.py` | `24DE:0000…0027`, `0133` | `engine/m24de.cpp` | Raum 17 über `roomtest.py`; 303 Fälle, 0 Abweichungen. Abdeckung: alles außer `room17_main` |
| `test_room20_vs_original.py` | `2523:0009…00AF`, `01DA` | `engine/m2523.cpp` | Raum 20 über `roomtest.py`: Aktionen, Rückruf, Dialogereignisse; 903 Fälle, 0 Abweichungen. Abdeckung: alles außer `room20_main` |
| `test_room21_vs_original.py` | `254F:0005`, `0059`, `0146` | `engine/m254f.cpp` | Raum 21 über `roomtest.py`; 303 Fälle, 0 Abweichungen. Abdeckung: alles außer `room21_main` |
| `test_room23_vs_original.py` | `25A5:0006`, `0055`, `0254` | `engine/m25a5.cpp` | Raum 23: Aktionen, Dialogereignisse; 306 Fälle, 0 Abweichungen. Abdeckung: alles außer `room23_main` (Schleife, nur Engine-Lauf) |
| `tests/test_pchw.cpp`, `tests/re/pchw.py` | – | `core/pchw.cpp`, `core/pcm.cpp` | Nachgebildete Soundhardware (PIC, DMA, PIT 2, SB16) in C++ und Python mit denselben Fällen; Mischen der Kartenblöcke in die Tonausgabe (`PcmOut`) ([pchw.md](modules/pchw.md)) |
| `roomtest.py` | – | – | Gemeinsamer Rahmen der Raumtests ab Raum 20: Raum laden, Zeiger setzen, zufällige Variablen, Aktionen/Dialog-/ANI-Ereignisse |
| `test_room24_vs_original.py` | `25EB:000F…008A`, `0226`, `0243` | `engine/m25eb.cpp` | Raum 24: Aktionen, Dialog- und ANI-Ereignisse; 305 Fälle, 0 Abweichungen. Abdeckung: alles außer `room24_main` (Schleife, nur Engine-Lauf) |
| `test_room01_vs_original.py` | `207A:0008`, `01AA` | `engine/m207a.cpp` | Raum 1 über `roomtest.py` (Rückruf per `extra`); 406 Fälle, 0 Abweichungen, vollständige Abdeckung; `room01_main` ungetestet |
| `test_room02_vs_original.py`, `test_room03_vs_original.py` | `209A:0097`, `20A7:0106` | `engine/m209a.cpp` | Räume 2 und 3 über `roomtest.py`; je 202 Fälle, 0 Abweichungen; Betreten-Handler ungetestet |
| `test_room06_vs_original.py`, `test_room13_vs_original.py`, `test_room39_vs_original.py` | `2187:017A`, `23FA:008F`, `272B:0118` | `engine/m2187.cpp` | Räume 6, 13, 39 über `roomtest.py`; 303/302/302 Fälle, 0 Abweichungen; Betreten-Handler ungetestet |
| `test_maze_vs_original.py` | `2746:0006…02DE` | `engine/m2746.cpp` | Labyrinth über `roomtest.py` (Zelle 42): Aktionen, Dialog Zelle 79, near-Funktionen des Wegweisers auf zufälliger Tabelle (`3446:0BA3` danach angeglichen, nie beschriebenes Stackbyte); 401 Fälle, 0 Abweichungen. Abdeckung: alles außer `maze_room_main` |
| `test_room07_vs_original.py` | `21B0:000F…0208`, `0662`, `06B4` | `engine/m21b0.cpp` | Raum 7 über `roomtest.py`; 807 Fälle, 0 Abweichungen. Abdeckung: alles außer `room07_main` und drei Nebenzweigen von Typ 9 (`082E`, `0844`, `08E2`) |
| `test_room08_vs_original.py` | `2258:0252`, `035E`, `19B6:1826` | `engine/m2258.cpp` | Raum 8 über `roomtest.py` (Sequenztabellen per `extra`); 607 Fälle, 0 Abweichungen, `0252…0666` vollständig abgedeckt; `room08_main` ungetestet |
| `test_room09_vs_original.py` | `22C1:0007…0152`, `060B` | `engine/m22c1.cpp` | Raum 9 über `roomtest.py`; 508 Fälle, 0 Abweichungen. Abdeckung: alles außer `room09_main` (Palettenflackern ungetestet) |
| `test_room10_vs_original.py` | `2340:0008`, `012A` | `engine/m2340.cpp` | Raum 10 über `roomtest.py`; 606 Fälle, 0 Abweichungen. Abdeckung: alles außer `room10_main` |
| `test_room11_vs_original.py` | `2379:0005`, `0175`, `01CE` | `engine/m2379.cpp` | Raum 11 über `roomtest.py`; 608 Fälle, 0 Abweichungen. Abdeckung: alles außer `room11_main` und `03B3` (`2E92 = 1` bei Figur-0-Änderung) |
| `test_room12_vs_original.py` | `23CD:00FF`, `0172` | `engine/m23cd.cpp` | Raum 12 über `roomtest.py`; 505 Fälle, 0 Abweichungen, `00FF…02B9` vollständig abgedeckt; `room12_main` ungetestet |
| `test_room41_vs_original.py` | `2776:0002`, `0012`, `01C0` | `engine/m2776.cpp` | Labyrinthzelle 41 (Wächter) über `roomtest.py`; 404 Fälle, 0 Abweichungen; alles außer `room41_main` abgedeckt |
| `test_room46_vs_original.py` | `27A9:0005`, `004A`, `0192` | `engine/m2776.cpp` | Labyrinthzelle 46 (Gitter) über `roomtest.py`; 301 Fälle, 0 Abweichungen; alles außer `room46_main` abgedeckt |
| `test_outro_vs_original.py` | `1D84:0008` | `engine/m1d84.cpp` | Abspann mit echten Daten (Raum 1 geladen/entladen, PSMP2L offen); Ende über Druckbit `DS:0474` oder Klick-Countdown `SCRATCH:0F18`; 8 Fälle, 0 Abweichungen; alles außer der unerreichbaren Begrenzung `t > 100h` abgedeckt |
| `test_m1060_main_vs_original.py` | `1060:04BF`, `054A`, `05A3`, `300F:0026`, `302C:000E/0036`, `2FF3:0150` | `engine/m1060.cpp`, `engine/m300f.cpp`, `engine/m2ff3.cpp` | Raumauswahl der Hauptschleife (zufällige `200C/200E/200A`, ohne den CX-Fall), Zahlwandlung, `dos_write_line`; 920 Fälle, 0 Abweichungen |
| `test_dma_vs_original.py` | DMA-Modul 3 (PSMDRV 3, SB16; mit `--module 1`, `2`, `4` die Module für SB 1.x, SB16 mono und SB 2.0/Pro, je 66 Fälle, 0 Abw.): Einrichten/Abschluss, Puffer-IRQ `0A49`, Mischer, Direktausgabe, Einsprünge 17/18/21/22/24, MUS-Rückruf `27C8`, `2975:0469/050B` | `engine/psm_dma.cpp`, `core/pchw.cpp` | Originalcode auf `tests/re/pchw.py`, Port auf `core/pchw`. Verglichen werden Speicher und Gerätelog (Portzugriffe, IRQs). Testschritt `HWTIME` stellt die Gerätezeit vor (IRQs an den Blockenden). Daten: echte Geräusche und Stücke aus PSMP2L mit MUS-Takten. 63 Fälle, 0 Abweichungen, Befehlsabdeckung der Ausgabe ≈ 90 % (Rest: [dma.md](modules/dma.md#portstand)). Modulstapel des IRQ-Handlers ausgenommen; MUS-Messschleife (61h/42h) bleibt beim festen Messwert (`enable_pchw(legacy_pit_cs=…)`); mit `--xp00` gegen XP00 (`1AB4`, Tonhüllen `1076:065A/0756/07A7`): 63 Fälle, 0 Abw. |
| `test_mus_vs_original.py` | MUS-Modul (PSMDRV 5, alle 15 Einsprünge, `0A71`, `0F21`), `2975:0006/0060/00F6/0283/02D4` | `engine/psm_mus.cpp`, `engine/m2975.cpp` | Einbinden an verschiedenen Offsets, echte Stücke mit zufälligen Steueraufrufen und bis 1500 Takten, Stückende nach Vorspulen, OPL3-Umschaltung, Tonhöhen-/Tempo-Extreme, künstliche Stücke (Spurende bei gehaltener Note, Fehlerereignisse), Dienstkette; 141 Fälle, 0 Abweichungen (53 493 OPL-Schreibzugriffe); Abdeckung 1222/1243 Befehle (Rest: Daten, unerreichbar, DMA-Rückruf `8006`, Timer fehlt/Kalibrierung ≥ 100h); mit `--xp00` gegen XP00 (`1AB4`, Tonhüllen `1076:065A/0756/07A7`): 141 Fälle, 0 Abw. |
| `test_options_vs_original.py` | `1C5E:0009…0C27`, `1B7E:0570`, `059C` | `engine/m1c5e.cpp`, `engine/m1b7e.cpp` | Optionsmenü in Raum 4/5/7: zufällige Einstellungen und Tonstatus, Klickfolgen über das Ereignisskript (Punkte weiterschalten, Abfragen Speichern/Laden/Beenden mit Ja/Nein); 41 Fälle, 0 Abweichungen; Abdeckung 97/122. Nicht erreicht: Tastenpfade (100h/105h, s. options.md), Musikzweige ohne Stück. Antworten werden einen Tick nach dem Drücken losgelassen (Stapelreste, siehe [modules/options.md](modules/options.md)) |
| `test_savegame_vs_original.py` | `1EE6:000E…05D3` | `engine/m1ee6.cpp` | Spielstand/Optionen: speichern, verändern, laden (Datei-Overlay des Prüfstands), verfälschter Speicher hinter dem Puffer → `fatal_exit`, Mausgeschwindigkeit, Prüfsumme; 200 Fälle, 0 Abweichungen. Nicht erreicht: DOS-Fehler beim Schreiben, SAV mit falscher Größe |
| `test_room22_vs_original.py` | `256B:000A…0289`, `02A5`, `0379` | `engine/m256b.cpp` | Raum 22 über `roomtest.py`; 503 Fälle, 0 Abweichungen. Abdeckung: alles außer `room22_main` |
| `test_room25_vs_original.py` | `2624:0007…013C`, `0157`, `0281`, `032D` | `engine/m2624.cpp` | Raum 25 über `roomtest.py`; 504 Fälle, 0 Abweichungen. Abdeckung: alles außer `room25_main` und den Zweigen Typ 8 mit Treffer (`03B5`, `03CC`) und Typ 9 ohne Änderung (`041A`) |
| `test_room26_vs_original.py` | `267B:0003…006A`, `015B`, `01FE`, `1284:0001…029A` | `engine/m267b.cpp`, `engine/m1284.cpp` | Raum 26 und Rolltext über `roomtest.py` (`roll_build` einmal, Rückruf Phase 0/1, `roll_seek`/`roll_draw`); 402 Fälle, 0 Abweichungen. Abdeckung: alles außer `room26_main`, Pausenmarke `*` und leere Texttabelle |
| `test_room27_vs_original.py` | `26A0:000C…00C9`, `025C`, `0271` | `engine/m26a0.cpp` | Raum 27 über `roomtest.py`, Tür 0x7B zufällig offen/zu; 604 Fälle, 0 Abweichungen. Abdeckung: alles außer `room27_main` und Typ 0 ohne Figur |
| `test_room28_vs_original.py` | `26D7:0009…0082`, `0130` | `engine/m26d7.cpp` | Raum 28 über `roomtest.py`; 301 Fälle, 0 Abweichungen. Abdeckung: alles außer `room28_main` |
| `test_room29_vs_original.py` | `26EB:000D…003D`, `010B`, `014B` | `engine/m26eb.cpp` | Raum 29 über `roomtest.py`, Dialogpause bis ANI-Ereignis; 505 Fälle, 0 Abweichungen. Abdeckung: alles außer `room29_main` |
| `test_corridor_vs_original.py` | `24F9:0003…00D0`, `01B4`, `01E8` | `engine/m24f9.cpp` | Flure 18/19/30/33/35: Aktionen Raum 18, Aufzugsablauf (2F0E/2F8C/2F8E) über ANI-Ereignisse, Tür-Rückruf; 430 Fälle, 0 Abweichungen, Abdeckung 24/25 |
| `test_lift_vs_original.py` | `2715:0007/0079/0087`, `19B6:1820` | `engine/m2715.cpp` | Aufzugsknöpfe mit gültigen/ungültigen Zielen; 201 Fälle, 0 Abweichungen. `room36_main` über den Engine-Lauf geprüft (Fahrt E → 3) |
| `test_p2l_vs_original.py` | `1E5C`, `1000:02F2`; `--xp00`: `147F`, `1000:02CE` | `engine/m1e5c.cpp`, `m1000.cpp` | Samples, Musikstücke, Abbruchpfade; je 20 Fälle, 0 Abw. |

### Raumtests und Abdeckung
Raummodule laufen über `tests/re/roomtest.py` (Raum laden, Zeiger setzen, zufällige Folgen aus
Aktionen, Dialog- und ANI-Ereignissen). Die Zweigabdeckung misst `tests/re/cov.py` auf einer
Liste von `tools/re/listing.py`, Aufruf aus `tests/re`:

```
python3 ../../tools/re/listing.py 2624:0000 400 > /tmp/l.txt
BIFI_PROBE=../../build/bifi_probe python3 cov.py /tmp/l.txt:2624:0007:0542 test_room25_vs_original 1 500
```

### Allgemeiner Prüfstand für Engine-Funktionen (`tests/re/xp01diff.py`)
Original (Unicorn) und Port (`bifi_probe call …`) laufen auf **demselben Speicherabbild**
(XP01 geladen wie DOSBox); nach jedem Aufruf bzw. jeder Aufruffolge wird der **gesamte
Speicher** verglichen (ohne Emulator-Stapel/Arbeitsbereich 9000h–9FFFh), dazu die
Rückgabewerte. DOS-Dateidienste: im Emulator ein INT-21h-Nachbau mit gleicher Semantik wie
`core/dos.cpp`. Speicheranforderungen: im Emulator läuft der Originalcode von `307D`, im Port
`core::Heap` (1:1-Portierung); DOS 48h/49h/4Ah im Emulator über `xp01diff.DosMcb` (gleich
`core/dosmcb.cpp`, DOSBox-X-Semantik). `Heap.init(ende, setup, dos_block)` stellt die
`307D`-CS-Variablen aus dem Abbild wieder her (auch den selbstmodifizierten Sprung
`CS:0756`), setzt die MCB-Kette zurück und richtet wahlweise den Heap wie `_setenvp` ein und
legt den 40h-Block von `2FB8:0270` an. Testpuffer liegen getrennt ab 6800h.
`Emu.restore` leert den Übersetzungspuffer von Unicorn (`ctl_flush_tb`), sonst läuft nach
dem Zurücksetzen selbstmodifizierter Code veraltet weiter.
`fatal_exit` (`1104:084E`) beendet im Emulator den Lauf (Haltepunkt), im Port wirft es
`FatalExit`; near-Funktionen (Liste `NEAR`) bekommen eine near-Rücksprungadresse
`seg:FFFEh`, an der die Emulation anhält. Der Pseudoaufruf `POKE:0000 (seg, off, wert)`
schreibt zwischen zwei Aufrufen ein Wort in beide Speicher (z. B. Raumnummer). Verglichen wird, ob beide an derselben Stelle abbrechen, und der Speicher bis dahin.
Warte-Stubs in beiden (gleich in `tests/probe.cpp`, `install_watchdog`): Watchdog `29C8:1965`
= `DS:1CF6 += 1` (XP00 `1B07:1965`: `DS:13E4 += 1`; Klick-Countdown und Ereignisskript wie
unten, DGROUP-Offsets des Eingabemoduls umgesetzt); `video_enable/disable` (`10D7:02AB/02BB`,
XP00 `11E8:02A7/02B7`) ohne Wirkung. **Klick-Countdown** `SCRATCH:0F18`
(`xp01diff.CLICK_COUNT`): ungleich 0 → jeder Watchdog-Aufruf zählt herunter, bei 0 wird
`DS:0474 |= 10h` (Druckbit links, sonst vom Maus-Rückruf) – Eingabe mitten in einer Warteschleife.
**Ereignisskript** `SCRATCH:0F1A` (Index) / `0F20` (bis 16 × `{Verzögerung, x, y, Bits}`,
`xp01diff.EVENT_SCRIPT`): der aktuelle Eintrag zählt je Watchdog-Aufruf herunter; bei 0 bewegt
sich die Maus (Bit 8000h: Zeiger absolut auf `DS:0486/0488` und `DS:0396 |= 3`, sonst Mickeys
relativ), Bit 4000h setzt die Maustasten (INT 33h/05h) auf `Bits & 3`, sonst `DS:0474 |= Bits &
1FFFh`; Bit 1000h ist stattdessen eine Taste (x = Scancode, y = BIOS-Wort, Handler über die
IVT bzw. `kbd_irq`); Bit 2000h ruft danach `input_timer_slot(1)` (`2819:0D10`) auf wie der Timer-Interrupt
(im Emulator über ein kleines Sprungstück bei `SCRATCH:0FA0`; nach dem Überschreiben wird
Unicorns Übersetzungscache für die Adresse geleert, sonst läuft der alte Code). Ohne dieses Bit laufen
Zeigerabfrage, Zonenprüfung und Tastenzustand nicht, da der Prüfstand keinen Timer-IRQ hat.
Die Maushardware (`SCRATCH:0F00`) liest das Prüfprogramm vor und schreibt sie nach jedem
Schritt (POKE wirkt also auch darauf).
Ein `fatal_exit` innerhalb eines Aufrufs wird als solcher gemeldet (nicht als Befehlsgrenze).
**Gerätelog**: OPL-Schreibzugriffe (Indexport 388h/38Ah/220h/222h/228h, dann Datenport) und
protokollierte Aufrufe der Timer-Treiber-API (Tests stubben `29C8:11BE/10EE`) werden als
8-Byte-Einträge `<Art, a, b, c>` gesammelt und mit dem Log des Prüfprogramms verglichen (hinter
Speicher und DAC). PIT-Kanal 2 liefert der MUS-Messschleife 456 Takte (`PIT_MEASURE`, wie im
Port). Pseudoaufrufe `SERVICE:0000` (Dienstkette `2975:0006` mit AX BX CX DX ES DI, Ergebnis
CX:AX) und `MUSTICK:0000` (Timer-Routine `MUS 0A71` des eingebundenen Moduls).
**Geschriebene Dateien**: INT 21h/3Ch/40h/3Eh legen Dateien in einem Overlay ab, das für die
übrigen Aufrufe derselben Folge gilt (Öffnen, Suchen); das Prüfprogramm schreibt in ein eigenes,
leeres Benutzerverzeichnis je Lauf (`/tmp/bifi_probe_user_<pid>`, wird gelöscht).

Gefundene und nachgebildete Original-Eigenheiten: Clipping von `sprite_draw_clip` (links/oben
beschnitten → rechts/unten nicht), `dirty_copy_age` (Flag ≥ 2), `copy_rect_mark` (ohne
Zeilenvorschub), Wortzugriffe an Offset `0xFFFF` (kein Umlauf des zweiten Bytes).

## 2. Einheitstests (`build/bifi_tests`)
Formate und Prüfsummen der Originaldateien (nur mit `BIFI_DATA=<Ordner mit BIFI.PAK>`),
Regeln des Zeitgebers, Bildübergabe zwischen den Threads.

## 3. Beobachtungen am laufenden Original (DOSBox-X, `tools/dbx`)
Bisher: Zeitgeber-Raster und Zähler, RNG-Startzustand, Musik-Zeilenrate (siehe die
jeweiligen Modul-Dokumente); Durchspiel und Bilder an den Haltepunkten (Abschnitt 4), Zustand
Bild für Bild (Abschnitt 5). Im Port: Eingabeskripte mit virtuellem Zeitstempel (`--input`,
[modules/runner.md](modules/runner.md)) und `--shot`/`--frame`.

## 4. Durchspieltest (Regression, `tests/playthrough/`)
Ein Komplettdurchlauf vom neuen Spiel (Hauptmenü von XP00) bis zum Abspann und dem Mausklick,
mit dem XP01 endet (errorlevel 0) – mit aufgezeichneten Eingaben, ohne Fenster, in virtueller
Zeit (rund 100 min Spielzeit, gut 20 s Rechenzeit im Release-Build).
- `durchspiel.txt`: Schrittliste aus Befehlen des Eingabeskripts (`click` mit Zonencode oder
  Gegenstand `iN`, `choose` mit Optionsnummer, `w` = `wait`, `save`/`reload` über das
  Optionsmenü). Nur Zahlen, keine Spieltexte. Zweimal wird gespeichert und sofort wieder
  geladen (Spielstand-Pfad mitgeprüft). Der Weg folgt einer veröffentlichten Lösung; jeder
  Schritt wurde im Port nachvollzogen, Abweichungen der Spiellogik vom Erwarteten am Original
  geprüft (z. B. Raum 27, Tür und Knopf; Raum 31, Pause von Slot 0).
- `gen.py`: Schrittliste → Eingabeskript (`--shots ORDNER` speichert zusätzlich ein Bild je `w`).
- `run.sh [--update] [BIFI2]`: spielt durch (`--shot … --frame end`, eigenes leeres
  Benutzerverzeichnis) und vergleicht die Spur mit `durchspiel.expect`: je `wait` Skriptzeit,
  virtuelle Zeit, Raum und Inventar (bzw. die Optionsnummern eines Dialogmenüs), dazu
  Skriptfehler und das Programmende. Spieltexte werden herausgefiltert. Zusätzlich muss ein
  Spielstand geschrieben worden sein. `--update` schreibt die Spur neu (nach gewollten
  Änderungen am Zeitverhalten).
- Daten: `BIFI_DATA` (Ordner mit `BIFI.PAK`), sonst das lokale
  Originalverzeichnis im Projekt; fehlt beides, wird der Test übersprungen.

Die Spur ist streng: jede Änderung an Zeitverhalten, Zufall oder Spiellogik verschiebt die
virtuellen Zeiten. Das ist gewollt (Regressionstest); der Abgleich mit dem Original geschieht
auf Funktionsebene (Abschnitt 1) und durch Beobachtung (Abschnitt 3).

**Abgleich mit dem Original (2026-12-02):** Dieselbe Schrittliste im Original unter DOSBox-X
abgespielt (`tools/dbx/replay.py`, Echtzeit ≈ 2 h 15 min): an allen **284 von 284**
Haltepunkten gleicher Raum, gleiches Inventar bzw. gleiche Optionsnummern wie der Port
(`tests/playthrough/compare_original.sh`). Zeiten werden dabei nicht verglichen (DOSBox-X läuft
in Echtzeit); nach dem abschließenden Mausklick ist das VGA-Bild schwarz (Rückkehr zu DOS,
UNVERIFIED: Textmodus nicht eigens geprüft). Beobachtung in `re/private/obs/replay_full/`.

**Bildvergleich an den Haltepunkten (2026-12-02):** Bilder des Ports (`gen.py --shots`) gegen
die des Originals (`replay.py --png`), `tools/dbx/compare_shots.py`: 284 Paare, 6 pixelgleich,
Median 226, Maximum 2543 von 64000 Pixeln (RGB-Abstand > 8). Die größten Abweichungen (w218,
w078, w139 angesehen) sind sämtlich Zeitphasen – Abspann-Seite, Cursorposition, Position eines
umherlaufenden Nebencharakters, Zeile eines Hintergrundgesprächs; Raum, Figuren, Panel und
Inventar stimmen. Ein pixelgenauer Vergleich bräuchte gleiche Zeit im Original (DOSBox-X in
virtueller Zeit), das bietet der Prüfstand bisher nicht.

**Windows-Build (2026-12-02):** Cross-Build mit llvm-mingw (`packaging/windows/zip.sh`), unter
Wine: `bifi_tests.exe` 21 Tests, 0 Fehler; Durchspieltest (GUI-Programm, Ausgabe nach stderr
umgeleitet) mit derselben Spur wie `durchspiel.expect` (nach Entfernen der CR). Datenordner
mit Umlauten (`Daten-äöü`) über die Kommandozeile gefunden und in `bifi2.cfg` gemerkt –
`SDL_main` liefert argv in UTF-8. Spielstand unter `%APPDATA%\bifi2\bifi2\`.

## 5. Bildweiser Zustandsvergleich mit dem Original (`tools/dbx/framelog.py`)
Prüft die Spiellogik Bild für Bild: Das Original wird unter DOSBox-X aufgezeichnet, der Port
spielt die Aufzeichnung nach und vergleicht bei jedem `game_frame` (XP01 `19B6:01E9`) seinen
Zustand mit dem des Originals.

**Aufzeichnen:** `tools/dbx/framelog.py --game re/private/run/c --out re/private/obs/NAME
[--limit N] [--rng] [--trace SSSS:OOOO …] [--snap N …]`. XP01 startet über eine Stapeldatei (PSP 0814h wie im Port,
direkt gestartet wäre es 0812h), Karte SB16, in der Kopie von `PSMCFG4.DAT` Musik und Digitalton
aus (ohne Karte bricht das Original mit dieser Datei ab: „PSM-Fehler … DMA-SAMPLES“),
`cycles=fixed 3000` (bei 20000 rechnet das Original rund 1000 Bilder/s, die Datei würde
mehrere GB groß). Gespielt wird mit `replay.py`-Logik bis zum N-ten `w` der Schrittliste.
Die Logpoints des DOSBox-X-Patches (`LOGPOINT`, `tools/dbx/README.md`) schreiben, ohne
anzuhalten, `OUT/frames.bin`:

| Kennung | Stelle (XP01) | Inhalt |
|---|---|---|
| 1 | `19B6:01E9` game_frame | DGROUP `DS:0000…302F`, RNG-Zustand `303D:0002` (4 Byte) |
| 2/3 | `2819:0D8D`/`0D9C` (nach INT 33h 0Bh/05h in der Eingabe-Zeitscheibe) | Register |
| 4/5 | `2819:0CAC`, `159F` / `15A6` (dieselben Aufrufe außerhalb: `input_init`, `input_reset`) | Register (CX/DX bzw. AX) |
| 6 | `303D:0024` rnd_range (nur mit `--rng`) | 8 Byte ab SS:SP: Rücksprung, lo, hi |
| 7 | `1C5E:0699`, Ende der Einblend-Schleife des Optionsmenüs | RNG-Zustand |
| 8 | `--trace`-Adressen (Ghidra-Adresse) | 10h Byte ab SS:SP |
| 9 | `2819:0D22` Zeitscheibe nach ihren Zählern | AX = Ticks, `DS:03B6` (Bit 15 = Cursor eingefroren) |
| 0Ah | `2819:0837` (`kbd_get`), `080C` (`kbd_wait`): Taste aus dem Ring genommen | AX = BIOS-Tastenwort |

**Nachspielen:** `BIFI_FRAMELOG=OUT/frames.bin bifi2 --engine --shot x.bmp --frame end`, mit
`OUT/c/PSMCFG4.DAT` im (leeren) Benutzerordner, ohne Spielstand (`src/engine/framereplay.h`).
- Bei jedem `game_frame` vergleicht der Port DGROUP (ohne den Zählerblock `DS:1CE8…1CFF`) und
  den RNG-Zustand mit dem Original, meldet Unterschiede (`Bild N: … DS:Adr Original/Port`) und
  übernimmt dann beides. So zeigt jeder Unterschied das Bild, in dem er entsteht.
- Die Eingabe-Zeitscheibe (50 Hz, im Original im Timer-Interrupt) läuft im Port nach einem
  `game_frame` nicht; ihre Wirkung kommt mit dem nächsten DGROUP. Bilder, in denen sie im
  Original die Maus las (Kennung 2/3 eines Zeitscheibenlaufs), werden übernommen, aber nicht
  verglichen. In Schleifen ohne `game_frame` (Optionsmenü) läuft sie und bekommt die
  aufgezeichneten Mauswerte. Ob ein Paar 2/3 zur Zeitscheibe gehört, zeigt Kennung 9: ein Lauf
  bei nicht eingefrorenem Cursor beginnt mit 9, ein synchroner Aufruf von `input_tick` (aus
  `cursor_show`/`cursor_unfreeze`) läuft nicht über `2819:0D22`. Der Stapel taugt dafür nicht
  (im Optionsmenü läuft die Zeitscheibe auf dem Programmstapel, später auf dem Rückrufstapel).
- Tasten (Kennung 0Ah, seit 2026-12-09): Der Tastaturring `CS:06D0` liegt nicht in DGROUP. Der
  Port bedient `kbd_peek`/`kbd_get` beim Nachspielen aus den Tasten, die das Original im selben
  Bild aus dem Ring nahm, nicht aus seinem eigenen Ring. Vereinfachung: Eine Taste ist ab
  Bildbeginn sichtbar, auch für eine Abfrage, die das Original vor ihrem Eintreffen machte; der
  DGROUP-Vergleich würde das zeigen. Damit gehen `save`/`reload` (Esc) in `framelog.py`.
- Zeitscheibe bei eingefrorenem Cursor (Kennung 9 mit `DS:03B6` Bit 15): Sie zählt nur
  `DS:03B8`/`0466` hoch. Das nächste `cursor_show`/`cursor_unfreeze` holt nach (`input_tick`,
  `input_reset`, also auch die Maustaste), wenn genug Ticks aufgelaufen sind. So kommt etwa der
  Klick auf eine Dialogzeile an. Der Port sieht bis zum nächsten Bild-Datensatz voraus, summiert
  diese Ticks und zählt sie beim ersten `cursor_show`/`cursor_unfreeze` des Bildes dazu
  (`FrameReplay::frozen_ticks`). UNVERIFIED: dass der Interrupt immer vor diesem ersten Aufruf
  liegt; ein Bild (s. u.) deutet auf eine Ausnahme. Seit 2026-12-05: Ticks vor einem
  `input_reset` des Spiels (Kennung 4/5, auf die kein synchrones `input_tick` folgt) entfallen,
  denn der Reset löscht `03B8`/`0466`. Die eigene Zeitscheibe des Ports läuft bei
  eingefrorenem Cursor innerhalb von Spielbildern nicht mehr (sie zählte in langen Bildern, etwa
  beim Raumwechsel mit über 100 eingefrorenen Läufen, doppelt). Beleg `framelog11` Bild 39 082,
  39 923, 62 282, 73 019, 121 589.
- `BIFI_FRAMELOG_DEBUG=1` meldet je Bild die verbrauchten Mausaufrufe (Datensatznummer),
  `frozen_ticks` und die Zeitscheibenläufe des Ports, dazu Bilder, in denen der Wechsel der
  Zeigerpuffer (`DS:0458`) des Ports vor der Übernahme von dem des Originals abweicht.
- Synchrone Mausaufrufe (4/5) bekommen die Werte des Originals der Reihe nach. Wie oft sie vor
  einem Bild vorkommen, hängt vom Zeitverhalten ab; überzählige werden übersprungen bzw. mit 0
  beantwortet und gezählt.
- Kennung 7: Die Einblend-Schleife würfelt, bis 1 s vergangen ist (Original bei 3000 Zyklen
  rund 30 000-mal, Port rund 500-mal). Dort übernimmt der Port den RNG-Zustand.
- Bilder mit Zeitscheibe werden seit 2026-12-05 auch verglichen, ohne die Felder, die die
  Zeitscheibe selbst schreibt (Eingabemodul `DS:0380…04FF`, Mausposition, Hover-Zone und
  Cursor-Zufall `DS:19A8…19BF`). Meldung `Bild N (Zeitscheibe): …`.
- Zeitscheibe vor der Bildlogik: Der Timer-Interrupt kommt im Original meist in der Warteschleife
  am Bildende, dann wirkt die gelesene Maus im nächsten Bild (Port: über den übernommenen
  DGROUP). Kommt er früher im Bild, wertet die Bildlogik die neue Maus schon im selben Bild aus.
  Die Folgen außerhalb von DGROUP (etwa ein Hover-Text im Sprechblasenpuffer auf dem Heap) gehen
  dem Port dann verloren. Beleg `framelog14` Bild 27 480: Mausweg −36 in der Zeitscheibe. Das
  Original schreibt „Zu den Studios“ in den Puffer von Slot 0 (`32B4:0000`, Abbild 27 500),
  der Port behält „03 0B Ja, tu das mal.“ und meldet in Bild 27 481 Ereignis 7 und andere
  Blasenmaße (`1E40`, `1E4A`, `1E4E`). Danach geht die Figur nicht los (`1772` bleibt 43h).
  Die Aufzeichnung zeigt nicht, wann im Bild der Interrupt kam (der Zähler zählt Datensätze).
  Daher zwei Wege: ein Klick mit `input_reset` im selben Bild (Kennung 4 nach dem Lauf) zeigt es
  direkt. Sonst findet `tools/dbx/framereplay_force.py OUT` die Bilder durch wiederholtes
  Nachspielen. Ein Bild `N (Zeitscheibe)` mit Unterschieden kommt in `BIFI_FRAMELOG_FORCE=N,…`,
  falls das Vorziehen den Unterschied beseitigt. In diesen Bildern läuft die Zeitscheibe des
  Ports am Bildanfang mit den Werten des Originals. Ergebnis in `OUT/force.txt`.
  Ein Eintrag `N:k` (seit 2026-12-10) lässt die ersten k Zeitscheiben des Originals in diesem
  Bild am Bildanfang laufen, jede mit ihren Werten. Nötig, wenn das Original in einem Bild
  mehrmals die Maus las und erst ein späterer Lauf die Bewegung oder die Taste brachte:
  `framelog17` Bild 41 987 (zwei Läufe, der zweite mit 40/−12 Mickeys, danach Text weg und
  Verbzustand zurückgesetzt), `framelog15` Bild 216 731 (drei Läufe, erst der dritte mit
  Taste). `--batch` versucht `N:9`, wenn `N` nicht hilft. Benutzerordner fürs Nachspielen von
  Hand immer frisch anlegen: Eine `bifi2.cfg` aus einem früheren Lauf schaltet den Ton ein
  (`sound = 1`) und überstimmt die PSMCFG4.DAT der Aufzeichnung; der Port läuft dann anders.
- `BIFI_FRAMELOG_RNG=1` listet die Würfe beider Seiten je Bild (mit `--rng` aufgezeichnet,
  mit dem ANI-Objekt bei Animationsdauern) und die Aufrufe der `--trace`-Adressen; der Port
  meldet dazu `sprite_play_seq`, `sprite_play_seq_any` und `room04_dialog_event` (`20BC:030C`),
  `BIFI_FRAMELOG_SNAP=N:datei,…` schreibt wie `--snap N` 1 MB Speicher am Anfang von Bild N,
  dahinter die DAC-Palette (768 Byte, 6 Bit; beim Original seit dem Patch vom 2026-12-08).

**Ergebnis (2026-12-02, Optionsmenü → neues Spiel → Raum 1 → Raum 4 bis zum zweiten
Dialogmenü, `--limit 2`, 20 784 Bilder):** 14 033 Bilder verglichen, davon **eins mit
Unterschieden**; RNG-Würfe in allen 1519 Bildern mit Würfen gleich; `sprite_play_seq` (103
Aufrufe) und Raum-4-Dialogereignisse (19) in Werten und Bildnummern gleich.
- Bild 18 857: `DS:0396`/`0397` FF/00, `0458` 00/04, `0464` 14/13, `0466` 00/01
  (Original/Port): Im Original lief hier ein `input_reset`, im Port nicht. **Seit dem eigenen
  70-Hz-Rücklauf (2026-12-03, `Machine::wait_vretrace`) gleich**: Nachgespielt am 2026-12-05
  ist `framelog10` in allen 14 033 verglichenen Bildern gleich (0 Bytes Unterschied). Der
  Rücklauf in Cursor-Übergängen lag vorher an der Bildgrenze und verschob damit die Lage der
  eingefrorenen Zeitscheibe im Bild (Deutung; UNVERIFIED im Einzelnen).
- Die frühere Animationsabweichung in Raum 4 (ab Bild ≈ 20 066, ein zusätzlicher Wurf
  `13F7:183C` im Original) war ein Fehler des Nachspielens, nicht des Ports: Der Klick auf die
  Dialogzeile kam im Original über das Nachholen nach einer eingefrorenen Zeitscheibe
  (synchrones `input_tick`/`input_reset` liest Taste 1 in Bild 19 891). Ohne diese Ticks bekam
  der Port den Klick nicht, die Dialogereignisse (8,0), (9,0), (1,0) und
  `sprite_play_seq(6EA5:0009, 5)` fehlten, die Animation lief anders. Belegt mit Kennung 8/9
  (Rückrufstapel SS 3236, Programmstapel 3031); behoben mit `frozen_ticks`.
- Vor der RNG-Übernahme (Kennung 7) liefen die Animationen von Anfang an phasenverschoben:
  Der Raumaufbau würfelt Animationsdauern mit dem schon verschiedenen Zustand.

**Ergebnis 2026-12-05 (alle Aufzeichnungen, mit Vergleich der Zeitscheibenbilder und
`framereplay_force.py`):**

| Aufzeichnung | Bilder | verglichen | vorgezogen | mit Unterschieden |
|---|---|---|---|---|
| `framelog10` | 20 784 | 20 783 | 2 | 1 |
| `framelog11` | 123 505 | 123 504 | 68 | 7 (vorher 469) |
| `framelog12` | 31 264 | 31 263 | 7 | 2 |
| `framelog13` | 28 292 | 28 291 | 4 | 1 |
| `framelog14` | 28 587 | 28 586 | 7 | 1 (vorher 26 bei nur 19 659 verglichenen) |

Was bleibt:
- In jeder Aufzeichnung 1–7 Bilder `058C`/`1E2E` (Dialogmenü: gewählte Zeile, Neuzeichnen) in
  einem langen Bild mit mehreren Zeitscheibenläufen. Das Menü meldet seine Hover-Zone
  (`DS:19B8`) erst im Lauf des Bildes an, die Zeitscheibe trifft sie danach, `dlg_input` sieht
  sie noch im selben Bild. Vorziehen an den Bildanfang hilft nicht. Nur DGROUP, im nächsten Bild
  wieder gleich.
- Die früheren Abweichungen in `framelog11` bei `0466`/`input_reset` (Bild 39 082, 39 923,
  73 019, 121 589) und die zwei überzähligen Mausaufrufe des Ports in Bild 62 282 sind seit
  dem Verwerfen der Ticks vor einem Reset und dem Abschalten der eigenen eingefrorenen
  Zeitscheibe behoben (s. o.). Damit bleibt in allen Aufzeichnungen nur der Fall
  `058C`/`1E2E`.

**Speicher- und Pixelvergleich an Speicherabbildern (2026-12-05,
`tools/dbx/framereplay_mem.py OUT`):** Für Aufzeichnungen mit `--snap N …` schreibt der Port
an denselben Bildern sein Abbild (`BIFI_FRAMELOG_SNAP`, mit `OUT/force.txt`). Verglichen werden
der Bildpuffer der Engine (`DS:1D24`, Pixel ab +8), VGA `A000` und der Speicher von `0824:0000`
bis `9FFF:000F` ohne DGROUP, dazu die DAC-Palette, wenn beide Abbilder sie haben. Den Heap überträgt der Nachspieler nicht, er wird also unabhängig
geprüft. Rückgabewert 0, wenn nichts Unerklärtes bleibt.
- `framelog14`, 544 Abbilder (Bild 15 000–28 575, alle 25 Bilder; Raum 1, Raum 4 mit
  Dialogmenüs): **Bildpuffer in allen 544 pixelgleich.** Speicher außerhalb DGROUP gleich bis
  auf die bekannten Bereiche unten, also auch der ganze Heap (Raumbilder, Sprites,
  Animationszustand, Textpuffer).
- VGA: Im Original weicht VGA in allen 544 Abbildern vom Bildpuffer nur in einem Kästchen um
  die Zeigerposition (`DS:19AC/19AE`, höchstens 12 Pixel daneben) ab. Der Puffer ist also das ganze Bild
  ohne Zeiger. VGA beider Seiten gleich in 188 Abbildern, in den übrigen 356 nur im Zeiger des
  Originals oder in Zeigerresten des Ports (VGA des Ports ≠ eigener Puffer), sonst 0 Pixel.
  Ursache der Reste ist das Nachspielen: Der Zeiger wird im Original in der Zeitscheibe
  gezeichnet. Seine Hintergrundpuffer liegen auf dem Heap (`DS:045A/045E`), welcher gilt, steht
  in DGROUP (`DS:0458 ^= 4`). Mit der übernommenen DGROUP stellt der Port ab Bild 18 796 (erste
  Abweichung von `0458`) zeitweise aus dem anderen Puffer wieder her. Sichtbar wird das ab
  Bild 19 550, wenn sich der Zeiger bewegt. Der Zeichenweg des Zeigers ist im Differenztest
  `test_m2819_vs_original.py` (mit A000) geprüft.
- Bekannte Abweichungen im Speicher (Port bildet sie bewusst nicht nach): gesicherte DS/Vektoren
  im Startup (`1000:01C6`, `0377`), gesicherter INT-9-Vektor (`2819:0450`), Sprungtabelle des
  Tontreibers (`2975:030C`), Timerkern `29C8` (Zustand im `VirtualPit`, Vektoren), Clip-Zwischenwerte
  `2EA0:00C2…00D3` (`m2ea0.cpp`), gesicherte Vektoren `2FB8:00F2…0101`, Programmstapel
  (DGROUP-Ende bis Arena `DS:007D`), Rückruf-Stapel des Timers (Heapblock mit 7Eh Paragraphen,
  `xalloc(7D0h)` aus `sys_init`), Zeigerpuffer, Kettenglied von DOSBox bei `9FFF:0000`.
  Alle in allen Abbildern gleich bleibend, außer Zeigerpuffer, Timerkern und Clip-Zwischenwerten.

- `framelog15` (2026-12-09, `--limit 60`, Haltepunkte 1–60: Räume 4, 18, 5, 36, 32, 10, 31,
  20, 34, 23, 24, 22, 33; 219 477 Bilder; 640 Abbilder mit Palette, alle 250 Bilder bis Bild
  160 000): Bildpuffer in allen 640 pixelgleich, VGA nur Zeiger/Zeigerreste (wie oben),
  Speicher nur bekannte Abweichungen. **Palette zuerst in allen 640 verschieden:** Der Port lud
  beim Wechsel auf Mode 13h die BIOS-Standardpalette nicht (`hw_set_mode13` war im Runner nicht
  belegt, docs/modules/sysinit.md). Die Einträge, die das Spiel nie setzt (64–79, 192–207,
  210–223), waren 0 statt der BIOS-Werte. In keinem Abbild kam eine dieser Farben im Bild vor.
  Seit der Korrektur: Palette in allen 640 gleich.
- `framelog15`, Zustand je Bild (`framereplay_force.py --resume`, 253 vorgezogene Bilder):
  219 476 verglichen, **36 mit Unterschieden**. 7 sind der Dialogmenü-Fall `058C`/`1E2E`,
  1 Bild (216 731, `1E18`/`1E19` im Dialog-Slot): drei Zeitscheiben im Bild, erst die dritte
  las die Taste; seit 2026-12-10 mit `216731:9` beseitigt (35 Bilder mit Unterschieden). 28 sind die
  Geräuschfolge in Raum 5 (`DS:2DA4`, dazu die Würfe, docs/modules/rooms/room05.md): Ein
  Schritt fällt, wenn der 1/100-s-Zähler `DS:1CF6` bei der Abfrage vor `game_frame` über 10
  liegt. Im Original steht er am Anfang von Bild 200 387 auf 10, der Schritt fällt trotzdem
  noch in diesem Bild (Bild 200 388: `2DA4` 6 → 5): Der Timer-Interrupt zählt zwischen
  Bildanfang und Abfrage weiter. Der Port sieht nur den übernommenen Stand 10 und macht den
  Schritt ein Bild später. Zeitverhalten innerhalb des Bildes, keine Logikabweichung.
- `framelog16` (2026-12-09, Haltepunkte 1–177, bis zum ersten `save`; 599 041 Bilder, 599
  Abbilder mit Palette, alle 1000 Bilder): Ohne Liste hängt der Port bei Bild ≈ 288 000 in
  `walk_update` (Raum 24): Verpasste Klicks lassen Daten außerhalb von DGROUP auseinanderlaufen.
  `framereplay_force.py --batch` (4 Läufe, 16 min, 5844 vorgezogene Bilder) beseitigt das.
  Bildpuffer in allen 599 pixelgleich, Palette gleich, VGA nur Zeiger/Zeigerreste, Speicher
  nur bekannte Abweichungen. Zustand je Bild: **52 mit Unterschieden**, alle Abfragen des
  1/100-s-Zählers `DS:1CF6` vor `game_frame` (der Interrupt zählt im Bild weiter) bzw. der
  Dialogmenü-Fall:
  - 15 × `058C`/`1E2E` (Dialogmenü), 27 × Raum 5 (`2DA4`, wie oben);
  - 6 × Raum 7 (`21B0`, Bild 346 547…346 671, nur RNG): Abfrage `1CF6 > 14h` bei `2DCE` = 10h,
    dann Ton und `1CF6 = rnd(0, 0Ah)`. Am Anfang von Bild 346 546 steht `1CF6` auf 20, im
    nächsten auf 1: Das Original würfelte noch in 346 546, der Port erst ein Bild später;
  - 4 × Raum 25 (`2624:0157`, Bild 470 902…486 189, `2F62`): Abfrage `1CF6 > 3Ch`; am
    Anfang von Bild 470 901 steht `1CF6` auf 60 (= 3Ch), das Original löschte `2F62` trotzdem
    noch in diesem Bild (Bild 484 071 ebenso).
- `framelog17` (2026-12-09, ganzes Durchspiel, Haltepunkte 1–284 mit zweimal Speichern und
  Laden über Esc, Kennung 0Ah; 906 775 Bilder, 906 Abbilder mit Palette, ohne den Abspann nach
  w284): `framereplay_force.py --batch` (8215 vorgezogene Bilder). Bildpuffer in allen 906
  pixelgleich, Palette gleich, VGA nur Zeiger/Zeigerreste. Speicher: neben den bekannten
  Bereichen drei neue, alle erklärt und in `framereplay_mem.py` eingetragen:
  - Tastaturring `2819:06D0…0713` (ab dem ersten Speichern): Das Original hat Esc (`011B`) im
    Ring, der Port bedient Tasten beim Nachspielen aus der Aufzeichnung.
  - Spielstandpuffer `3374:000A…0013`: `savegame_write` (`1EE6:023F`) schreibt die BIOS-Ticks
    `0000:046C` und seedet damit die Prüfsummen. Die BIOS-Ticks gleicht das Nachspielen nicht ab.
  - `3446:0BA3` (ab Bild 774 000): das unbelegte Stapelbyte aus `maze_compute_dirs`
    (docs/modules/rooms.md), Original 20h, Port 0. Eintrag für Raum 91, keine Labyrinthzelle.
  Zustand je Bild: **210 mit Unterschieden**:
  - 13 × Dialogmenü `058C`/`1E2E`;
  - 194 × Abfrage von `DS:1CF6` vor `game_frame` (wie oben, jeweils steht der Zähler am
    Bildanfang genau auf der Schwelle): Raum 5 `2DA4` (28), Raum 25 `2F62` (5), Raum 46
    `2FA6` (10, `1CF6 > 32h`, `27A9:008F`), Raum 6 `2DB0` (56) und Raum 39 `2F96` (41, beide `1CF6 > 32h`,
    `m2187.cpp`), dazu 54 nur mit Zufallszustand in den Räumen 7, 9, 6, 39;
  - 2 × nur Zufallszustand im Bild nach dem Speichern (599 563, 796 747; nach dem Laden
    nicht): `savegame_write` seedet den Spiel-Zufallsgenerator (`rnd_seed`, `303D:0006`) mit
    den BIOS-Ticks, s. o.;
  - 1 × Bild 41 987 (Zeitscheibe): zwei Zeitscheiben im Bild, erst die zweite brachte die
    Mausbewegung (Text weg, Verbzustand zurückgesetzt). Seit 2026-12-10 mit `41987:9`
    beseitigt: **209 Bilder mit Unterschieden**, alle erklärt.
- `framelog18` (2026-12-10, ganzes Durchspiel bis zum Spielende: nach w284 Klick, Abspann
  (`pause` × 1,3, `--pause-scale`), Mausklick, 60 s Nachlauf; 931 044 Bilder, 931 Abbilder):
  `--batch` (6 Läufe, 9445 Einträge, davon 2 mit `:9`). Bildpuffer in allen 931 pixelgleich,
  Palette gleich, VGA nur Zeiger/Zeigerreste, Speicher nur bekannte Bereiche. Zustand je Bild:
  **192 mit Unterschieden**, keiner im Abspann (letzter bei Bild 901 016): 12 × Dialogmenü,
  177 × Abfrage von `DS:1CF6` (Räume 5, 6, 7, 9, 25, 39, 46 wie oben), 2 × Zufallszustand nach
  dem Speichern (599 368, 796 500), 1 × Bild 154 788: `DS:0396` Original FFFFh, Port 7 nach dem
  langen Raumwechsel 12h → 4 (Bild 154 787, Zeiger eingefroren, drei `input_reset`, danach ein
  nachholendes `input_tick`). Der Port hat die Zone unter dem Zeiger schon geprüft, das Original
  nach dem letzten Neuaufbau der Zonenliste noch nicht; ab dem nächsten Bild gleich. UNVERIFIED:
  Reihenfolge von nachgeholten Ticks und Zonen-Neuaufbau innerhalb des Bildes (in `framelog17`
  am selben Raumwechsel kein Unterschied).

Kosten: Aufzeichnung ≈ 2,5 min Echtzeit und 250 MB je 20 000 Bilder, Nachspielen ≈ 1 min.
