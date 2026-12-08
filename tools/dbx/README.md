# Originalspiel fernsteuern (DOSBox-X)

Ziel: reproduzierbare Beobachtungen am Original – pixelgenaue Bilder (VGA-Speicher + DAC),
Speicher lesen/schreiben, Haltepunkte, Maus/Tastatur einspeisen. Läuft unsichtbar unter Xvfb.

## Aufbau
- `~/.local/opt/dosbox-x` – DOSBox-X mit `--enable-debug=heavy` und dem Patch
  `patches/dosbox-x-mcp-erweiterung.patch` (Build: `docs/SETUP.md`).
- DOSBox-X verbindet sich über die eingebaute Option `[dosbox] mcp_server=<port>` als
  TCP-Client mit `dbx.py`. Protokoll zeilenbasiert: `REQ <id> <CMD> [args]` →
  `BEGIN <id> OK|ERR`, Ausgabezeilen, `END <id>`.
- Original-Befehle: `PING`, `BREAK`, `EXEC <Debuggerbefehl>` (z. B. `BP seg:off`, `BPDEL *`,
  `RUN`, `MEMDUMPBIN …`).
- Ergänzt durch den Patch: `STATE` (RUNNING / STOPPED cs:ip), `REGS`, `TICKS`, `PSP`,
  `PEEK seg off len`, `POKE seg off hex`, `MOUSE dx dy` (relativ, in Mickeys), `BTN n 0|1`,
  `KEY name 0|1`, `VGADUMP pfad` (768 B DAC, 64000 B ab A000:0000, 256 KB rohes VRAM,
  Startadresse und Zeilenoffset des CRTC).
- DOSBox-X läuft an einem Pseudo-Terminal (`pty`), sonst verweigert es den Debugger
  („Debugger is not available unless you start DOSBox-X from a terminal“) und Haltepunkte
  werden ignoriert. Die curses-Ausgabe landet in `stdout.txt`.
- Patch-Detail: DOSBox-X liefert bei INT 33h/0Bh Mickeys nur bei „gefangener“ Maus; sobald
  per `MOUSE` eingespeist wurde, gilt die Maus als gefangen.

## Benutzung
Laufverzeichnis: Kopie des installierten Spiels in `re/private/run/c` (mit `PSMCFG4.DAT`
aus dem Original-Setup und einer `BIFI.BAT` wie vom Installer erzeugt).
```sh
tools/dbx/dbx.py serve --game re/private/run/c --out re/private/obs/X --run bifi.bat &
tools/dbx/dbx.py send re/private/obs/X "wait 14" "moveto 150 159" "click" "wait 6" "png bild"
tools/dbx/dbx.py send re/private/obs/X "peek 350A:0486 4" "exec BP 203D:0D79" "state" quit
```
`peek` nimmt Ghidra-Adressen (Basis 1000) und rechnet über das PSP auf das Laufzeitsegment
um; `exec` erwartet Laufzeitadressen. `moveto X Y [XP00|XP01]` regelt den Spielcursor über
dessen eigene Positionsvariablen (`CURSOR_VARS` in `dbx.py`).

**Haltepunkte:** Ein per `exec BP …` im laufenden Betrieb gesetzter Haltepunkt wird erst
aktiv, wenn der Debugger einmal betreten und wieder verlassen wurde:
```sh
tools/dbx/dbx.py send OUT "req BREAK" "exec BP 2861:0024" "exec RUN" … "state"
```
(`req` schickt eine rohe Anfrage, hier `BREAK`.) `state` meldet dann `STOPPED cs:ip`.
Um vor dem Programmstart anzuhalten, eine Batchdatei mit `pause` vor dem Programmaufruf
verwenden und erst nach dem Setzen `key space` senden.

Alle Ausgaben (Bilder, Logs) gehören nach `re/private/obs/` – nie ins Repo.

## Durchspieltest im Original (`replay.py`)
Spielt die Schrittliste des Durchspieltests (`tests/playthrough/durchspiel.txt`) im Original
ab – mit derselben Bedeutung der Schritte wie im Port (Zone anklicken über die Zonenliste
`DS:0496`, Inventar über `DS:1662…`, Dialogoption über `DS:058A/0594/0596`, `wait` mit derselben
Bedingung wie `runner.cpp`). Die Zeit läuft echt (≈ 110 min für den ganzen Lauf).
```sh
tools/dbx/replay.py --game re/private/run/c --out re/private/obs/replay [--png] [--limit N]
tests/playthrough/compare_original.sh re/private/obs/replay/trace.txt
```
Bildvergleich mit den Port-Bildern: `tools/dbx/compare_shots.py PORT_DIR OUT [--montage DIR]`.
`trace.txt` enthält je `w` Raum und Inventar bzw. die Optionsnummern eines Dialogmenüs (ohne
Zeiten); `compare_original.sh` vergleicht das mit `durchspiel.expect`.
Hinweis: XP01 bekommt dasselbe PSP wie XP00, weil DOS es nach dem Ende von XP00 wieder vergibt.

## Bildweise Aufzeichnung (`framelog.py`, Logpoints)
Der Patch ergänzt `LOGPOINT` (Prüfung je Befehl in `DEBUG_HeavyIsBreakpoint`, nur Core
`normal` mit `--enable-debug=heavy`):
- `LOGPOINT FILE pfad` – Ausgabedatei (binär), Zähler auf 0.
- `LOGPOINT ADD seg off kennung [seg:off:len | SS:len …]` – an der linearen Adresse seg:off
  einen Datensatz schreiben: u32 Kennung, u64 laufende Nummer, 14 × u16 Register (CS IP AX BX
  CX DX SI DI BP SP DS ES SS FL), dann die Bereiche (`SS:len` = ab SS:SP). Kennung 0 schreibt
  nichts, sondern schaltet scharf: gibt es sie, schreiben die übrigen erst nach ihr (sonst
  feuern sie schon im DOS-Code, der vorher an derselben Adresse liegt).
- `LOGPOINT SNAP kennung n pfad` – beim n-ten Treffer (ab 0) 1 MB Speicher in die Datei, danach
  die DAC-Palette (256 × RGB, 6 Bit, 768 Byte; seit 2026-12-08).
- `LOGPOINT COUNT` – Zahl der Datensätze; `LOGPOINT CLEAR` – alles aus, Datei zu.

`framelog.py` zeichnet damit den Zustand des Originals je `game_frame` auf; der Port spielt die
Datei nach (`BIFI_FRAMELOG`), siehe `docs/TESTING.md` Abschnitt 5.
