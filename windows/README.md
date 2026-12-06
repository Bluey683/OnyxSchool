# Windows build targets

- `desktop-mingw/`: normal Win32 desktop `.exe` built with MinGW-w64/MSYS2.
- `msvc-desktop/`: normal Win32 desktop `.exe` built with MSVC v145 / Visual Studio 2026 and vcpkg.
- `uwp-vs2026/`: separate UWP / AppX D3D11 bring-up target built with MSVC + Windows SDK.

MinGW is not the UWP toolchain. The MSVC desktop target and UWP target share the Visual Studio compiler but are separate projects and package types. The desktop target compiles the full current SDL2/OpenGL desktop source; the UWP project remains a D3D11 renderer bring-up and not yet the full game port.
