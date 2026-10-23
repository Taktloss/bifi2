#!/bin/sh
# Run a headless Ghidra script (from tools/ghidra) on an already imported program.
# usage: re/ghidra.sh <project> <program> <Script.java> [script args...]
# Projects live in re/private/ghidra (not versioned).
GH="${GHIDRA_HOME:-$HOME/.local/opt/ghidra_12.2_PUBLIC}"
here="$(cd "$(dirname "$0")" && pwd)"
proj="$1"; prog="$2"; script="$3"; shift 3
exec "$GH/support/analyzeHeadless" "$here/private/ghidra" "$proj" \
  -process "$prog" -noanalysis -readOnly \
  -scriptPath "$here/../tools/ghidra" -postScript "$script" "$@"
