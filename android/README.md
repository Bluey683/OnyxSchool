# OnyxSchool for Android

## Status

Android is a planned native target; this folder currently contains the porting specification, not a playable APK. The desktop source in `linux/src/main.cpp` is not Android-compatible as-is, and the Nintendo Switch GLES renderer depends on libnx APIs.

## Required implementation

- Android Gradle application and Android NativeActivity/SDL2 integration.
- Port the shared scene/gameplay code to a renderer using OpenGL ES 2.0+ (prefer GLES 3 where available).
- Replace desktop-only OpenGL calls and POSIX socket/file assumptions with SDL/platform abstractions.
- Touch controls: virtual movement/look sticks, interact, jump, pause and accessible menu navigation.
- Handle activity pause/resume, surface recreation, orientation and safe-area changes without losing progress.
- Store saves in app-private storage and use Android networking permissions only when multiplayer is enabled.

## Build status

No APK is produced yet. A build job will be added only after the native mobile entry point and Gradle packaging are implemented, so CI cannot label an empty shell as OnyxSchool gameplay.
