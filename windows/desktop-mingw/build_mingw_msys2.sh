#!/usr/bin/env bash
set -euo pipefail

if [[ "${MSYSTEM:-}" != "MINGW64" && "${MSYSTEM:-}" != "UCRT64" ]]; then
  echo "Abra o terminal MSYS2 MINGW64 (ou UCRT64) antes de executar este script." >&2
  exit 2
fi

command -v cmake >/dev/null || { echo "CMake ausente. Instale mingw-w64-x86_64-cmake." >&2; exit 2; }
command -v ninja >/dev/null || { echo "Ninja ausente. Instale mingw-w64-x86_64-ninja." >&2; exit 2; }
command -v pkg-config >/dev/null || { echo "pkg-config ausente. Instale mingw-w64-x86_64-pkgconf." >&2; exit 2; }

ROOT="$(cd "$(dirname "$0")" && pwd)"
cmake -S "$ROOT" -B "$ROOT/build" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=gcc \
  -DCMAKE_CXX_COMPILER=g++
cmake --build "$ROOT/build" --parallel
printf '\nBuild concluído: %s\n' "$ROOT/build/OnyxSchool.exe"
