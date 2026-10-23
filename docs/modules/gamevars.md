# Spielvariablen `DS:2B98…2BE5` (XP01)

0x4E Byte Rätsel- und Gesprächszustand, als Block in SAVEGAME.SAV gespeichert
([../formats/savegame.md](../formats/savegame.md), Kopie in `savegame_save`/`savegame_restore`).
Die Tabelle ist **erzeugt** (`tools/re/gamevars.py --md`, aus den lokalen Listings und
`re/symbols/xp01.names.txt`); Einzelzugriffe mit Adressen: `tools/re/gamevars.py [VAR]`.

Lesart:
- Schreiber/Leser = Raum (`roomNN`, `roomsNN` = mehrere Räume mit gemeinsamem Handler,
  `glob` = globale Aktionstabelle) bzw. Funktion; `=n` geschriebener Wert, `=inc`/`=or`/…
  verändernder Zugriff; in Klammern die Werte, mit denen verglichen wird.
- **Dialogzähler**: Adresse geht an `dlg_say_next`/`dlg_say_next_obj` (`19B6:15DB`/`164D`):
  bei jedem Aufruf wird der nächste Dialogbaum aus einer Liste gesprochen, der Zähler
  bleibt am letzten Eintrag stehen.
- „kein direkter Zugriff“: in den Listings weder gelesen noch geschrieben (nur mit dem
  Block gespeichert/geladen); ob ungenutzt, ist UNVERIFIED (indirekte Zugriffe möglich).

Die inhaltliche Bedeutung je Variable (welches Rätsel) wird beim Durchgehen der
Raummodule ergänzt (offen).

| Var | DS | Schreiber (Werte) | Leser (Vergleiche) | Art |
|---|---|---|---|---|
| 00 | `2B98` | room04=0, room04=1 | room04 (1) |  |
| 01 | `2B99` | room04=1, room04=2 | room04 (1, 2) |  |
| 02 | `2B9A` | room04 (Zähler) | room04 (0, 5) | Dialogzähler |
| 03 | `2B9B` | glob=inc | glob (0) |  |
| 04 | `2B9C` | room05=1 | room05 (0) |  |
| 05 | `2B9D` | room05=1, room05=2, room05=3 | room05 (0, 1, 2) |  |
| 06 | `2B9E` | room24=1 | room05, room24 (0) |  |
| 07 | `2B9F` | room05=and, room05=or | room05 | Bits |
| 08 | `2BA0` | room05 (Zähler) | room05 (0) | Dialogzähler |
| 09 | `2BA1` | room05=1 | room05, room23 (0) |  |
| 0A | `2BA2` | room05=1 | glob (1) |  |
| 0B | `2BA3` | room07 (Zähler) | – | Dialogzähler |
| 0C | `2BA4` | room07 (Zähler) | room22 (0) | Dialogzähler |
| 0D | `2BA5` | room07 (Zähler) | – | Dialogzähler |
| 0E | `2BA6` | room07=4, room07=5, room07=6, room23=1, room23=2, room23=3 | room07, room17, room22, room23, room24 (2, 3) |  |
| 0F | `2BA7` | room17=1 | room07 (0) |  |
| 10 | `2BA8` | room12=2, room22=3, room25=1 | room08, room12, room22 (1, 2, 3) |  |
| 11 | `2BA9` | room08 (Zähler) | – | Dialogzähler |
| 12 | `2BAA` | room08 (Zähler) | – | Dialogzähler |
| 13 | `2BAB` | room08 (Zähler), room08=1, room08=2 | room08 (0) | Dialogzähler |
| 14 | `2BAC` | glob=1, room08=2 | glob, room08 (0) |  |
| 15 | `2BAD` | room09=1 | room09, room26 (1) |  |
| 16 | `2BAE` | room09=inc | room09 (0) |  |
| 17 | `2BAF` | room09=inc | room09 (0) |  |
| 18 | `2BB0` | room09=inc | room09 (0) |  |
| 19 | `2BB1` | room09=inc | room09 (0) |  |
| 1A | `2BB2` | room09=inc | room09 (0) |  |
| 1B | `2BB3` | room09=inc | room09 (0) |  |
| 1C | `2BB4` | room11=1 | room11, room20 (0, 1) |  |
| 1D | `2BB5` | room14=4, room14=5, room14=inc | room14 (3) |  |
| 1E | `2BB6` | room15=1, room15=2, room15=3, room15=4, room15=5 | room15 (4) |  |
| 1F | `2BB7` | – | – | kein direkter Zugriff |
| 20 | `2BB8` | room27=1 | – |  |
| 21 | `2BB9` | – | – | kein direkter Zugriff |
| 22 | `2BBA` | room15=1 | room15 (0) |  |
| 23 | `2BBB` | room16=1 | room16 (1) |  |
| 24 | `2BBC` | room09=1 | – |  |
| 25 | `2BBD` | room16=1 | room16 (0) |  |
| 26 | `2BBE` | room07=1, room17=2, room17=3, room17=4 | room07, room17, room23 (0, 1, 2, 4) |  |
| 27 | `2BBF` | room22=1, room22=2, room22=3, room22=4, room24=0 | room18, room22 (0) |  |
| 28 | `2BC0` | room20=1, room20=2, room20=3 | room10, room20 (4) |  |
| 29 | `2BC1` | – | – | kein direkter Zugriff |
| 2A | `2BC2` | room21 (Zähler) | – | Dialogzähler |
| 2B | `2BC3` | room21=1 | room21 (0) |  |
| 2C | `2BC4` | room22 (Zähler) | – | Dialogzähler |
| 2D | `2BC5` | – | – | kein direkter Zugriff |
| 2E | `2BC6` | room24=1 | room22, room24 (0) |  |
| 2F | `2BC7` | room23=2, room24=1, room24=3 | room23, room24 (1, 2) |  |
| 30 | `2BC8` | room24=1 | room24 (0) |  |
| 31 | `2BC9` | room25=1 | room25 (0, 1) |  |
| 32 | `2BCA` | room25 (Zähler) | – | Dialogzähler |
| 33 | `2BCB` | room26=1 | room26 (0) |  |
| 34 | `2BCC` | room27=1, room27=3, room27=4, room28=2 | room27, room28 (2) |  |
| 35 | `2BCD` | – | – | kein direkter Zugriff |
| 36 | `2BCE` | maze_enter_prison=3, room02=2, room16=1, room16=4, room16=5, room16=6 | maze_enter_prison, room02, room16 (0, 2, 3, 6) |  |
| 37 | `2BCF` | maze_enter_prison=1 | maze_enter_prison, maze_room_handler (0) |  |
| 38 | `2BD0` | room41=1 | room12, room41 (0, 1) |  |
| 39 | `2BD1` | room04 (Zähler), room04=3, room04=8, room04=9, room04=inc | room04 (3, 4, 8) | Dialogzähler |
| 3A | `2BD2` | room28=1 | room28 (0) |  |
| 3B | `2BD3` | room27=1 | room27 (0, 1) |  |
| 3C | `2BD4` | room22=1 | room22 (0) |  |
| 3D | `2BD5` | room22 (Zähler) | – | Dialogzähler |
| 3E | `2BD6` | room46=1 | room46 (0, 1) |  |
| 3F | `2BD7` | room25=1 | room25 (0) |  |
| 40 | `2BD8` | room25 (Zähler) | – | Dialogzähler |
| 41 | `2BD9` | room14=1 | room14 (0) |  |
| 42 | `2BDA` | room29=1 | room29 (0) |  |
| 43 | `2BDB` | room22 (Zähler) | – | Dialogzähler |
| 44 | `2BDC` | – | – | kein direkter Zugriff |
| 45 | `2BDD` | – | – | kein direkter Zugriff |
| 46 | `2BDE` | – | – | kein direkter Zugriff |
| 47 | `2BDF` | – | – | kein direkter Zugriff |
| 48 | `2BE0` | – | – | kein direkter Zugriff |
| 49 | `2BE1` | – | – | kein direkter Zugriff |
| 4A | `2BE2` | – | – | kein direkter Zugriff |
| 4B | `2BE3` | – | – | kein direkter Zugriff |
| 4C | `2BE4` | – | – | kein direkter Zugriff |
| 4D | `2BE5` | – | – | kein direkter Zugriff |
