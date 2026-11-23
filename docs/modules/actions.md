# Aktionstabellen (Verb × Objekt → Handler)

Belege: XP01 `1E40` (Assembler). Registrierung: `1E40:000C` setzt die **globale** Tabelle
(Aufruf `1060:0326` mit `3336:0130`), `1E40:0031` die **Raumtabelle** (aus den
Raummodulen). `1E40:005A` verkettet beim Registrieren Einträge mit gleichem Objekt 1
(Feld `+6`): Es löscht alle Verkettungswörter `+0` (auch das des Endeintrags) und setzt
dann in jedem Eintrag `+0` = Offset des **nächsten späteren** Eintrags mit demselben
Objekt (0 = keiner). Rückgabe = **Offset + 1** des ersten Eintrags mit `obj1 = −1`
(0 = keiner), gespeichert in `CS:0008` (global) bzw. `CS:000A` (Raum); die Tabellenzeiger
liegen in `CS:0000`/`CS:0004`. (Korrektur 2026-10-24: vorher „Feld +0“ und „Index“;
geprüft mit `tests/re/test_m1e40_vs_original.py`.)

## Eintrag (14 Byte, Ende: `mask = 0`)
| Offset | Inhalt |
|---|---|
| 00 | Verkettung (zur Laufzeit gesetzt, Datei 0) |
| 02 | Verb (`DS:2D38`), 0 = jedes |
| 04 | Ereignismaske (UND mit Ereignisbits des Aufrufs) |
| 06 | Objekt 1 (aktuelles Objekt `DS:2D3C`, Gruppe `~DS:2D3E`, 0, −1 = Standard) |
| 08 | Objekt 2 (Zweitobjekt `DS:2D40` bzw. `~DS:2D42`; 0/−1 = beliebig) |
| 0A | far Handler; Rückgabewert 0xFFFF = erneut auswerten (`1E40:0132`) |

## Suche (`1E40:009C`, Parameter = Ereignisbits)
Reihenfolge: Raumtabelle mit Objekt 1 = aktuelles Objekt, dann Gruppe, dann 0;
anschließend globale Tabelle ebenso; zuletzt die Standard-Einträge (obj1 = −1) erst der
Raum-, dann der globalen Tabelle. Bedingungen im Einzelnen: `1E40:0141` (Verbvergleich
nur wenn Bit 0 der Ereignisbits nicht gesetzt; Objekt 2 nur bei Bits 0x30 und ohne 0x2000).
UNVERIFIED: genaue Semantik der Ereignisbits (1, 2, 4, 0x20 kommen in der globalen Tabelle
vor) und der Gruppen-/Objektnummern (negativ = Objektklasse, z. B. −6 = Raumzone?).

## Globale Tabelle (49 Einträge, Auszug)
Standard-Handler `obj1 = −1` (Ereignis 4): Verb 1 → `1FE3:0404`, 2 → `0518`, 3 → `04AE`,
4 → `068F`, 6 → `0733`, 7 → `05F6`, 12 → `07D2`; Ereignis 0x20 Verb 9 → `0718`;
Ereignis 1 → `083A`. Die Handler geben den passenden Zonentext aus
([room.md](../formats/room.md#mbx--klickzonen)) oder einen globalen Dialogbaum.
Kombinationen von Inventargegenständen (Verb 5, Objekte 6–14, 23, 25) → `1FE3:01BC…0233`.

## Globale Handler (`1FE3:000E…08C3`)
Port: `src/engine/m1fe3.cpp`. Test: `tests/re/test_glob_actions_vs_original.py`.
`o` = Objekt 1 (`DS:2D3C`), `g` = seine Gruppe (`DS:2D3E`), `Z` = Zone von Objekt 1
(`DS:2D5E`, far). „Zonentext +n“: Ist `Z ≠ 0` und der far-Zeiger `Z+n ≠ 0`, dann
`dlg_player_text(Z+n)`, sonst die Ersatzwirkung. `rnd(a,b)` = `rnd_range(a, b)` mit den
Argumenten in Aufrufreihenfolge. Das gilt auch, wenn a > b (Original so). Rückgabe 10, wenn
nichts anderes steht.

| Adresse | Wirkung |
|---|---|
| `000E` `exit_pass_cb(arg)` | Rückruf `DS:2D66` von `07D2`. Bei arg ≠ 0 → 1. Sonst `panel_lock`, Verb 12. Ist `2D4A < 7D0h` und `walk_start(Spieler, o+7D0h, −1) > 0`: `2D4A = o+7D0h`, `2D46 &= FE0Fh`, bei `64h ≤ o ≤ 6Dh` `2D6C = 3`, `2D46 \|= 100h`, sonst `2D46 \|= 80h`; Rückgabe 0. Sonst den Ausgang o im aktuellen Raum suchen (`3181:(200E·44h+i+9)`, i < 10h) → Zielraum `3181:(…+i+19h)`. Liegt der Zielraum in 1…5Bh: Raumwort `+7` = 0 → `panel_unlock`. Sonst Gegenstand 2Dh gegen 2Ch tauschen (falls vorhanden), `200A = o` (Eingang), `200C = Zielraum`. Rückgabe 1. |
| `0112` | hat 1Ch: Baum −0Ah, `2BAC = 1` (falls 0), 10; sonst 0 |
| `013E`/`0180`/`01AC` | Baum −9 / −7 / −3 |
| `014E` | Baum −8, 19h abgeben, 17h → 18h |
| `0172` | Verb 10, Rückgabe 5 |
| `0190` | Baum −0Eh, 22h → 19h |
| `01BC` | `rnd(−22h, −21h)` |
| `01D7`/`01F3` | Baum −4, 6 → 7 / Baum −5, 0Bh → 0Ch |
| `020F`/`0233` | 0Ch abgeben, 6 → 8 / 0Bh abgeben, 7 → 8; dann Baum −6 |
| `0257` | offen (`layer_is_open(o)`): Baum −4Dh. Sonst Sprite o Sequenz 1, `1F3A = o`. Erstes Mal (`2B9B = 0`): Baum −1, `2B9B++`, 10; sonst `2D6C = 2`, Rückgabe 0Ch. |
| `02B1(arg)` | `2BA2 = 1` → wie `0257`. Sonst Geräusch 8, Baum −2, Rückruf `2D66` = 0, 10. |
| `02E6` | Verb = offen ? 12 : 6, Rückgabe 5 |
| `030A`/`0326` | Verb 12, Rückgabe 1. `0318`: Verb 12, Rückgabe 5 |
| `0334` | Zonentext +2Ah, sonst `rnd(−36h, −35h)` |
| `037D` | Zonentext +1Ah, sonst Baum −28h |
| `03BB` | Zonentext +1Eh, sonst `rnd(−1Ch, −1Bh)` |
| `0404` ansehen | Zonentext +22h. Sonst bei 0 < o < 30h (Gegenstand): Baum `~(o+3FFFh)`. Sonst g = 1: offen ? −45h : −46h. g = 2: offen ? −47h : −48h. g = 7: −49h. Sonst `rnd(−44h, −42h)`. |
| `04AE` | 0 < o < 30h und besitzt: `rnd(−3Dh, −3Ch)`. g = 5: −0Dh. g = 1/2 und zu: `rnd(−3Fh, −3Eh)`. Sonst `rnd(−41h, −40h)`. |
| `0518` nehmen | Zonentext +2Ah. Sonst Gegenstand (0 < o < 30h): besitzt → −31h. Sonst Sprite o suchen (fehlt → 10): `walk_to_node(3)`, Geräusch 0Ah, `inv_add(o)`, Sprite-Byte +2 Bit 0 löschen, `sprite_mark_dirty`, Zonenwort +4 Bit 0 löschen, `cursor_refresh_shape`, Rückgabe 1. Kein Gegenstand: g = 1/2 → `rnd(−2Dh, −2Bh)`, sonst `rnd(−33h, −32h)`. |
| `05F6` | Zonentext +26h, sonst `rnd(−20h, −1Eh)` |
| `063F` | Zonentext +26h, sonst offen ? −4Bh : −4Ah |
| `068F` | Zonentext +1Eh. Sonst o < 30h (vorzeichenlos) und Byte `3336:(o+D0h)` = t ≠ 0 → Baum `~t`, sonst `rnd(−20h, −1Eh)`. |
| `06FD`/`0718` | `rnd(−25h, −23h)` |
| `0733` | Zonentext +1Ah. Sonst o < 30h und t = Byte `3336:(o+100h)` ≠ 0: t = 1 `rnd(−2Ah, −29h)`, 2 `rnd(−2Dh, −2Bh)`, 3 `rnd(−30h, −2Eh)`, sonst Baum `~t`. Sonst `rnd(−2Ah, −2Bh)`. |
| `07D2` durchgehen | Rückruf `2D66 = 1FE3:000E`. Wenn (`1F3A ≠ o` oder `1796 = o`) und offen: bei `walk_start(Spieler, o+7D0h, −1) ≠ 0` folgen `panel_lock` und `2D4A = o+7D0h`. Rückgabe 9. Sonst Verb 6, Rückgabe −1. |
| `083A` gehen | Verb 1, Rückgabe 1 |
| `0848` `exit_walk_cancel(arg)` | arg = 0: `2D48 = 2D38 = 12`, Modus 4, `2D46 \|= 1`, `2D4A = o`, `walk_start(Spieler, o, −1)`, Rückruf 0. Rückgabe 0. |
| `088A` `exit_walk_start(obj)` | Rückruf `0848`, `2D46 = (2D46 & FE0Fh) \| 12h`, `o = obj`, `g = 1`; bei Modus < 7: `2D46 \|= 1`, Modus 7. |

Ab `1FE3:08C4` folgen Raum-Handler (Zwischensequenzen); sie gehören nicht zu diesem Abschnitt.
