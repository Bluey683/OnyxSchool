#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

if [[ ! -x build-wsl1/OnyxSchool ]]; then
  echo "Executável não encontrado. Rode primeiro ./build_wsl1.sh" >&2
  exit 2
fi

# WSL1 does not provide WSLg. Run an X server on Windows (for example,
# VcXsrv/Xming) and allow this WSL distribution to connect to its display.
if [[ -z "${DISPLAY:-}" ]]; then
  export DISPLAY=127.0.0.1:0
  echo "DISPLAY não estava definido; tentando o servidor X11 do Windows em 127.0.0.1:0"
fi
export SDL_VIDEODRIVER=x11
export LIBGL_ALWAYS_SOFTWARE=1
export GALLIUM_DRIVER=llvmpipe

if ! command -v xdpyinfo >/dev/null 2>&1; then
  echo "Dica: instale x11-utils para testar a conexão X11: sudo apt install x11-utils"
else
  if ! xdpyinfo >/dev/null 2>&1; then
    echo "Não foi possível conectar ao DISPLAY=$DISPLAY. Verifique se VcXsrv/Xming está aberto e aceita conexões desta distribuição." >&2
    exit 3
  fi
fi

exec ./build-wsl1/OnyxSchool
