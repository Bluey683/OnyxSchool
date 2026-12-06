# Onyx School — Nintendo Switch 3D homebrew prototype

This target is now a **real GPU-rendered 3D scene** on Switch homebrew: it creates an EGL window surface from `nwindowGetDefault()`, requests an OpenGL ES 2.0 context, compiles a vertex/fragment shader, uploads cube and sphere meshes to GPU buffers, uses a perspective camera and a depth buffer, and swaps frames with EGL. It no longer draws the corridor as a set of 2D SDL polygons.

## 3D scene and gameplay

- First-person 3D school corridor opening into a classroom.
- 3D floor, walls, corridor side doors, main classroom door (opens with **A**), ceiling lights, desks, chairs and 3 student fallback meshes.
- Student meshes use ellipsoids for heads, torsos, arms and legs so they are rounded rather than block-shaped.
- 20 glowing 3D exploration markers; completed markers turn green.
- Perspective camera: left stick moves, right stick looks.
- Jump with **B**, interact/open the central door with **A**, pause/resume with **+**, Debug Mode with **-**, toggle performance HUD with **R**.
- Optional four-step tutorial: **X** opens it from the menu; **Y** skips it.
- Clock runs from 06:00 to 12:00; six minutes of active real play time represent the first school day.
- Debug overlay shows player position, gravity state, door state and wall/desk collision bounds.
- Basic progress file saved to `sdmc:/switch/OnyxSchool/progress.txt` when SD access is available.

This is a Switch-specific 3D implementation using the same Onyx School gameplay direction, not yet a full feature-for-feature port of the larger Linux campus. The current 20 markers are exploration checkpoints, not 20 individually streamed room scenes. LAN multiplayer, four-player local multiplayer, imported FBX assets, full character animation and audio are not implemented in this Switch target yet.

## Graphics backend

The backend is **EGL + OpenGL ES 2.0 via `switch-mesa`**. The Switchbrew OpenGL homebrew examples use this same EGL/GLES path and document `switch-mesa` as a required package. Reference: https://github.com/switchbrew/switch-examples/tree/master/graphics/opengl

This is separate from the Linux desktop OpenGL 2.1 fixed-function renderer and from the UWP Direct3D 11 renderer. It is not D3D12 or deko3d.

## Install toolchain packages (Debian/Linux host)

Install devkitPro first, then:

```bash
sudo dkp-pacman -Syu
sudo dkp-pacman -S switch-dev switch-mesa
export DEVKITPRO=/opt/devkitpro
source "$DEVKITPRO/switchvars.sh"
```

`switch-mesa` supplies EGL/OpenGL ES libraries for the Switch portlibs. This target does not need `switch-sdl2` anymore; controller input is read directly through libnx (`PadState`).

If your `switchvars.sh` reports `/devkita64.sh` missing, confirm `DEVKITPRO` is set **before** sourcing it and that the `devkitA64` toolchain is installed under `/opt/devkitpro`.

## Build

```bash
cd switch
export DEVKITPRO=/opt/devkitpro
source "$DEVKITPRO/switchvars.sh"
./build_switch.sh
```

Or, after the environment is loaded:

```bash
make clean
make -j2
```

Expected output: `OnyxSchool.nro`. This working container does not have devkitPro, switch-mesa or an actual Switch to build/run the NRO. Source syntax is checked separately with temporary API stubs; the actual `.nro` link and GPU runtime must be verified on the user's devkitPro installation and homebrew-compatible Switch.

## Notes

- The game uses libnx input and saves to the SD card only if `fsdevMountSdmc()` succeeds.
- The FPS label is measured in-game; RAM is labelled shared because the GPU/system memory is not reported as a dedicated VRAM value here.
- NRO is the standard homebrew executable format for Homebrew Menu. No retail/eShop install package is produced by this Makefile.
