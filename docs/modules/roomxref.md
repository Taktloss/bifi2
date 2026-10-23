# Querverweise der Raummodule (erzeugt)

Erzeugt mit `tools/re/roomxref.py` aus den lokalen Listings. Nur Direktwerte; `?` = berechneter
Wert, `~n` = globaler Dialogbaum (Argument `~n`, siehe `dlg_say`). Var = Index ab `DS:2B98`
(hex). `inv~ a→b` = Gegenstand a durch b ersetzen. Zuordnung Modul ↔ Raum: [rooms.md](rooms.md).

```
== 1FE3
   Var gelesen:     03 0A 14
   Var geschrieben: 14
   inv+   ?
   inv-   25 12 11
   inv?   28 ? ?
   inv~   23→24 34→25 6→7 11→12 6→8 7→8
   say    ~9 ~8 ~7 ~6 ~13 ~2 ? ~3 ~4 ~5 ~5 ~76 ~0 ~1 ? ~39 ? ? ? ? ? ~73 ? ? ? ?
   rnd_range: 11
== 2117
   Var gelesen:     04 05 06 07 08 09
   Var geschrieben: 04 05 07 09 0A
   inv+   15 11 13 6
   inv-   14 16
   say    26 25 15 17 20 21 22 0 ? 1 30 29 28 29 ?
   rnd_range: 4
== 2187
   Var gelesen:     
   Var geschrieben: 
== 21B0
   Var gelesen:     0E 0F 26
   Var geschrieben: 0E 26
   inv+   20 20 46 42 41 41 27 23 45 24
   inv-   ? 44 45 46 44 45 41 42 42 26 24 23 46
   inv?   27 24 23 24 23 46
   say    13 18 14 15 16 17 9 10 ? ~23 ~22 ~24 ? ? 2 7
   rnd_range: 5
== 2258
   Var gelesen:     
   Var geschrieben: 
   inv-   29
   say    5
   rnd_range: 3
== 22C1
   Var gelesen:     15 16 18 19 1A 1B
   Var geschrieben: 15 24
   inv~   19→20
   say    10 ? 13 ? 16 ? 19 ? 6 ? ~16 0
   say1rnd 1
   rnd_range: 9
== 2340
   Var gelesen:     
   Var geschrieben: 
== 2379
   Var gelesen:     
   Var geschrieben: 
   inv+   17
== 23CD
   Var gelesen:     
   Var geschrieben: 
== 23FA
   Var gelesen:     
   Var geschrieben: 
== 2407
   Var gelesen:     1D 41
   Var geschrieben: 1D 41
   inv+   31
   inv-   31 30
   inv?   31
   say    ? 9 0
   say1   3
== 245B
   Var gelesen:     1E 22
   Var geschrieben: 1E 22
   inv+   5
   inv-   32 22
   inv?   22 32
   say    ? 4 5 2 10
== 2485
   Var gelesen:     23 25 36
   Var geschrieben: 25 36
   inv+   19 41
   inv-   43
   inv?   43 27
   say    0 ? ? 6
   rnd_range: 2
== 24DE
   Var gelesen:     0E 26
   Var geschrieben: 0F 26
   say    ?
   rnd_range: 1
== 24F9
   Var gelesen:     27
   Var geschrieben: 
   say    ? 22 23 25 ?
   rnd_range: 2
== 2523
   Var gelesen:     1C 28
   Var geschrieben: 28
   inv+   32
   inv-   17
   say    0 1 8
== 254F
   Var gelesen:     2B
   Var geschrieben: 2B
   inv?   8
   say    5 ?
   rnd_range: 1
== 256B
   Var gelesen:     0C 0E 10 27 2E 3C
   Var geschrieben: 10 27 3C
   inv+   9 23 4
   inv?   23 23 23
   say    ~73 10 ? 25 26 ?
   rnd_range: 2
== 25A5
   Var gelesen:     09 0E 2F
   Var geschrieben: 0E 2F
   inv+   34
   inv?   16 34
   say    ? 23
   rnd_range: 3
== 25EB
   Var gelesen:     06 0E 2E 2F 30
   Var geschrieben: 06 27 2E 2F 30
   inv+   40 37
   say    3 4 5 6 2
== 2624
   Var gelesen:     31 3F
   Var geschrieben: 10 31 3F
   inv?   28
   say    ? 4 5 5 5 5 ? ?
   rnd_range: 5
== 267B
   Var gelesen:     15 33
   Var geschrieben: 33
   say    5 6 ?
   rnd_range: 1
== 26A0
   Var gelesen:     34 3B
   Var geschrieben: 20 34 3B
   inv+   38
   say    ? 18 ~1 19
   say1   ?
   rnd_range: 2
== 26D7
   Var gelesen:     34 3A
   Var geschrieben: 3A
   say    3 1 ?
   rnd_range: 2
== 26EB
   Var gelesen:     
   Var geschrieben: 42
   inv+   14
   inv-   38
   say    6 ?
   say1rnd 0
   rnd_range: 1
== 2715
   Var gelesen:     
   Var geschrieben: 
== 272B
   Var gelesen:     
   Var geschrieben: 
== 2746
   Var gelesen:     36 37
   Var geschrieben: 36 37
   inv+   26
   say    ? 0
== 2776
   Var gelesen:     38
   Var geschrieben: 38
   say    9
== 27A9
   Var gelesen:     3E
   Var geschrieben: 3E
   inv?   27
   say    10
   rnd_range: 3
```
