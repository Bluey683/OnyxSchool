# NVIDIA DLSS integration

## Current status

DLSS is **not implemented or enabled yet**. The current Windows desktop gameplay renderer uses SDL2 with desktop OpenGL 2.1. The UWP D3D11 code is a separate bring-up renderer, not the complete game renderer. DLSS cannot be enabled by adding a DLL, linking DXGI/D3D libraries, or detecting an NVIDIA GPU.

## Intended implementation

1. Port the complete desktop gameplay renderer to a supported backend: Direct3D 12 or Vulkan.
2. Add NVIDIA Streamline and the appropriate DLSS Super Resolution feature integration behind a build-time option. Keep the SDK optional and do not commit proprietary SDK binaries or credentials.
3. Provide the required per-frame inputs: color, depth, motion vectors, exposure, jitter, render/output dimensions, and correct camera motion data.
4. Add quality presets (DLAA, Quality, Balanced, Performance, Ultra Performance where supported) and a user-facing enable/disable setting.
5. Handle feature capability checks and initialization failures. Fall back to native-resolution rendering or the existing upscaling path when DLSS, the SDK, or a supported RTX GPU is unavailable.
6. Validate image quality, frame pacing, resize/fullscreen behavior, and GPU resource lifetime on supported NVIDIA RTX hardware.

## Platform support

| Target | DLSS status |
|---|---|
| Windows desktop + Direct3D 12 | Intended first target; not active |
| Windows desktop + Vulkan | Possible after a Vulkan renderer and matching Streamline integration; not active |
| Windows UWP / Xbox | Not supported by this project plan; the current UWP renderer is D3D11 |
| Linux | Requires a supported Vulkan path and NVIDIA driver/runtime setup; not implemented |
| macOS | Not supported; use Metal/Apple platform upscaling alternatives instead |
| Android / iOS | NVIDIA DLSS is not a mobile renderer feature for these targets |

## Build and licensing notes

The project must build and run when the NVIDIA SDK is absent. Obtain the SDK and follow NVIDIA's current licensing, packaging, and redistribution requirements before enabling the integration. Do not bundle proprietary SDK components in source control. A DLSS menu option must only appear when the feature has been successfully initialized for the active renderer and device.
