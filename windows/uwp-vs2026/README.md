# Onyx School — UWP / Visual Studio 2026 target (D3D11 bring-up)

This is a **separate UWP Direct3D 11 bring-up target**, not yet the full Linux/SDL game port. It opens a UWP CoreApplication window, creates a D3D11 device and CoreWindow swap chain, and draws a small classroom/corridor prototype. WASD moves the camera. It is intended to establish the UWP/D3D11 platform layer before migrating the actual Onyx School gameplay systems.

## Toolchain

Use **Visual Studio 2026 on Windows**. In Visual Studio Installer, select the Windows application development workload and the C++ Universal Windows Platform tools, plus Windows 11 SDK 10.0.26100.0 (or newer installed SDK). The project pins MSBuild platform toolset `v145`, the Visual Studio 2026 toolset.

MinGW-w64 is **not** used for UWP. MinGW-w64 is used by the separate normal Win32 desktop target. SDL's current upstream SDL3 documentation says WinRT/UWP is no longer supported; SDL2 has a legacy WinRT path, but that path is MSVC-only and the existing game source's desktop OpenGL 2.1 renderer is not a valid UWP renderer. This target therefore uses native D3D11 for its UWP renderer bootstrap.

## Build

1. Open `OnyxSchoolUWP.sln` in Visual Studio 2026.
2. Select `Release | x64`.
3. Restore/build the project. Or open the VS 2026 Developer Command Prompt and run:

   ```cmd
   cd windows\uwp-vs2026
   build_uwp_vs2026.cmd
   ```

4. Use Visual Studio's deployment/debugging controls to deploy to a Windows 10/11 x64 device. To distribute an installable package, create/select a signing certificate in the Visual Studio packaging workflow; this archive does not contain a private signing certificate.

## Current limitations

- This project currently renders a D3D11 classroom/corridor proof-of-concept; it does **not** yet compile the Linux `src/main.cpp` gameplay source.
- It does not yet include the existing tutorial, save files, mission clock, student model assets, collision system, controller mappings, LAN multiplayer or settings UI.
- The Linux source uses fixed-function desktop OpenGL 2.1 (`glBegin`, matrix stack and immediate-mode calls), POSIX sockets and `/proc` memory reporting. UWP requires a D3D11 renderer and UWP-compatible storage/network/platform services. Those systems must be ported deliberately before feature parity can be claimed.
- The D3D11 scene and project are source scaffolding; this environment has no Windows SDK/MSBuild, so the `.appx` package has not been built or runtime-tested here.
