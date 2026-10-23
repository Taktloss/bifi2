#!/bin/sh
# Alle Codesegmente eines Programms mit segdis.py disassemblieren.
# Aufruf: tools/re/segdis_all.sh xp01   (Ausgabe re/private/asm/xp01/SSSS.sd.asm)
p=$1
here=$(cd "$(dirname "$0")/../.." && pwd)
mkdir -p "$here/re/private/asm/$p"
grep -E '^CODE' "$here/re/symbols/$p.segments.txt" | awk '{print $2}' | cut -d: -f1 | while read s; do
  S=$(echo "$s" | tr a-f A-F)
  python3 "$here/tools/re/segdis.py" "$here/re/private/unpacked/$p.unp.exe" "$S" \
    --segments "$here/re/symbols/$p.segments.txt" --ghidra "$here/re/private/${p}_funcs2.txt" \
    --names "$here/re/symbols/$p.names.txt" --name-entries --auto --sweep > "$here/re/private/asm/$p/$S.sd.asm"
done
