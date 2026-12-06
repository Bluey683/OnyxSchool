#!/usr/bin/env bash
set -euo pipefail

if [[ $# -lt 1 ]]; then
  echo "Usage: bash linux/run_windows_wine.sh /path/to/OnyxSchool.exe [arguments...]" >&2
  exit 2
fi

EXE="$1"
shift
if [[ ! -f "$EXE" ]]; then
  echo "Windows executable not found: $EXE" >&2
  exit 2
fi

WINE_BIN="${WINE_BIN:-wine}"
if ! command -v "$WINE_BIN" >/dev/null 2>&1; then
  echo "Wine is not installed. Debian/Ubuntu: sudo apt install wine wine64" >&2
  exit 127
fi

export WINEPREFIX="${WINEPREFIX:-$HOME/.local/share/onyxschool-wine}"
mkdir -p "$WINEPREFIX"
export WINEDEBUG="${WINEDEBUG:--all}"

echo "OnyxSchool Wine launcher"
echo "Executable: $(realpath "$EXE")"
echo "Wine prefix: $WINEPREFIX"
exec "$WINE_BIN" "$(realpath "$EXE")" "$@"
