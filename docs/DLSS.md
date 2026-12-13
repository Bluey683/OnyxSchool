# NVIDIA DLSS 3 and DLSS 4.5 (6X Multi Frame Generation)

## Requested feature set

OnyxSchool's target NVIDIA feature set is:

- **DLSS Super Resolution** for AI upscaling.
- **DLSS 3 Frame Generation (FG)** on supported GeForce RTX hardware.
- **DLSS 4.5 Super Resolution** using NVIDIA's second-generation transformer model, where the driver/runtime and game integration expose it.
- **DLSS 4.5 Multi Frame Generation (MFG) 6X** and Dynamic MFG on supported GeForce RTX 50-series hardware and supported configurations.
- **NVIDIA Reflex** alongside Frame Generation to reduce input latency.

"6X" is a frame-generation multiplier, not a product named "DLSS 6": it means up to five generated frames for each traditionally rendered frame. NVIDIA describes DLSS 4.5 Dynamic MFG and 6X availability in its [official announcement](https://www.nvidia.com/pt-br/geforce/news/dlss-4-5-dynamic-multi-frame-generation-6x-mode-released/).

## GPU compatibility policy

| GPU | Super Resolution | DLSS Frame Generation | Multi Frame Generation 6X |
|---|---|---|---|
| GeForce GTX 1080 | Not supported | Not supported | Not supported |
| GeForce RTX 20 series | Supported DLSS SR generations subject to driver/model | Not supported | Not supported |
| GeForce RTX 30 series | Supported DLSS SR generations subject to driver/model | Not supported | Not supported |
| GeForce RTX 40 series | Supported | DLSS 3 FG supported | Not supported |
| GeForce RTX 50 series (including RTX 5090) | Supported, including DLSS 4.5 SR when available | Supported | Supported when the application, Streamline plugin, driver and display configuration report it |

Do not infer feature support from a GPU name alone. Query Streamline feature requirements and runtime state, then expose only modes the active adapter and runtime actually support. NVIDIA's 6X mode is for RTX 50-series; it must never be offered on the GTX 1080.

## Current OnyxSchool status — not yet enabled

**DLSS is not currently integrated or running in OnyxSchool.** The complete Windows desktop gameplay renderer still creates an OpenGL 2.1 context. The existing UWP Direct3D 11 code is a separate bring-up renderer and is not the full gameplay renderer. Linking D3D12 libraries, detecting an RTX card, or copying Streamline DLLs beside the executable does not implement DLSS.

The current project therefore has no working DLSS 3 toggle and no working 6X toggle. This document records the requested target and the engineering work required; it does not claim the feature is already functional.

## Required implementation work

1. Port the complete Windows desktop gameplay renderer from OpenGL 2.1 to **Direct3D 12**. Keep OpenGL as a fallback until the new renderer is validated. D3D12 is the primary target for DLSS FG and Dynamic MFG 6X; NVIDIA's current Streamline guide notes Dynamic MFG support is currently limited to D3D12.
2. Integrate the official [NVIDIA Streamline SDK](https://github.com/NVIDIA-RTX/Streamline) and its DLSS Super Resolution, DLSS Frame Generation, and Reflex plugins. Treat the SDK version and plugin binaries as externally supplied dependencies; do not commit proprietary runtime binaries or credentials.
3. Provide the correct per-frame inputs: rendered color, depth, motion vectors, exposure, jitter, render/output dimensions, camera data, and HUD-less color where required. Correct motion vectors and depth are essential for temporal reconstruction and frame generation.
4. Integrate the swap-chain/present path and frame pacing required by Streamline Frame Generation. Handle resize, fullscreen, device loss, shutdown, and plugin initialization failures.
5. Query the active adapter, Streamline feature requirements, and DLSS-G runtime state. Read the runtime's maximum generated-frame count and dynamic-MFG support instead of hard-coding 6X as universally available.
6. Add settings only after successful initialization:
   - Upscaling: Off / DLSS Super Resolution modes supported by the runtime.
   - Frame Generation: Off / On (DLSS 3).
   - Multi Frame Generation: Off / Fixed multiplier / Dynamic, with 6X offered only when the runtime reports it.
   - Reflex: Off / On / Boost where supported.
7. Keep native-resolution rendering as a reliable fallback. A vendor-neutral FSR implementation can be evaluated separately; it is not DLSS.
8. Validate image quality, latency, frame pacing, UI composition, VRAM use, display refresh limits, and stability on supported RTX hardware.

## Platform support

| Target | Planned DLSS status |
|---|---|
| Windows desktop + Direct3D 12 | Primary implementation target; not active yet |
| Windows desktop + Vulkan | Possible for supported Streamline features; Dynamic MFG 6X currently has D3D12-specific limitations |
| Windows UWP / Xbox | Not part of the current D3D11 bring-up target |
| Linux | Separate Vulkan + NVIDIA driver integration would be required; not implemented |
| macOS | Not supported by this NVIDIA PC DLSS integration |
| Android / iOS | Not supported by this NVIDIA PC DLSS integration |
| Nintendo Switch | Not supported |

## Build, packaging and licensing

The project must continue to build without the NVIDIA SDK. Enable DLSS only when the SDK and required plugins are present and initialization succeeds. Follow NVIDIA's current SDK licensing and redistribution requirements. Do not publish an executable that depends on missing Streamline/DLSS DLLs, and do not show a working DLSS setting when the active renderer cannot use it.

## Official technical references

- [NVIDIA Streamline repository and SDK](https://github.com/NVIDIA-RTX/Streamline)
- [Streamline DLSS programming guide](https://github.com/NVIDIA-RTX/Streamline/blob/main/docs/ProgrammingGuideDLSS.md)
- [Streamline DLSS Frame Generation guide](https://github.com/NVIDIA-RTX/Streamline/blob/main/docs/ProgrammingGuideDLSS_G.md)
- [NVIDIA DLSS 4.5 6X announcement](https://www.nvidia.com/pt-br/geforce/news/dlss-4-5-dynamic-multi-frame-generation-6x-mode-released/)
