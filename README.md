# Frontline 1944 — HD Remastered

A first-person WWII shooter written from scratch in **C++17 and OpenGL 3.3 Core** for a university
Computer Graphics course, inspired by *Medal of Honor: Allied Assault*. Fight AI soldiers in a
war-damaged French village, or play a two-player LAN duel.

![Village overview](docs/screenshots/02_village_overview.jpg)

| | |
| --- | --- |
| ![Fountain square](docs/screenshots/03_fountain_square.jpg) | ![Destroyed district](docs/screenshots/05_destroyed_district.jpg) |
| ![First-person M1 Garand](docs/screenshots/12_weapon_idle.jpg) | ![Soldier](docs/screenshots/20_third_person_rifle.jpg) |

## Features

**Rendering**
- HDR rendering with MSAA, ACES filmic tone mapping, bloom and colour grading.
- Physically based (GGX) materials and image-based lighting from the HDR sky. The sun direction is
  detected from the sky image.
- Screen-space ambient occlusion.
- Soft shadows, with animated soldiers casting dynamic shadows.
- Height fog with sun scattering.
- Terrain that blends 4K/2K PBR cobblestone, dirt, grass and gravel.
- Particles: smoke, fire, embers, dust, bullet impacts, muzzle smoke and flashes.

**Weapon and characters**
- HD M1 Garand with posed first-person arms, lit by the world's sun, sky and shadows.
- Skeletal-animated soldiers carrying the same textured rifle.

**World**
- A ruined quarter built from photogrammetry, plus background buildings on the hills.

**Gameplay**
- Movement with crouch, sprint and jump; collision against buildings and props.
- Combat with reloading, health, death and respawn.
- Enemy AI, a menu, HUD and scoreboard, and synthesized audio.
- Offline LAN multiplayer.

**Graphics presets:** LOW, HIGH and ULTRA, selectable in the menu or on the command line.

Technical details: [GRAPHICS_FINAL_REPORT.md](GRAPHICS_FINAL_REPORT.md). Explanations for the
project discussion: [GRAPHICS_DISCUSSION_GUIDE.md](GRAPHICS_DISCUSSION_GUIDE.md).

---

## 1. Game assets

The repository includes **every asset the game loads** (about 300 MB under `assets/`): textures,
village models, ruins, trees, the soldier, the HD M1 Garand, first-person arms and the HDR sky. A
normal `git clone` is ready to build and run, with nothing to download separately.

To keep the repository small, oversized source images were reduced to the size the game uploads
anyway: 2048 px, or 4096 px for models with few textures. The unused images embedded in the tree
pack were removed. Raw downloads, unused texture sets and old fallback textures are not committed
(see `.gitignore`). `asset_pipeline/` holds the scripts that produced the processed assets:
`prepare_hd_assets.py`, `shrink_glb_textures.py` and the Blender scripts.

## 2. Windows 10/11 (MSVC + vcpkg)

**Requirements**
- Visual Studio 2022 or Build Tools 2022, with the **Desktop development with C++** workload. It
  includes CMake and Ninja.
- [vcpkg](https://github.com/microsoft/vcpkg), with the `VCPKG_ROOT` environment variable pointing
  to it.
- An up-to-date NVIDIA or AMD driver.

**Install the libraries once** (PowerShell):

```powershell
git clone https://github.com/microsoft/vcpkg C:\vcpkg
C:\vcpkg\bootstrap-vcpkg.bat
setx VCPKG_ROOT C:\vcpkg
C:\vcpkg\vcpkg install glfw3 glm assimp stb miniaudio enet --triplet x64-windows
```

Open a new **Developer PowerShell for VS 2022** so `VCPKG_ROOT` and the compiler are available.

**Build, test and run** from the repository root:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\run-windows.ps1 -NoRun
ctest --test-dir build\windows-release --output-on-failure
.\build\windows-release\frontline_1944.exe --quality ultra --fullscreen
```

`run-windows.ps1` loads the MSVC x64 environment, then configures and builds a Release build with
Ninja and vcpkg. It can also start the game with options:
`.\run-windows.ps1 -GameArgs '--quality','ultra','--fullscreen'`. If Visual Studio is installed
somewhere unusual, pass `-Vcvars64 "<path>\VC\Auxiliary\Build\vcvars64.bat"`.

## 3. Fedora Linux (GCC + Ninja)

```bash
sudo dnf install gcc-c++ cmake ninja-build glfw-devel glm-devel assimp-devel stb_image-devel stb_image_write-devel miniaudio-devel enet-devel mesa-libGL-devel
```
```bash
cmake -S . -B build/fedora-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/fedora-release -j "$(nproc)"
ctest --test-dir build/fedora-release --output-on-failure
```
```bash
./build/fedora-release/frontline_1944 --quality high
```

On a hybrid-graphics laptop, run it on the NVIDIA GPU:
```bash
__NV_PRIME_RENDER_OFFLOAD=1 __GLX_VENDOR_LIBRARY_NAME=nvidia ./build/fedora-release/frontline_1944 --quality high
```

Always start the game **from the repository root** so it finds `assets/` and `shaders/`.
Keep Windows and Linux build folders separate.

## 4. Command-line options

| Option | Meaning |
| --- | --- |
| `--quality low\|high\|ultra` | Graphics preset (default `high`; also in **Settings → Graphics**) |
| `--fullscreen` | Fullscreen at the monitor's native resolution and refresh rate |
| `--enemies 1..8` | Number of enemies in single player |
| `--host` / `--join 192.168.1.20` | Start a LAN match directly |
| `--sky path\to\sky.hdr` | Use another equirectangular HDR sky |
| `--screenshots folder` | Automatic camera tour: saves 20 PNGs and `performance.txt`, then exits |

| Preset | MSAA | Shadows | SSAO | Bloom | Particles | Recommended for |
| --- | --- | --- | --- | --- | --- | --- |
| LOW | 2× | 2048², static | off | off | 250 | integrated GPUs |
| HIGH | 4× | 4096², dynamic soldiers | half res | on | 900 | RTX 3050-class laptops |
| ULTRA | 8× | 4096², 24-tap soft | full res | on | 1800 | RTX 4060/5060-class desktops |

## 5. Controls

| Key | Action |
| --- | --- |
| WASD + mouse | Move and look |
| Space / Ctrl / Shift | Jump / crouch / sprint |
| Left mouse / right mouse | Fire / aim down sights |
| R | Reload |
| Tab | Scoreboard (hold) |
| Esc | Pause menu |
| − / = | Volume |
| F3 | Debug info (preset, particles, FPS in the title bar) |
| N / H | Toggle normal maps / shadows (for demonstrations) |

## 6. LAN multiplayer

Both computers need the same build and the same `assets/` folder.
1. On the host: **Host LAN Game**. The host listens on UDP port **19440**; allow it through the
   firewall on private networks.
2. On the other computer: **Join LAN Game**, type the host's IPv4 address (`ipconfig` on Windows),
   then **Connect**.

To test on a single computer, start two instances and join `127.0.0.1`.

## 7. Project layout

| Path | Contents |
| --- | --- |
| `src/main.cpp` | Window, game loop, render passes |
| `src/post_process.cpp`, `shaders/composite.frag`, `ssao.frag`, `bloom_*.frag` | HDR framebuffer, SSAO, bloom, tone mapping |
| `shaders/basic.frag` | World PBR shading, terrain blending, shadows, fog |
| `src/particles.cpp`, `shaders/particle.*` | Particle system |
| `include/imported_weapon.h` | HD rifle and first-person arms |
| `src/world_models.cpp` | Imported village models, third-person rifle |
| `src/soldier_*.cpp`, `shaders/soldier.*` | Skinned, animated soldiers |
| `include/enemy_patrol.h`, `include/combat_core.h` | AI and combat rules |
| `src/lan_match.cpp` | ENet LAN networking |
| `asset_pipeline/` | Asset download and Blender processing scripts |
| `tests/` | Automated tests (animation, combat, audio, LAN loopback) |

## 8. Credits

All third-party assets are CC0 or CC BY 4.0. Authors, sources and changes are listed in
[ASSET_CREDITS.md](ASSET_CREDITS.md).
