# NVIDIA DLSS and GTX/RTX GPU support

## Compatibility targets

| GPU | NVIDIA DLSS | OnyxSchool graphics mode |
|---|---|---|
| GeForce GTX 1080 (Pascal) | **Not supported**: GTX 10-series has no Tensor Cores and is outside DLSS-supported RTX hardware | Native rendering plus a vendor-neutral upscaler such as AMD FidelityFX Super Resolution (FSR), if implemented |
| GeForce RTX 5090 (Blackwell) | **Supported hardware**: DLSS Super Resolution, DLAA, Ray Reconstruction, Frame Generation, and RTX 50-series Multi Frame Generation features, subject to the NVIDIA SDK/runtime and game integration | Intended full DLSS target after the renderer is ported to Direct3D 12 or Vulkan |

The GTX 1080 must not be shown as DLSS-capable. Do not attempt to force DLSS on Pascal through a GPU-name override. FSR or native-resolution rendering is the correct fallback for that card.

NVIDIA's current compatibility table lists DLSS Super Resolution and DLAA on RTX 20/30/40/50 series, while Frame Generation is available on RTX 40/50 and Multi Frame Generation is exclusive to RTX 50. GTX 10-series is not listed as DLSS-capable. Sources: [NVIDIA DLSS supported hardware](https://www.nvidia.com/en-us/geforce/technologies/dlss/) and [NVIDIA GPU comparison](https://www.nvidia.com/en-us/geforce/graphics-cards/compare/).

## Current project status

DLSS is **not implemented or enabled yet**. The Windows desktop gameplay renderer still uses SDL2 with desktop OpenGL 2.1. The UWP D3D11 code is a separate bring-up renderer, not the complete game renderer. Adding a DLL, linking graphics libraries, or detecting an NVIDIA GPU does not enable DLSS.

## Implementation plan

1. Port the complete Windows desktop gameplay renderer to Direct3D 12 or Vulkan. Keep the existing OpenGL path as a fallback during migration.
2. Integrate NVIDIA Streamline and the supported DLSS features behind an optional build-time feature. Do not commit proprietary SDK binaries, runtime DLLs, or credentials.
3. Supply correct per-frame color, depth, motion vectors, exposure, jitter, render/output dimensions, and camera motion data.
4. Detect actual GPU capabilities and the active rendering backend. Expose only features that initialize successfully.
5. For RTX 5090, expose supported DLSS Super Resolution/DLAA and RTX 50-series Frame Generation/Multi Frame Generation options when the SDK and driver report them available. Do not hard-code a specific multiplier or assume every mode is available in every SDK release.
6. For GTX 1080, disable every DLSS option and use native rendering or a vendor-neutral FSR upscaling path. FSR is a separate technology and must be integrated independently; it is not DLSS.
7. Handle initialization failures and fall back safely to native rendering or FSR. Validate visual quality, latency, frame pacing, resizing, fullscreen, and GPU resource lifetime on real hardware.

## Platform support

| Target | DLSS status |
|---|---|
| Windows desktop + Direct3D 12 | First intended implementation target; not active |
| Windows desktop + Vulkan | Possible after Vulkan renderer and matching Streamline integration; not active |
| Windows UWP / Xbox | Not planned for current D3D11 bring-up renderer |
| Linux | Requires supported Vulkan path and NVIDIA driver/runtime; not implemented |
| macOS | Not supported by NVIDIA DLSS |
| Android / iOS | Not supported by this PC DLSS integration |

## Build and licensing

The project must build and run without the NVIDIA SDK. Obtain the SDK and follow NVIDIA's current licensing, packaging, and redistribution requirements before enabling the integration. Do not bundle proprietary SDK components in source control. Never display a working DLSS toggle until the feature has initialized successfully for the active renderer and device.
