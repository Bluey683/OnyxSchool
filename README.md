# Onyx School — Linux, Nintendo Switch 3D, WSL1 and Windows

This archive contains separate platform builds. The platform-specific graphics APIs are not interchangeable; each target has its own build and rendering entry point.

## Targets

| Folder | Target | Renderer / toolchain |
|---|---|---|
| `linux/` | Debian/Linux + ChromeOS Linux | SDL2 + desktop OpenGL 2.1, GCC/CMake |
| `linux/` | WSL1 | Same Linux game; build helper plus external Windows X11 server and software OpenGL (llvmpipe) |
| `linux/` | macOS desktop | SDL2 + OpenGL (legacy compatibility profile), CMake, Homebrew dependencies |
| `switch/` | Nintendo Switch homebrew `.nro` | Native EGL + OpenGL ES 2.0 via `switch-mesa`, libnx/devkitA64 |
| `android/` | Android | Mobile port specification; APK/gameplay build is not enabled until the GLES renderer and Android lifecycle are ported |
| `ios/` | iOS / iPadOS | Mobile port specification; IPA/gameplay build is not enabled until the GLES renderer and UIKit lifecycle are ported |
| `windows/desktop-mingw/` | Windows desktop `.exe` | SDL2 + OpenGL, MinGW-w64/MSYS2 |
| `windows/msvc-desktop/` | Windows desktop `.exe` | SDL2 + OpenGL, MSVC v145 / Visual Studio 2026 / vcpkg |
| `windows/uwp-vs2026/` | Windows UWP `.appx` | Native Direct3D 11 bring-up, MSBuild / Windows SDK |

## Nintendo Switch 3D update

The Switch target is no longer the old SDL 2D polygon corridor. `switch/source/main.cpp` now sets up an EGL window surface using libnx's default `NWindow`, creates an OpenGL ES 2.0 context, uploads cube/sphere meshes to GPU vertex buffers, draws a perspective 3D corridor/classroom with a depth buffer, and renders rounded student fallback characters, desks, chairs, doors and 20 exploration markers. Input comes from libnx `PadState`. Install `switch-dev` and `switch-mesa` through devkitPro; see `switch/README.md`.

The GitHub Actions workflow now installs devkitPro (`switch-dev` + `switch-mesa`) and builds/uploads `switch/OnyxSchool.nro`. The Switch Makefile is included in `switch/Makefile`. This is a true 3D Switch prototype, but it is not yet a full feature-parity port of the complete Linux campus. Imported character assets/animations, LAN, four-player multiplayer and dynamic 20-room streaming remain later work. Actual `.nro` compilation and device testing require the user's devkitPro install and homebrew-compatible Switch.

## NVIDIA DLSS 3 + DLSS 4.5 Multi Frame Generation 6X (planned integration)

The requested target is DLSS Super Resolution, DLSS 3 Frame Generation, and DLSS 4.5 Multi Frame Generation up to 6X. 6X is a frame-generation multiplier, not a product called DLSS 6; it is intended for supported GeForce RTX 50-series hardware. The current desktop gameplay renderer is still OpenGL 2.1, so none of these DLSS features are active in the current build. The next major step is porting the full Windows desktop renderer to Direct3D 12 and integrating NVIDIA Streamline, including correct depth/motion-vector inputs, swap-chain handling, Reflex, and runtime capability checks. See [docs/DLSS.md](docs/DLSS.md) for the compatibility matrix and implementation requirements. GTX 1080 and other unsupported GPUs must retain the native-rendering fallback. Builds without the NVIDIA SDK must continue to work normally.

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

## macOS, Android and iOS

### macOS desktop

The macOS CI target builds the existing SDL2 desktop game from `linux/` using Homebrew SDL2/SDL2_ttf and CMake. It uses the macOS OpenGL compatibility path; Apple has deprecated OpenGL, so a future Metal renderer is recommended. This target is a desktop build, not an iOS build.

### Android and iOS / iPadOS

Platform targets are documented under `android/README.md` and `ios/README.md`. The complete gameplay port is **not yet buildable** on either mobile OS: the current desktop game uses desktop OpenGL and POSIX/Linux-specific APIs, while the Switch GLES2 renderer depends on libnx and cannot be compiled as a mobile app unchanged. The next required work is a shared OpenGL ES 2/3 renderer layer, touch UI, app lifecycle/resume handling, mobile-safe persistence/networking, and native packaging. CI must not publish placeholder APK/IPA files as if they contained the game.
