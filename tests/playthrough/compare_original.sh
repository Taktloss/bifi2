#!/bin/sh
# Spur eines Durchlaufs im Original (tools/dbx/replay.py, OUT/trace.txt) mit der Spur des Ports
# (durchspiel.expect) vergleichen – ohne Zeiten, die im Original echt laufen.
# Aufruf: tests/playthrough/compare_original.sh OUT/trace.txt
cd "$(dirname "$0")/../.." || exit 1
[ -f "$1" ] || { echo "Aufruf: $0 OUT/trace.txt"; exit 2; }
sed -n -E 's/^wait [0-9.]+ s: bei [0-9.]+ s //p' tests/playthrough/durchspiel.expect > "${TMPDIR:-/tmp}/bifi_port_trace.$$"
n=$(wc -l < "$1")
if head -n "$n" "${TMPDIR:-/tmp}/bifi_port_trace.$$" | diff -u - "$1"; then
    echo "Original und Port gleich ($n von $(wc -l < "${TMPDIR:-/tmp}/bifi_port_trace.$$") Haltepunkten)"
    rc=0
else
    rc=1
fi
rm -f "${TMPDIR:-/tmp}/bifi_port_trace.$$"
exit $rc
