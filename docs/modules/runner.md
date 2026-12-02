# Engine-Lauf im Programm (Entwicklungsmodus `--engine-room N`)

Code: `src/engine/runner.{h,cpp}`. **Kein Originalcode.** Der Runner verbindet die portierten
XP01-Funktionen mit der Plattformschicht. `--engine` startet das portierte `xp01_main`
(`1060:000A`, [mainloop.md](mainloop.md)); `--engine-room N` ist der Entwicklungsmodus unten.

## Ablauf
1. `XP01.EXE` aus BIFI.PAK entpacken und wie DOS laden (PSP 0814h, Relokationen).
2. Startzustand wie in DOSBox beobachtet ([sysinit.md](sysinit.md#belege)):
   - argc/argv aus `--arg` (ohne: argc 1, siehe [Kommandozeile](#kommandozeile)), `_psp`, DOS 5.0.
   - BIOS-Tastaturpuffer `0040:001A…0082`.
   - INT-33h-Vektor ≠ 0 (Maus vorhanden).
   - argv-Tabelle `3031:1FF8` wie im Original. Programmpfad `C:\XP01.EXE` bei `3031:2000`
     (wie in DOSBox-X gestartet; die 16 Byte bis zum MCB `3232` reichen nicht für längere Pfade).
   - Turbo-C-Speicherstart ([heap.md](heap.md#startzustand-turbo-c-start-10000000-dosbox-x)):
     Umgebungsblock `07CA` mit den vier DOSBox-Variablen (`PATH`, `COMSPEC`, `PROMPT`,
     `BLASTER`), PSP:02 = `9FFFh`, PSP:2C = `07CAh`, `DS:0069/006B/006D/0075/007D/0081/0085`,
     MCB-Kette (`core::DosMcb::reset`, Programmblock bis Stapelende), danach `_setenvp`:
     `mem_alloc(DS:006D)` → `DS:0065` und Zeigertabelle (erste Anforderung, richtet den Heap ein).
   - Hardware-IRQ-Vektoren 0Ah–0Fh, 70h–77h und Turbo-C-conio-Zustand `DS:196A…1976` wie in
     DOSBox ([sysinit.md](sysinit.md#abgleich-nach-sys_init-dosbox-x-2026-11-25)).
   - Entwicklungshilfe: Mit `BIFI_DUMP_SYSINIT=datei` schreibt `--engine-room` den 1-MB-Speicher
     direkt nach `sys_init` in die Datei (Abgleich mit DOSBox-X).
3. Haken: Kartenerkennung (`--no-sound` = keine Karte), OPL-Schreibzugriffe an `Machine::opl_write`.
   Mit Ton: nachgebildete SB16 (`Machine::hw`, Port 220h, IRQ 7, DMA 1) an `Xp01::attach_pchw`,
   ihre IRQs laufen in `Machine::advance` zur virtuellen Zeit ([pchw.md](pchw.md#einbindung-ins-spiel)).
   `PSMCFG4.DAT` anlegen, falls sie im Nutzerordner fehlt. Sie stammt vom Sound-Setup und
   steht nicht in BIFI.PAK. Inhalt: die 16h Byte von `DS:04A2`, dann die Kartenwerte einer
   SB16 stereo (Musik 388h, digital 220h, Kartentyp 4).
   Option `--card N` (nicht im Original, dort wählt man die Karte mit PSMCFG4.EXE): das
   Kartentyp-Wort `+22h` wird für diesen Lauf ersetzt (`Vfs::overlay`, die Datei bleibt
   unverändert); 0 SB 1.x, 1 SB 2.0, 2 SB Pro, 3 SB 16 mono, 4 SB 16 stereo,
   5 SB-kompatibel ([sound.md](sound.md#auswahl-der-treiber-sys_init)). Nachgebildet wird
   immer die SB16; sie nimmt auch die Befehle der älteren Module an.
4. `sys_init`, dann der portierte Anfang von `xp01_main`:
   - `game_init_resources`, `panels_load`.
   - Speicherprobe `xalloc`/`mem_free2`.
   - Rückpuffer setzen und löschen, dann `panel_init`.
5. Raumschleife wie die Hauptschleife (`1060:0189`): Ist der Handler aus der Raumtabelle (+2C)
   portiert, wird er aufgerufen (bisher Raum 4). Sonst folgt ein generischer Ersatz, der dem
   allgemeinen Teil der Raum-Handler entspricht (Beleg `20BC:0196 room04_main`):
   1. `room_enter`; `DS:200E` ist dabei noch der alte Raum.
   2. `200E = 200C`, `room_setup(200C, DS:200A)`, `room_show`.
   3. Schleife `input_get_event` / `input_process` / `game_frame` (`20BC:02C3…02D7`), bis
      `200A ≠ 0`.
   4. `ani_save_state`, `room_leave`, `room_unload`.
   5. Weiter mit dem Raum aus `200C`.

   Im Ersatz fehlt der raumeigene Teil (Sprite-Sequenzen beim Betreten, automatische
   Gespräche).
6. Eingang `DS:200A` beim Start: `--entry`, Standard ist der erste Ausgang des Raums
   (Raumtabelle +02; Raum 4: 6Eh, Tor zu Raum 18). Mit −1 bekommt die Spielfigur keine
   Position und bleibt unsichtbar.

## Spiel (Standard, ohne Moduswahl; früher `--xp00`)
`run_xp00_dev`: XP00 geladen wie in DOSBox-X, Turbo-C-Startzustand nach `kStartXp00`
(Abweichungen zu XP01: Variablen +0Ch, Arena mit SP/16, CPU-Typ `DS:0096`, MCB-Name „XP00“;
Belege [xp00.md](xp00.md#abgleich-nach-dem-systemstart-dosbox-x-2026-11-26)), dann
`Xp00::xp00_main` (Systemstart, Intro, Menü, Jukebox). `run_bifi_bat` folgt `BIFI.BAT`: bei
errorlevel 0 Speicher frisch, dann XP01 ab `xp01_main` mit denselben Argumenten. Das Original
zeigt dann zuerst die Spieloptionen (DOSBox-X 2026-12-01, `re/private/obs/trans1`). Das
Eingabeskript läuft in virtueller Zeit weiter; XP01 bekommt nur die Ereignisse, die XP00 noch
nicht verbraucht hat. Plattformanbindung (Zeitgeber, Karte, Maus/Tastatur,
Bild) gemeinsam mit XP01 (`connect_platform`).

## Kommandozeile
`--arg TEXT` (mehrfach möglich) entspricht `%1…%5` in `BIFI.BAT`. Die Argumente gehen an XP00
und an XP01.
- PSP:80 wie bei DOSBox-X: Anzahl, vor jedem Argument ein Leerzeichen, dann 0Dh.
  Beobachtet: `bifi.bat /JUKEBOX` ergibt `09 " /JUKEBOX" 0D`, die leeren `%2…%5` erscheinen
  nicht; ohne Argumente `00 0D`.
- argc/argv baut `setargv` wie Turbo C `__setargv` (XP00 `0035:000B`, XP01 `0037:000F`,
  CL.LIB:SETARGV):
  - Unter SP−2 (SP = Stapelende) liegen `(1 + Schwanzlänge + 1 + Namenslänge + 1) & ~1` Byte:
    Programmpfad mit Null, danach die Argumente, jedes mit Null.
  - Trennzeichen sind Leerzeichen, Tab und 0Dh; mehrere Trennzeichen zählen als eines.
  - `"…"` hält Leerzeichen zusammen, `\"` steht für ein Anführungszeichen.
  - Darunter liegt die Tabelle mit argc+1 Far-Zeigern, der letzte ist NULL.
- Abgleich: Mit `/JUKEBOX` liegt die Tabelle bei `174A:21EC` und die Texte bei `21F8`/`2204`,
  ohne Argumente bei `21F8`/`2200`. Beides ist byte-gleich mit DOSBox-X (Speicherabbild nach
  dem Start, `BIFI_DUMP_SYSINIT`).

## Plattformhaken
- `hw_vretrace` → DAC übernehmen, `Machine::wait_vretrace()` (nächster Beginn eines virtuellen
  VGA-Rücklaufs, 70,086 Hz, unabhängig vom Bildtakt; [settings.md](settings.md)), Eingaben
  verarbeiten.
- `hw_watchdog`/`hw_spin` → `Machine::spend_cpu()` (virtuelle CPU-Zeit), Eingaben.
- Maus: relative Fensterbewegung → Mickeys für INT 33h/0Bh wie der Maustreiber von DOSBox-X
  mit Standardwerten (siehe [input.md](input.md#maustreiber-mickeys-je-fensterpixel)): 1 Mickey
  je Fensterpixel, Bewegungen über 1 Pixel × 50²/3600 + 1/3; Nachkommareste laufen auf.
  Ein zusätzlicher Faktor (nicht original: Einstellungsmenü bzw. `--mouse-scale`, Standard 1)
  wirkt im Frontend auf die Fensterbewegung, vor dieser Umrechnung. Tasten
  links/rechts = Bit 0/1.
- Tastatur: Scancode (Set 1, E0-Präfix für erweiterte Tasten) an `kbd_irq` mit
  BIOS-Wort aus einer US-Tabelle. UNVERIFIED: Das Original lief mit deutschem
  Tastaturtreiber.

## Optionen
| Option | Wirkung |
|---|---|
| (keine) | Spiel wie `BIFI.BAT` (XP00, dann XP01); `--xp00` wird noch angenommen und ist wirkungslos |
| `--engine-room N` | Start in Raum N |
| `--input DATEI` | Eingabeskript, Zeit in Sekunden virtueller Zeit. Befehle: `T move DX DY`, `T down B`, `T up B`, `T key SC` (hex), `T keydown/keyup SC`, `T moveto X Y`, `T click CODE` (hex), `T zones`, `T wait`, `T choose N`, `T shot DATEI`, `T peek OFF` (Wort `DS:OFF` nach stderr), `T peek SSSS:OOOO [N]` (N Byte dezimal, Standard 16, ab Ghidra-Adresse). Deterministisch zusammen mit `--shot`/`--frame`. |
| `--arg TEXT` | Kommandozeilenargument des Spiels (z. B. `/JUKEBOX`), siehe [Kommandozeile](#kommandozeile) |
| `--lenient` | **Abweichung vom Original, nur zum Erkunden:** Aufrufe nicht portierter Funktionen (Raum-Handler `20BC:…` usw.) werden gemeldet und liefern 0, statt abzubrechen |
| `--shot DATEI --frame N` | Bild N als BMP speichern (ohne Fenster: `SDL_VIDEODRIVER=dummy`); `--frame end`: laufen, bis das Spiel selbst endet, letztes Bild speichern (Durchspieltest) |

`moveto` (Entwicklungshilfe, nicht original, wie `tools/dbx/dbx.py moveto`): Mickeys in
geschlossener Schleife (Schritt = 2 × Abstand, höchstens ±40, der nächste erst, wenn das Spiel
die letzten abgeholt hat), bis die Cursorposition des Spiels (XP00 `DS:0270/0272`, XP01
`DS:0486/0488`) X, Y ist. Grund: Die Mausbeschleunigung des Spiels
([input.md](input.md#mausbewegung-mouse_read_accel-0d79)) macht feste Mickey-Folgen schwer
vorhersagbar.

`click CODE` und `zones` (Entwicklungshilfen für Durchspieltests, nicht original): Beide lesen
die Zonenliste des Spiels (Kopf `DS:0496` in XP01, im XP00 über `in_ds`; Eintrag `+0`
nächster, `+4` Bit 0 aktiv, `+8/+A` x/y, `+C/+E` Breite/Höhe, `+10h` Code, siehe
[input.md](input.md)). `click` fährt den Cursor wie `moveto` zur Mitte der ersten aktiven Zone
mit diesem Code, hält dann Taste 0 0,1 s lang (wie die aufgezeichneten Skripte; 4 Bilder
reichten im Dialogmenü nicht) und lässt los; gibt es keine solche Zone,
erscheint eine Meldung auf stderr und nichts passiert. Solange ein `click`/`choose` des Skripts läuft,
warten die folgenden Skriptereignisse (sie kommen danach sofort, wenn ihre Zeit schon erreicht
ist); ein einfaches `moveto` hält nichts an, weil es um sein Zielpixel pendeln kann. Codes: Raumobjekte mit gesetztem Bit 15
(z. B. `C087`), Verbknöpfe `101`…`107`, Inventarfächer `11E`…`125`, Blättern `115`/`116`
([panel.md](panel.md)). `click iN` klickt den Gegenstand N (hex): Das Fach ergibt sich aus der
sortierten Liste `DS:1664…` und dem ersten sichtbaren Eintrag `DS:1663`; liegt er außerhalb der
8 sichtbaren Fächer, wird vorher mit `115`/`116` geblättert (das Spiel blättert selbst, wenn ein
neuer Gegenstand außerhalb liegt – feste Fachcodes treffen dann einen anderen Gegenstand).
`zones` schreibt alle aktiven Zonen (Code, x, y, Breite, Höhe) nach
stderr – zum Nachsehen der Codes beim Schreiben eines Skripts.

`wait` und `choose N` (nur XP01, nicht original): Spieldauern (Laufen, Dialoge) sind schwer
vorherzusagen. `wait` hält den Rest des Skripts an, bis eine laufende Bewegung/ein Klick des
Skripts fertig ist und das Spiel 0,25 s lang Eingaben annimmt; alle späteren Zeiten verschieben
sich um die Wartezeit (Skriptzeiten sind also nominell). „Nimmt Eingaben an“ heißt:
- ein Dialogmenü ist offen (Slot-0-Zustand `DS:1E1A` = 1 oder 5, [dialog.md](dialog.md)), oder
- freies Spiel: Modus `DS:2D3A` ≤ 1, Leiste nicht gesperrt (`DS:2D46` Bit 1,
  [verbs.md](verbs.md)), Dialogslot 0 frei oder pausiert (`DS:1E1A` = 0 oder 2: Nach manchen
Sätzen der Spielfigur bleibt Slot 0 minutenlang im Zustand 2; das Original nimmt dabei Klicks an,
beobachtet 2026-12-01 in DOSBox-X mit einem Spielstand aus dem Port, Flur 2. Stock, Tür C270h,
dann Ausgang D16Eh → Raum 20; Slot 1 trägt Hintergrundgespräche aus `dlg_say_slot1`, die z. B. in Raum 10 nie enden), Spielfigur auf einem
  Knoten (`DS:1796` ≠ −1, [walk.md](walk.md)), Leiste freigegeben, nicht gedimmt, nicht
  versteckt (`DS:057C/057E/0582`, [panel.md](panel.md)).

Beim Ende meldet `wait` auf stderr „frei (Raum N), Inventar …“ (Gegenstandsnummern ab
`DS:1664`, Anzahl `DS:1662`) oder „Menü, Optionen …“ (Nummern aus der Zeilentabelle des Menüs,
darunter die Optionstexte aus dem Puffer von Slot 0, `DS:1E38`, Anzahl `DS:1EC6`; jede Option
ist dort von einer leeren Zeichenkette gefolgt). Die Cursorbewegung von `click`/`choose` endet,
sobald der Cursor innerhalb der Zone liegt (halbe Größe − 2 um die Mitte): Die Beschleunigung
des Spiels lässt ihn sonst um das Zielpixel pendeln. nach 600 s ohne Ende bricht es mit den Zustandswerten ab
(`BIFI_DBG_WAIT=1`: Zustandswerte bei jedem Bild). `choose N` klickt im offenen Menü
(Zone 200h; Menüdaten `DS:058A`: Zeilen, `+A` Zeilenhöhe, `+C` far Tabelle Option je Zeile,
siehe `dlg_input` `180C:0F22`) auf die erste Zeile der Option N. Statt N geht auch ein
Textstück der Option (Rest der Zeile, z. B. `choose Kollisions`); eingecheckte Skripte nehmen
Nummern, damit keine Spieltexte ins Repository gelangen.

`shot DATEI` speichert das aktuelle Bild (VGA-Speicher und DAC des Programms) als BMP – zum
Ansehen der Menüs und Räume beim Schreiben eines Durchspielskripts.

Beispiel (Raum 7, Eröffnungsdialog):
```
1 wait          # Menü, Optionen 1 2 3
1 choose 2
1.1 wait        # nächstes Menü
1.1 choose 1
1.2 wait        # … danach Raumwechsel, „frei (Raum 33)“
```

Umgebungsvariable `BIFI_DBG_MOUSE`: Cursorposition, Verb, Modus, Objekt und Zone alle
0,25 s auf stderr.

## Stand (2026-12-01)
- Alle Raumhandler der Raumtabelle sind portiert ([PROGRESS.md](../PROGRESS.md)).
- `bifi2` ohne Moduswahl läuft wie `BIFI.BAT`: Intro, Hauptmenü und Jukebox, dann XP01 ab `xp01_main`.
  Abgeglichen mit DOSBox-X: Menü, Jukebox, Übergang und Spieloptionen.
- `--engine-room N` bleibt Entwicklungsmodus (Start ohne Optionsmenü und Spielstand).
- `--lenient` ist nur noch für Entwicklungszwecke da.
