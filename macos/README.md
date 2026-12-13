# OnyxSchool for macOS

The macOS desktop build reuses the SDL2 desktop source in `linux/`. CMake links SDL2, SDL2_ttf and Apple's OpenGL framework. OpenGL is deprecated on macOS but remains the compatibility renderer for this build.

## Local build

Install Xcode Command Line Tools and Homebrew, then:

```sh
brew install cmake pkg-config sdl2 sdl2_ttf
cmake -S linux -B build/macos -DCMAKE_BUILD_TYPE=Release
cmake --build build/macos --parallel
./build/macos/OnyxSchool
```

The CI workflow builds and uploads the macOS executable. This is not yet a signed/notarized .app bundle.
