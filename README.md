# Onyx School — Linux, Nintendo Switch 3D, WSL1 and Windows

This archive contains separate platform builds. The platform-specific graphics APIs are not interchangeable; each target has its own build and rendering entry point.

## Targets

| Folder | Target | Renderer / toolchain |
|---|---|---|
| `linux/` | Debian/Linux + ChromeOS Linux | SDL2 + desktop OpenGL 2.1, GCC/CMake |
| `linux/` | WSL1 | Same Linux game; build helper plus external Windows X11 server and software OpenGL (llvmpipe) |
| `switch/` | Nintendo Switch homebrew `.nro` | Native EGL + OpenGL ES 2.0 via `switch-mesa`, libnx/devkitA64 |
| `android/` | Android APK | Not yet buildable: Android project/SDL2 GLES port is not present |
| `ios/` | iOS app | Not yet buildable: Xcode project and iOS GLES port are not present |
| `windows/desktop-mingw/` | Windows desktop `.exe` | SDL2 + OpenGL, MinGW-w64/MSYS2 |
| `windows/msvc-desktop/` | Windows desktop `.exe` | SDL2 + OpenGL, MSVC v145 / Visual Studio 2026 / vcpkg |
| `windows/uwp-vs2026/` | Windows UWP `.appx` | Native Direct3D 11 bring-up, MSBuild / Windows SDK |

## Nintendo Switch 3D update

The Switch target is no longer the old SDL 2D polygon corridor. `switch/source/main.cpp` now sets up an EGL window surface using libnx's default `NWindow`, creates an OpenGL ES 2.0 context, uploads cube/sphere meshes to GPU vertex buffers, draws a perspective 3D corridor/classroom with a depth buffer, and renders rounded student fallback characters, desks, chairs, doors and 20 exploration markers. Input comes from libnx `PadState`. Install `switch-dev` and `switch-mesa` through devkitPro; see `switch/README.md`.

The GitHub Actions workflow now installs devkitPro (`switch-dev` + `switch-mesa`) and builds/uploads `switch/OnyxSchool.nro`. The Switch Makefile is included in `switch/Makefile`. This is a true 3D Switch prototype, but it is not yet a full feature-parity port of the complete Linux campus. Imported character assets/animations, LAN, four-player multiplayer and dynamic 20-room streaming remain later work. Actual `.nro` compilation and device testing require the user's devkitPro install and homebrew-compatible Switch.

## WSL1 support and limits

`linux/build_wsl1.sh` configures a WSL1 compatibility build and suppresses optional Vulkan detection. `linux/run_wsl1.sh` uses SDL2's X11 path with software OpenGL. **WSL1 does not support WSLg**, so it needs a separate Windows X server (such as VcXsrv/Xming); performance may be limited. Microsoft documents the integrated Linux GUI path as WSL2-only: https://learn.microsoft.com/en-us/windows/wsl/tutorials/gui-apps

## Windows / MSVC

- For standard desktop Windows builds, see `windows/msvc-desktop/README.md`. It uses CMake's `Visual Studio 18 2026` generator, MSVC v145 and vcpkg. CMake 4.2+ is needed for this generator.
- For UWP/AppX, see `windows/uwp-vs2026/README.md`. GitHub Actions now has separate Windows UWP and Xbox-targeted UWP package jobs. `Package.Xbox.appxmanifest` selects the `Windows.Xbox` device family for the Xbox package. These are distinct native D3D11 bring-up builds; neither has yet absorbed the full desktop gameplay source. Xbox deployment still requires a compatible Xbox Developer Mode console and package signing/trust setup.
- MinGW stays available in `windows/desktop-mingw/` for desktop `.exe` builds, not UWP.

## Validation status

- Switch C++ source passed a syntax-only check against local API stubs, but this does not replace a link using actual devkitA64/switch-mesa or a runtime test on Switch.
- WSL1 scripts and CMake settings were added; this container is not running WSL1 and has no external X server, so GUI runtime cannot be validated here.
- MSVC/vcpkg and UWP Windows/Xbox GitHub Actions jobs are configured. Their `.exe`/`.appx` artifacts are produced only if the hosted Windows runner has the required Visual Studio C++/UWP components and the builds pass; check the Actions run and uploaded artifacts.

## Android and iOS status

Android APK and iOS app builds are not enabled yet. The repository currently has no Android Gradle project, Android native activity/SDL2 packaging, iOS Xcode project, or mobile-specific renderer. The existing desktop source uses desktop OpenGL and platform-specific code, while the Switch implementation is a separate libnx/EGL program. Simply adding Android/iOS runners would not produce valid apps. These targets need a mobile port (OpenGL ES renderer, touch controls, lifecycle handling and platform packaging) before CI can build APK/IPA artifacts.
