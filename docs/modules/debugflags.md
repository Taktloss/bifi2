# Versteckte Kommandozeilen-Schalter (XP01)

Beleg: `XP01 1060:06C7` (`debug_flags_from_cmdline`), Zusammensetzen der Namen über
`1060:067C`/`1060:05BA`, Suche in argv über `cmdline_option` (`1104:0E6C`). Ergebnis in
`DS:1F38`.

Die Namen stehen nicht im Klartext im Programm, sondern werden aus zwei verschleierten
Bausteinen (Far-Segment `3181:1877…189C` und `DS:0088…00A7`) zusammengesetzt; dem Ergebnis
wird `#` vorangestellt. Das erste Zeichen eines Bausteins bestimmt die Decodierung:
`a` = Rest rückwärts, `b` = jedes Zeichen −1, `c` = erster Buchstabe groß, sonst = Rest
unverändert (Tabelle `1060:066C`).

| Schalter | Bausteine | Flags | Wirkung (Stand) |
|---|---|---|---|
| `#DeBug` | „cde“ + „aguB“ | FFFF | alles |
| `#MasterBug` | „bNbtufs“ + „aguB“ | 7FFF | alles außer Entwicklermodus |
| `#MasterCheat` | „bNbtufs“ + „bDifbu“ | 803F | Entwicklermodus + Cheats 01–20 |
| `#JumpCheat` | „apmuJ“ + „bDifbu“ | 0001 | UNVERIFIED (Raumsprung? vgl. Raumwahl in `19B6:04CA`) |
| `#KillDiag` | „bLjmm“ + „agaiD“ | 0002 | UNVERIFIED (Dialoge überspringen?) |
| `#MemStat` | „bNfn“ + „cstat“ | 0008 | Speicherstatistik `XP01STAT.DMP` (`1060:000A`) |
| `#HighSpeed` | „*High“ + „bTqffe“ | 0010 | UNVERIFIED |
| `#InfoRaum` | „aofnI“ + „amuaR“ | 0020 | UNVERIFIED (Raumanzeige „[ %s (%02d) ]“ in `19B6:1435`) |

Weitere Bits: `8000` Entwicklermodus (lädt `RESOURCE.TMP\…`; wird gelöscht, wenn
`RESOURCE.TMP\DIALOG.DLX` fehlt, `1060:02CF`), `4000` (Hauptschleife setzt
`timer_set_base_rate(0xFFFF)`, `1060:016D`).

Für den Port: Schalter als Option nachbilden (gleiche Namen), Wirkungen in Phase 4 je Bit
belegen.
