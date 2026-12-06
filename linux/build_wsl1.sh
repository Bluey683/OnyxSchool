#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

if ! grep -qi microsoft /proc/version 2>/dev/null && ! grep -qi microsoft "$(uname -r)"; then
  echo "Aviso: este script foi preparado para WSL1, mas o kernel não parece ser WSL."
fi
if grep -qi 'microsoft-standard-WSL2\|WSL2' /proc/version 2>/dev/null || grep -qi 'microsoft-standard-WSL2\|WSL2' <(uname -r) 2>/dev/null; then
  echo "Aviso: você está no WSL2. O modo WSL1 ainda pode compilar, mas o caminho gráfico WSLg é diferente."
fi

cmake -S . -B build-wsl1 \
  -DCMAKE_BUILD_TYPE=Release \
  -DONYX_WSL1_COMPAT=ON
cmake --build build-wsl1 -j2
printf '\nBuild WSL1 concluído. Para executar com um servidor X11: ./run_wsl1.sh\n'
