# Frontline 1944 — HD Remastered

The `rebuild` branch runs a first-person village skirmish or a two-player LAN duel, now with an
HD remaster renderer: HDR rendering with ACES tone mapping, image-based lighting from the HDR sky,
blended 4K/2K PBR terrain, soft Poisson shadows with dynamic soldier shadows, SSAO, bloom,
battlefield particles (smoke, fire, embers, dust, bullet impacts) and a ruined quarter built from
Blender-optimised photogrammetry. See [GRAPHICS_FINAL_REPORT.md](GRAPHICS_FINAL_REPORT.md) and
[GRAPHICS_DISCUSSION_GUIDE.md](GRAPHICS_DISCUSSION_GUIDE.md).

Start from the repository root so the executable can find `assets/` and `shaders/`. The village
textures, models and skybox are local (git-ignored) assets and must also be present on the
second computer.

## Prepare the HD assets (once per computer)

```sh
python3 asset_pipeline/prepare_hd_assets.py
```

This downloads the Poly Haven CC0 texture sets and, if Blender is on the `PATH`, converts the
downloaded photogrammetry GLBs from `~/Downloads/Frontline-HD-Assets/manual/`. Missing HD files
fall back to the original textures, so the game still starts without them.

## Build and run on Fedora

```sh
cmake -S . -B build/fedora-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/fedora-release -j "$(nproc)"
ctest --test-dir build/fedora-release --output-on-failure
__NV_PRIME_RENDER_OFFLOAD=1 __GLX_VENDOR_LIBRARY_NAME=nvidia ./build/fedora-release/frontline_1944 --quality high
```

## Command-line options

| Option | Meaning |
| --- | --- |
| `--quality low\|high\|ultra` | Graphics preset (also in **Settings → Graphics**) |
| `--host`, `--join 192.168.1.20` | Start a LAN match directly |
| `--enemies 5` | Enemy count for single player (1–8) |
| `--sky path/to/sky.hdr` | Use another equirectangular HDR sky |
| `--screenshots folder` | Automatic camera tour: saves 11 PNGs and `performance.txt`, then exits |

| Preset | MSAA | Shadows | SSAO | Bloom | Particles | Other |
| --- | --- | --- | --- | --- | --- | --- |
| LOW | 2x | 2048², 4 taps, static only | off | off | 250 | single terrain sample |
| HIGH | 4x | 4096², 12 taps, dynamic soldiers | half res | on | 900 | anti-tiling terrain, sharpening |
| ULTRA | 8x | 4096², 24 taps, wider penumbra | full res | on | 1800 | stronger sharpening |

## Run the current game on Windows

```powershell
py asset_pipeline\prepare_hd_assets.py
powershell -NoProfile -ExecutionPolicy Bypass -File .\run-windows.ps1 -NoRun
ctest --test-dir build/windows-release --output-on-failure
.\build\windows-release\frontline_1944.exe --quality ultra
```

The launcher reads `VCPKG_ROOT`. For a separate Visual Studio installation, pass `-Vcvars64` with the path to its x64 environment batch file. It loads the MSVC x64 environment and builds with CMake, Ninja and the installed x64 vcpkg packages. The current game uses Assimp, GLFW, GLM, stb_image, miniaudio and ENet, plus the bundled GLAD loader. On Linux, configure CMake with these development packages available and launch the resulting binary from the repository root.

Choose **Single Player** for the village encounter. **Settings** controls volume, the number of enemies in the next game (1–8), the graphics preset (LOW / HIGH / ULTRA, applied immediately) and graphics debug information. Use the mouse or the arrow keys and Enter to select menu items. Left and Right adjust a selected setting.

| Control | Action |
| --- | --- |
| WASD and mouse | Move and look |
| Space, Ctrl, Shift | Jump, crouch, sprint |
| Left mouse, right mouse | Fire, aim down sights |
| R | Reload from reserve |
| Tab | Hold for scoreboard |
| Esc | Pause or resume |
| Minus, equals | Lower or raise volume |
| F3, N, H | Graphics information (preset, particle count, FPS in title), normal maps, shadows |

## Play on a LAN

Choose **Host LAN Game** on one computer. On the other, choose **Join LAN Game**, type the host's local IPv4 address and select **Connect**. The host listens on UDP port **19440**. Allow the game through the host's private-network firewall if prompted. For a same-computer test, join **127.0.0.1** from a second instance. The host and guest play against each other. The host resolves cover, damage, scores and respawns. Opening a menu pauses solo play and keeps the LAN match running.

The executable also accepts `--host`, `--join 127.0.0.1`, or `--enemies 5`. Run each instance from the repository root.

## Soldier, rifle and sound

The FBX contains a weighted body and helmet and zero embedded animation clips. The temporary animation set uses original joint poses for idle, walk, run, aim, fire and death. The wrists follow the rifle grips. The first-person pass draws the hands and sleeves from the same rig. The existing M1 Garand GLB contains a loose display clip above the receiver. The importer excludes its nine disconnected components and preserves the adjacent rifle geometry.

The audio engine generates the shot, reload, empty, footstep, damage and death effects in memory. The audio test mixes them offline. See [asset credits](ASSET_CREDITS.md) for provenance.

## Original Phase 1 notes


Frontline 1944 is a university Computer Graphics project inspired by *Medal of Honor: Allied Assault*. Phase 1 opens a 1280 × 720 OpenGL 3.3 Core window. A fixed camera looks down at an olive and khaki cube suspended above a flat ground plane. Press **Escape** to close the window.

## Build and run on Windows

Use PowerShell in the project root with Visual Studio 2022 Build Tools and the x64 Windows SDK installed. Set `VCPKG_ROOT` to the existing vcpkg installation. Phase 1 uses the `glfw3`, `glad` (0.1.x), and `glm` packages for the `x64-windows` triplet.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DVCPKG_TARGET_TRIPLET=x64-windows
cmake --build build --config Release
.\build\Release\frontline_1944.exe
```

To select a toolchain explicitly, append `-DCMAKE_TOOLCHAIN_FILE="path/to/vcpkg/scripts/buildsystems/vcpkg.cmake"` to the configure command, replacing the example path with your own. Visual Studio Developer PowerShell can set `VCPKG_ROOT` to its bundled copy. If you use that shell, check `$env:VCPKG_ROOT` after opening it.

For Debug, use `--config Debug` and launch `.\build\Debug\frontline_1944.exe`. The project selects the matching dynamic MSVC runtime for each configuration.

## Build and run on Fedora

With a C++17 compiler, CMake, Ninja, OpenGL development files, and the GLFW, GLAD 0.1.x, and GLM CMake packages available, use the following commands. A Linux vcpkg installation can supply those packages through `VCPKG_ROOT`.

```sh
cmake -S . -B build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux
./build-linux/frontline_1944
```

On either platform, launch using a path to the executable. Keep the generated `shaders/` folder beside it. After editing a GLSL file in the source tree, rebuild and relaunch to see the change.

## Project layout

| Path | Purpose |
| --- | --- |
| `src/main.cpp` | Window, colored geometry, static camera, and render loop |
| `include/shader.h`, `src/shader.cpp` | Load, compile, and link the two shader stages |
| `shaders/` | GLSL 3.30 vertex and fragment shaders |
| `assets/` | Reserved for original or licensed game assets |
| `docs/overview.md` | Walkthrough of the graphics pipeline and window checks |
| `CMakeLists.txt`, `AGENTS.md`, `.gitignore` | Build configuration, development rules, and local file exclusions |
