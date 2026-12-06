# Onyx School — Linux / Debian / ChromeOS Linux

Esta pasta contém o protótipo de jogo completo para desktop baseado em SDL2 + OpenGL 2.1. Ele inclui o campus escolar, colisões, portas, alunos arredondados, tutorial opcional, relógio do dia, pontos de exploração, configurações e cliente UDP de multiplayer.

## Linux normal (Debian 13 / Ubuntu)

```bash
sudo apt update
sudo apt install build-essential cmake pkg-config libsdl2-dev libsdl2-ttf-dev libgl-dev fonts-dejavu-core
# opcionais:
sudo apt install libvulkan-dev libassimp-dev libpng-dev
./build_debian.sh
```

## Compatibilidade com WSL1

O projeto agora possui `build_wsl1.sh` e `run_wsl1.sh`.

**Limitação importante:** WSL1 não inclui WSLg nem o caminho de vGPU/GUI integrado do WSL2. A Microsoft documenta a GUI integrada como suportada no WSL2, não no WSL1. Para abrir a janela no WSL1, é necessário instalar e iniciar um servidor X11 no Windows (por exemplo VcXsrv ou Xming), permitir que a distribuição WSL se conecte e definir `DISPLAY`. O modo WSL1 desativa a detecção opcional de Vulkan e solicita OpenGL por software (llvmpipe), então o desempenho 3D pode ser baixo.

No Debian dentro do WSL1:

```bash
sudo apt update
sudo apt install build-essential cmake pkg-config libsdl2-dev libsdl2-ttf-dev libgl-dev libgl1-mesa-dri libglx-mesa0 x11-utils fonts-dejavu-core
./build_wsl1.sh
```

Com o servidor X11 do Windows iniciado:

```bash
export DISPLAY=127.0.0.1:0
./run_wsl1.sh
```

Se o servidor X11 estiver escutando em outro endereço/display, ajuste `DISPLAY` antes de executar. Configure o firewall do Windows para permitir a conexão somente na rede confiável; não exponha o servidor X11 à rede pública.

## O que significa suporte WSL1 aqui

- O código Linux compila dentro da distribuição WSL1, usando GCC/CMake e os pacotes Linux.
- A janela SDL2 usa o protocolo X11 e depende de um X server instalado no Windows.
- OpenGL é solicitado por software (llvmpipe) para melhorar a compatibilidade; não há promessa de aceleração de GPU no WSL1.
- O projeto não usa WSLg, que é recurso do WSL2.

## Executar a versão Windows com Wine

Também é possível iniciar o executável Win32/MinGW no Linux usando Wine. Isso não converte o jogo para Linux: ele continua sendo o binário Windows.

No Debian/Ubuntu:

```bash
sudo dpkg --add-architecture i386
sudo apt update
sudo apt install wine wine64
```

Baixe o artefato `OnyxSchool-Windows-x64` da execução do GitHub Actions e extraia o `.exe` junto com as DLLs do pacote. Execute:

```bash
bash linux/run_windows_wine.sh /caminho/para/OnyxSchool.exe
```

O primeiro início cria o prefixo Wine em `~/.local/share/onyxschool-wine`. Para usar outro prefixo, defina `WINEPREFIX=/caminho/do/prefixo`. A versão Windows precisa das DLLs de runtime SDL2 ao lado do executável ou no caminho do Wine; o suporte gráfico OpenGL depende do driver e da configuração Wine do sistema.


## Limitações gráficas

Esta versão ainda usa SDL2 + OpenGL 2.1 fixo no Linux. A opção Vulkan é apenas detecção/diagnóstico no protótipo desktop; não é um renderizador Vulkan ativo. O renderizador 3D do Nintendo Switch é uma implementação separada EGL + OpenGL ES 2.0. O alvo UWP usa D3D11 separado.
