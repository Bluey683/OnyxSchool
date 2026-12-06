# Onyx School — Windows Desktop / MSVC / Visual Studio 2026

This is the native Windows desktop build of the full SDL2/OpenGL game source, using MSVC rather than MinGW. It is a Win32 desktop `.exe`, not UWP. The existing UWP/D3D11 project remains separate in `../uwp-vs2026`.

## Requirements

- Visual Studio 2026 (Visual Studio 18) with **Desktop development with C++**.
- MSVC v145 and a Windows 10/11 SDK.
- CMake 4.2 or newer (required for the `Visual Studio 18 2026` generator).
- vcpkg installed and bootstrapped. Set `VCPKG_ROOT` to its directory.

CMake uses the Visual Studio 18 2026 generator, defaults to the v145 toolset and supports `-A x64`. See the official CMake generator documentation: https://cmake.org/cmake/help/latest/generator/Visual%20Studio%2018%202026.html

## Build

Open a normal Command Prompt or the VS 2026 Developer Command Prompt and run:

```cmd
set VCPKG_ROOT=C:\dev\vcpkg
build_msvc_vs2026.cmd
```

The vcpkg manifest automatically installs SDL2, SDL2_ttf, Assimp and libpng for the `x64-windows` triplet. Vulkan is detected if a suitable SDK/package is installed; the game still runs with OpenGL if Vulkan is absent.

Output:

```text
build-vs2026\Release\OnyxSchool.exe
```

Run the executable from the build output directory or ensure the vcpkg SDL2 runtime DLLs are next to it / on `PATH`.

## Scope and limitations

- This compiles the shared Windows desktop gameplay source with MSVC: SDL2, OpenGL 2.1, Winsock LAN client and Windows process-memory reporting.
- It is **not** the UWP build. UWP remains in `../uwp-vs2026` and uses MSVC + Windows SDK + Direct3D 11.
- The existing gameplay renderer is still the legacy desktop OpenGL 2.1 path. This does not imply a D3D11/D3D12 renderer for the desktop build.
- No Windows `.exe` was built in this Linux environment; build and runtime validation must be performed on Windows with the listed tools.
