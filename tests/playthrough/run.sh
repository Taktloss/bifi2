#!/bin/sh
# Durchspieltest: spielt das Spiel mit aufgezeichneten Eingaben vom neuen Spiel bis zum Abspann
# (tests/playthrough/durchspiel.txt, inkl. zweimal Speichern/Laden) und vergleicht die
# Spur (Raum, Inventar, virtuelle Zeit an jedem wait) mit durchspiel.expect.
# Aufruf: tests/playthrough/run.sh [--update] [BIFI2]   (Standard: build-release/bifi2)
# Daten: BIFI_DATA=ordner (mit BIFI.PAK oder installiertem Spiel); ohne BIFI_DATA wird das lokale
# Originalverzeichnis im Projekt genommen, sonst wird der Test übersprungen.
cd "$(dirname "$0")/../.." || exit 1
update=0
[ "$1" = "--update" ] && { update=1; shift; }
bin=${1:-build-release/bifi2}
data=${BIFI_DATA:-$PWD/Bi-Fi 2 - Action in Hollywood}
if [ ! -d "$data" ]; then
    echo "Originaldaten fehlen: Durchspieltest übersprungen"
    exit 0
fi
dir=$(mktemp -d "${TMPDIR:-/tmp}/bifi_durchspiel.XXXXXX") || exit 1
trap 'rm -rf "$dir"' EXIT
python3 tests/playthrough/gen.py tests/playthrough/durchspiel.txt "$dir/input.txt" || exit 1
# Eigenes, leeres Benutzerverzeichnis (Konfiguration, Spielstand); ohne Fenster bis das Spiel
# selbst endet (--frame end), höchstens 30 min Rechenzeit.
XDG_DATA_HOME="$dir/user" SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout 1800 \
    "$bin" --data "$data" --input "$dir/input.txt" --shot "$dir/end.bmp" --frame end \
    > "$dir/out.txt" 2>&1
rc=$?
# Spur ohne Spieltexte: nur wait/peek-Zeilen (Zahlen), Skriptfehler und das Programmende.
grep -E '^(wait|peek|Eingabeskript|bifi2: Ende)' "$dir/out.txt" > "$dir/trace.txt"
if [ $update = 1 ]; then
    cp "$dir/trace.txt" tests/playthrough/durchspiel.expect
    echo "durchspiel.expect aktualisiert ($(wc -l < "$dir/trace.txt") Zeilen, rc=$rc)"
    exit 0
fi
if [ $rc -ne 0 ]; then
    echo "Durchspieltest: bifi2 endete mit $rc"
    tail -5 "$dir/out.txt"
    exit 1
fi
if [ ! -s "$dir/user/bifi2/bifi2/SAVEGAME.SAV" ]; then
    echo "Durchspieltest: kein Spielstand geschrieben"
    exit 1
fi
if ! diff -u tests/playthrough/durchspiel.expect "$dir/trace.txt" > "$dir/diff.txt"; then
    echo "Durchspieltest: Abweichung von durchspiel.expect"
    head -40 "$dir/diff.txt"
    exit 1
fi
echo "Durchspieltest: $(grep -c '^wait' "$dir/trace.txt") Haltepunkte, Abspann erreicht, keine Abweichung"
