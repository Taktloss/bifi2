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
