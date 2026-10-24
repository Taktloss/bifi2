# Versteckte Kommandozeilen-Schalter (XP01)

Beleg: `XP01 1060:06C7` (`debug_flags_from_cmdline`), Zusammensetzen der Namen über
`1060:067C`/`1060:05BA`, Suche in argv über `cmdline_option` (`1104:0E6C`). Ergebnis in
`DS:1F38`.

Die Namen stehen nicht im Klartext im Programm, sondern werden aus zwei verschleierten
Bausteinen (Far-Segment `3181:1877…189C` und `DS:0088…00A7`) zusammengesetzt; dem Ergebnis
wird `#` vorangestellt. Das erste Zeichen eines Bausteins bestimmt die Decodierung:
`a` = Rest rückwärts, `b` = jedes Zeichen −1, `c` = erster Buchstabe groß, sonst = Rest
unverändert (Tabelle `1060:066C`). Bei `c` wird der Buchstabe **im Baustein selbst**
(Speicher) groß gesetzt. Vergleich mit argv[1…] exakt, Groß-/Kleinschreibung zählt
(`cmdline_option(name, 0)`). Alle acht Namen und ihre Flags per Emulation bestätigt
(2026-10-24, `tests/re/test_m1060_opts_vs_original.py`); Korrektur: der Schalter für 0020
heißt `#RaumInfo` (vorher falsch `#InfoRaum` – die Bausteine werden in der Reihenfolge
`DS:00A7`, dann `3181:1888` zusammengesetzt).

| Schalter | Bausteine | Flags | Wirkung (Stand) |
|---|---|---|---|
| `#DeBug` | „cde“ + „aguB“ | FFFF | alles |
| `#MasterBug` | „bNbtufs“ + „aguB“ | 7FFF | alles außer Entwicklermodus |
| `#MasterCheat` | „bNbtufs“ + „bDifbu“ | 803F | Entwicklermodus + Cheats 01–20 |
| `#JumpCheat` | „apmuJ“ + „bDifbu“ | 0001 | Raumsprung mit F2, Beenden mit F10 (s. u.) |
| `#KillDiag` | „bLjmm“ + „agaiD“ | 0002 | UNVERIFIED (Dialoge überspringen?) |
| `#MemStat` | „bNfn“ + „cstat“ | 0008 | Speicherstatistik `XP01STAT.DMP` (`1060:000A`) |
| `#HighSpeed` | „*High“ + „bTqffe“ | 0010 | UNVERIFIED |
| `#RaumInfo` | „amuaR“ (`DS:00A7`) + „aofnI“ (`3181:1888`) | 0020 | UNVERIFIED (Raumanzeige „[ %s (%02d) ]“ in `19B6:1435`) |

Weitere Bits: `8000` Entwicklermodus (lädt `RESOURCE.TMP\…`; wird gelöscht, wenn
`RESOURCE.TMP\DIALOG.DLX` fehlt, `1060:02CF`), `4000` (Hauptschleife setzt
`timer_set_base_rate(0xFFFF)`, `1060:016D`).

## Weitere Schalter
`/VERSION` (Klartext, `DS:0644`): Versionstext aus PRGVER.DAT ausgeben und beenden
([formats/resources.md](../formats/resources.md#prgverdat)).

## Tastenkürzel im Raum (`19B6:10A7`, Tabelle `19B6:139A`)
Tastencodes nach `key_translate` (Klasse·256 + Code, siehe [input.md](input.md); Klasse 4/5/6
= Umschalt/Strg/Alt + F1–F10, belegt `2819:097B`):

| Taste | Code | Bedingung | Wirkung |
|---|---|---|---|
| Esc | 0100 | – | Optionsmenü (`19B6:10FB`, Verb 0Eh) |
| Tab | 0105 | – | Mauszeiger zur nächsten Zone (`19B6:0E8E`) |
| F2 | 0302 | Bit 0001 | Raumwahl mit Raumnummer und -name, Esc/Enter (`19B6:04CA`) |
| F10 | 030A | Bit 0001 | Spiel sofort verlassen (`DS:200C = −2`) |
| Umschalt+F1 | 0401 | – | `timer_set_base_rate(0xFFFF)` (`19B6:0DA7`, Wirkung UNVERIFIED) |
| Umschalt+F2 | 0402 | Bit 0004 | alle Gegenstände 1–47 ins Inventar (`inv_add`, `19B6:1157`) |
| F3 | 0303 | Bit 0001, `DS:2D46` & 2 | `19B6:17E2` (Leiste wieder einblenden, UNVERIFIED) |

Damit ist Bit 0001 (`#JumpCheat`) der Raumsprung über F2 belegt.

Für den Port: Schalter als Option nachbilden (gleiche Namen), Wirkungen in Phase 4 je Bit
belegen.

## Weitere Kommandozeilenoption `/TEXT:n` (XP01 `1060:0010…0043`)
Zahl 8…24 (sonst ignoriert) → `DS:02BA` (Standard 20) = Teiler der Helligkeitsrampe 0
(`pal_ramp_build(0, 0, n)` in `sys_init`), mit der `pal_load` die obere Palettenhälfte
(Farben 0x80…0xFF) als abgedunkelte Kopie von 0x00…0x7F erzeugt (Hintergrund unter
Texten/Menüs). Kleiner = dunkler. Port: Option `text_dim`, Rampen per Emulation geprüft
(`tests/re/test_palette_vs_original.py`).
