# Spiellogik (Phase 4) – Stand und Gliederung

Dieses Dokument bündelt, was für einen **bitgenauen** Nachbau der Spiellogik nötig ist.
Details stehen in den verlinkten Modul- und Formatbeschreibungen; hier stehen Ablauf,
Zeitbasis, Zufall und die Verbindung der Teile. Alles ohne Beleg ist UNVERIFIED.

## 1. Programmablauf
1. `XP00.EXE`: Intro, Hauptmenü (Neu/Fortsetzen/Beenden), Jukebox (`/JUKEBOX`). Startet
   danach `XP01.EXE` (Übergabe UNVERIFIED).
2. `XP01.EXE`, `xp01_main` (`1060:000A`): Ressourcen laden (`1060:02CF`), Debug-Schalter
   ([modules/debugflags.md](modules/debugflags.md)), `savegame_load_all` (`1EE6:0079`),
   dann Hauptschleife über die Raumtabelle ([STRUCTURES.md](STRUCTURES.md)):
   solange `DS:200C ≥ 0`, den Raumhandler des Eintrags `DS:200C` aufrufen. Der Raumhandler
   läuft, bis ein Raumwechsel angefordert ist (`DS:200A ≠ 0`).
3. Ende: `cfg_write` (`1EE6:0371`); mit `#MemStat` zusätzlich `XP01STAT.DMP`.

## 2. Raum
Aufbau eines Raumhandlers: siehe [STRUCTURES.md](STRUCTURES.md#raum-modultabelle-31810007-far-datensegment).
Je Bild: `input_get_event` → `input_process` (`19B6:0FB3`) → `game_frame` (`19B6:01E9`):
`world_update(dt)` (`19B6:1588`), Raumbild/Leiste zeichnen, ausgeben
([modules/frameloop.md](modules/frameloop.md)).

Raumdaten: [formats/room.md](formats/room.md) (RDO Bild, ANI Animationen, NOD Wege,
MBX Klickzonen, DLG Dialoge, OMP Labyrinth). Übersicht aller Räume und ihrer Module:
[modules/rooms.md](modules/rooms.md).

## 3. Befehle (Verb + Objekt)
- Zustand `DS:2D38…2D6E` (Verb `2D38`, Modus `2D3A`, Objekt `2D3C`/Gruppe `2D3E`,
  Zweitobjekt `2D40`/`2D42`, aktuelle Zone `2D5E`, Flags `2D46`); Rücksetzen
  `verb_state_reset` (`19B6:0042`).
- Auswertung über Aktionstabellen ([modules/actions.md](modules/actions.md)): erst Raum-,
  dann globale Tabelle, dann Standard-Handler. Standard-Handler sprechen den
  verbabhängigen Zonentext ([formats/room.md](formats/room.md#mbx--klickzonen)).
- Tastenkürzel und Cheat-Tasten: [modules/debugflags.md](modules/debugflags.md).
- Offen: Zustandsautomat `DS:2D3A` (Werte 0–8, Sprungtabellen `19B6:13C4`, `0A25`) im
  Einzelnen; Bedeutung der Ereignisbits.

## 4. Dialoge
Format und Abspielen: [formats/resources.md](formats/resources.md#dialogbäume-dialogdat-01-raumteil-dlg).
API (`dlg_say`, `dlg_player_text`, …): Namen in `re/symbols/xp01.names.txt` (180C).
Anzeigedauer hängt von den Optionen `DS:175C…1762` ab (aus SAVEGAME.CFG).
Eingabe während eines Dialogs: `dlg_input` (`180C:0F22`). Ein Klick setzt die Restzeit der
laufenden Zeile in Slot 0 (`DS:1E18`) auf höchstens 0x28 (nicht bei Slot-Flags 0x8003);
Taste 0x403 beendet Slot 0, wenn `DS:1F38` Bit 1 gesetzt ist. Im Auswahlmenü wählt die
Mauszone 0x200 bzw. Tasten (Tabelle `180C:10C9`) die markierte Option (`DS:058C`, mit
Umlauf); Bestätigen → `DS:1EC8` → `dlg_choose`.
Ereignisse an die Raummodule: [modules/dialog_events.md](modules/dialog_events.md).

## 5. Zeitbasis
- PIT-Basis 500,08 Hz, Zähler `DS:1CE8…` ([modules/timer.md](modules/timer.md)).
- Bildschleife mit variablem `dt` in 1/120 s (`DS:1CEA`), kein VSync; gemessene Folge
  meist 0, etwa jedes 8. Bild 1 ([modules/frameloop.md](modules/frameloop.md)).
- Maus 50 Hz im Timer-Slot 0 ([modules/input.md](modules/input.md)).
- Konsequenz: Spielablauf hängt von der realen Bildrate ab. Für Tests muss der Port
  `dt`-Folgen und Eingaben aufzeichnen/einspielen können (Phase 7).

## 6. Zufall
Zwei Generatoren, getrennt nachzubilden:

| Generator | Zustand | Formel | Belege |
|---|---|---|---|
| Spiel-RNG | `303D:0002` (32 Bit im Codesegment, Anfangswert 0) | `s = s·0x0019660D + 0x36191149`; Ergebnis `lo + (s>>16) mod (hi−lo+1)`; bei `lo ≥ hi` (vorzeichenlos) `lo` ohne Zustandsänderung | `303D:0024` |
| Cursor-Animation | `DS:19BC` | `DX:AX = 0x3E5·s; AX += 0x3F1 + DX (+Übertrag)` | `2819:1198` |

Neusetzen des Spiel-RNG (`rnd_seed`, nur drei Stellen, alle in `1EE6`):
1. **Programmstart**, falls `SAVEGAME.CFG` gültig: Prüfsumme setzt den Zustand auf den
   in der CFG gespeicherten Seed (BIOS-Ticks beim letzten Schreiben der CFG).
2. **Laden** von `SAVEGAME.SAV`: Seed aus der Datei, danach zwei `rnd_range(1, 0xFFFE)`.
3. **Speichern**: Seed = aktuelle BIOS-Ticks, danach zwei `rnd_range(1, 0xFFFE)`.
Folge: Ohne CFG beginnt jede Sitzung mit Zustand 0, sonst mit dem CFG-Seed.
**Beobachtet** (DOSBox-X, XP01 direkt gestartet, keine CFG, Haltepunkt auf `303D:0024`,
`re/private/obs/rng4`): beim ersten Aufruf ist der Zustand `00000000`; erster Aufrufer ist
`1C5E:0650` (Optionsmenü beim Start, `rnd_range(0, 0x5000)`).

**Zeitabhängigkeit:** Dieser erste Aufrufer ist ein Überblendeffekt, der zufällige Pixel
kopiert, bis der 1/100-s-Zähler `DS:1CF6` den Wert 100 erreicht (`1C5E:064B…0697`). Die
Anzahl der RNG-Aufrufe hängt also von der CPU-Geschwindigkeit ab; der RNG-Zustand zu
Spielbeginn ist schon im Original nicht reproduzierbar. Für Tests: Zustand nach dem
Effekt protokollieren bzw. im Port festlegen (Option), Abweichung dokumentieren.
([formats/savegame.md](formats/savegame.md)).

Aufrufer von `rnd_range` in XP01: 79 Stellen (Liste lokal `re/private/rnd_callers.txt`,
Stand nach Neuerzeugung der Listings mit `--name-entries`, 2026-10-24):
Animationen (`13F7`, 2), Dialoge (`180C`, 2), Raumwechsel-Übergang (`19B6:018E`, 1–6),
Optionsmenü (`1C5E`, 1), Spielstand (`1EE6`, 4), Standard-Verbhandler (`1FE3`, 11,
zufällige Antwort-Dialoge), `303D` selbst (1, `rnd_between`) und Raummodule
(`20BC`–`27A9`, 57; davon `22C1` allein 10).
Reihenfolge der Aufrufe innerhalb eines Bildes = Reihenfolge im Original-Code; beim
Portieren jede Stelle mit `// orig:` kennzeichnen.

## 7. Spielvariablen
`DS:2B98…2BE5` (0x4E Byte, Bytes je Rätselzustand; erzeugte Zugriffstabelle mit Räumen,
Werten und Dialogzählern: [modules/gamevars.md](modules/gamevars.md)),
Raumzustände `DS:2018 + 32·Raum`, Inventar `DS:1662…`. Gespeichert wie in
[formats/savegame.md](formats/savegame.md). Bedeutung je Variable: beim Durchgehen der
Raummodule erfassen (offen).

## 8. Offene Punkte (Reihenfolge der Bearbeitung)
1. Zustandsautomat Verb/Objekt (`19B6`), Inventar/Leiste (`1751`) vollständig.
2. Laufen/Wegesystem (`15DC`, NOD) und OMP/Labyrinth (`2746`).
3. Raummodule einzeln: Variablen, Aktionen, Dialogereignisse.
4. XP00-Ablauf (Intro-Timing, Menü), Übergabe an XP01.
