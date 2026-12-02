#!/bin/sh
# Alles prüfen mit einem Befehl: Build (CMake-Preset), Unit-Tests, Differenztests gegen das
# emulierte Original (nur wenn die lokalen Originaldateien in re/private/ liegen), Durchspieltest
# (nur mit Originaldaten: BIFI_DATA oder lokales Originalverzeichnis).
# Aufruf: tests/check.sh [PRESET]          (Standard: debug; z. B. asan, clang, release)
# BIFI_DATA=ordner (mit BIFI.PAK) aktiviert die Datentests der Unit-Tests.
set -e
cd "$(dirname "$0")/.."
preset=${1:-debug}
cmake --preset "$preset"
cmake --build --preset "$preset"
ctest --preset "$preset"
if [ -d re/private/unpacked ]; then
    BIFI_PROBE="$PWD/build-$preset/bifi_probe" tests/re/run_all.sh
else
    echo "re/private/ fehlt: Differenztests übersprungen"
fi
tests/playthrough/run.sh "build-$preset/bifi2"
