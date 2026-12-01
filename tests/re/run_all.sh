#!/bin/sh
# Alle Differenztests gegen das emulierte Original ausführen (benötigt re/private/ und build/).
# Tests mit Schalter --xp00 (gemeinsame Module) laufen zusätzlich gegen XP00, der DMA-Test
# zusätzlich mit den portierten Modulen außer 3 (--module N).
# Aufruf: tests/re/run_all.sh
cd "$(dirname "$0")/../.." || exit 1
rc=0
for t in tests/re/test_*_vs_original.py; do
    printf '%-40s ' "$(basename "$t")"
    out=$(python3 "$t" 2>&1) || rc=1
    echo "$out" | tail -1
done
for t in $(grep -l '"--xp00"' tests/re/test_*_vs_original.py); do
    printf '%-40s ' "$(basename "$t") --xp00"
    out=$(python3 "$t" --xp00 2>&1) || rc=1
    echo "$out" | tail -1
done
for m in 1 2 4; do
    printf '%-40s ' "test_dma_vs_original.py --module $m"
    out=$(python3 tests/re/test_dma_vs_original.py --module $m 2>&1) || rc=1
    echo "$out" | tail -1
done
exit $rc
