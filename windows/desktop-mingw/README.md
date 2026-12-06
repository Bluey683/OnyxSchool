# Onyx School — Windows Desktop (MinGW-w64)

This target builds the current SDL2/OpenGL 2.1 desktop game as a normal Windows `.exe`. It is **not UWP** and is not an AppX/MSIX package.

## Build environment

Use the MSYS2 **MINGW64** shell. Install MSYS2 from https://www.msys2.org/, update it, then run:

```bash
./install_msys2_packages.sh
./build_mingw_msys2.sh
```

Output: `build/OnyxSchool.exe`.

The Windows port changes the existing Linux UDP multiplayer socket calls to Winsock, uses the Windows process-memory API for the performance overlay, and checks the Windows font directory for SDL_ttf fonts. The game still uses its existing fixed-function OpenGL 2.1 renderer.

## Important

- This executable runs as a normal desktop Win32 app.
- MinGW-w64 is not a supported UWP compiler. It cannot turn this target into an AppX/MSIX UWP app.
- Start the executable from the MSYS2 MINGW64 shell first, so its SDL2 and other runtime DLL folders are available in `PATH`.
- Vulkan detection remains optional; the current gameplay renderer is still OpenGL 2.1, not a D3D11/D3D12 renderer.
