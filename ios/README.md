# OnyxSchool for iOS and iPadOS

## Status

iOS/iPadOS is a planned native target; this folder currently contains the porting specification, not a playable IPA. The desktop source uses desktop OpenGL and POSIX/Linux-specific APIs. The Switch GLES renderer also depends on libnx and cannot be reused unchanged.

## Required implementation

- Xcode project with an SDL2/UIKit application lifecycle.
- Shared scene/gameplay layer and an OpenGL ES renderer compatible with supported iOS devices, or a future Metal backend.
- Touch controls for movement, camera look, interaction, jump and pause; adapt layout for iPhone/iPad safe areas and rotation.
- Handle backgrounding, foregrounding, drawable/surface recreation and suspend-safe save writes.
- Use app sandbox storage and iOS networking APIs; configure signing/provisioning for device distribution.

## Build status

No IPA is produced yet. A CI job will be added after the native mobile entry point and Xcode packaging are implemented; simulator compilation alone would not prove the game works on a device.
