#!/usr/bin/env bash
set -euo pipefail
if [[ "${MSYSTEM:-}" != "MINGW64" ]]; then
  echo "Execute no terminal MSYS2 MINGW64." >&2
  exit 2
fi
pacman -S --needed \
  mingw-w64-x86_64-toolchain \
  mingw-w64-x86_64-cmake \
  mingw-w64-x86_64-ninja \
  mingw-w64-x86_64-pkgconf \
  mingw-w64-x86_64-SDL2 \
  mingw-w64-x86_64-SDL2_ttf \
  mingw-w64-x86_64-vulkan-headers \
  mingw-w64-x86_64-vulkan-loader \
  mingw-w64-x86_64-libpng \
  mingw-w64-x86_64-assimp
