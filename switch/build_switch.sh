#!/usr/bin/env bash
set -euo pipefail

export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
if [[ -f "$DEVKITPRO/switchvars.sh" ]]; then
  # Set DEVKITPRO before sourcing switchvars.sh; the script uses it to locate devkita64.sh.
  # shellcheck disable=SC1090
  source "$DEVKITPRO/switchvars.sh"
fi
if [[ -z "${DEVKITPRO:-}" ]]; then
  echo "Erro: DEVKITPRO não está definido. Instale devkitPro e execute: source /opt/devkitpro/switchvars.sh" >&2
  exit 2
fi
if ! command -v aarch64-none-elf-g++ >/dev/null 2>&1; then
  echo "Erro: a toolchain devkitA64 não foi encontrada no PATH." >&2
  exit 2
fi
if [[ ! -f "$DEVKITPRO/portlibs/switch/lib/libEGL.a" && ! -f "$DEVKITPRO/portlibs/switch/lib/libEGL.so" ]]; then
  echo "Erro: EGL do switch-mesa não foi encontrado. Instale: sudo dkp-pacman -S switch-dev switch-mesa" >&2
  exit 2
fi
cd "$(dirname "$0")"
make clean
make -j"$(nproc)"
printf '\nBuild concluído. Arquivo: %s/OnyxSchool.nro\n' "$PWD"
