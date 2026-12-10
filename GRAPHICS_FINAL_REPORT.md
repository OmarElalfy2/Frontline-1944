# Frontline 1944 — HD Remaster: Graphics Final Report

## 1. Original graphical limitations (before this pass)

- Every shader tone-mapped and gamma-corrected on its own (sky: exponential curve, world: highlight
  compression + gamma + grade), so there was no shared HDR image to post-process.
- Ambient light was a flat two-colour hemisphere; no use of the HDR sky for lighting or reflections.
- Ground: a single tiled texture (`ground.jpg` in the square, `grass.jpg` outside) — visible repetition.
- Shadows: one static 4096² map, 3×3 PCF, no character shadows.
- Soldiers were lit by a hard-coded light direction and output display colours (no shadows, no sky light).
- No ambient occlusion, bloom, particles or dynamic lights. Muzzle flash = two coloured boxes.
- Imported building textures were uploaded at up to 4096², which overflowed the 4 GB laptop GPU
  (measured ~5 FPS at 2560×1485 once the new effects were added; fixed — see §9).

## 2. Implemented graphical improvements

| Area | What was done | Where |
| --- | --- | --- |
| HDR pipeline | Scene rendered into an RGBA16F multisampled framebuffer, resolved to textures, tone mapped **once** | `src/post_process.cpp`, `shaders/composite.frag` |
| Tone mapping / grade | ACES filmic curve, exposure, restrained split-tone grade, vignette, dithering, light sharpening | `shaders/composite.frag` |
| Bloom | Soft-knee bright pass + 2× separable Gaussian at half resolution | `shaders/bloom_bright.frag`, `shaders/bloom_blur.frag` |
| SSAO | 16-sample hemisphere SSAO reconstructed from depth only, 4×4 blur, distance fade | `shaders/ssao.frag`, `shaders/ssao_blur.frag` |
| PBR | Cook-Torrance GGX for the sun, packed AO/Roughness/Metal maps, split-sum environment BRDF | `shaders/basic.frag` |
| Image-based light | Mip-mapped HDR sky used as diffuse irradiance and roughness-dependent reflections | `shaders/basic.frag`, `src/texture.cpp` |
| Sun matching | Sun direction found from the brightest HDR pixel (elevation limited to 30–62°) | `src/texture.cpp`, `src/main.cpp` |
| HDR safety | Sky pixels clamped to luminance 40 (the sun pixel, 72 148, exceeded the 16-bit float range and produced Inf/NaN artefacts) | `src/texture.cpp` |
| Terrain | 4 PBR layers (4K cobblestone, dirt, grass/rock, brick gravel) blended by a deliberate street plan, irregular noise edges, height-aware blending, macro variation, wet puddles, scorch marks, anti-tiling second sample | `shaders/basic.frag` (`terrainSurface`) |
| Wall grime | Dirt and soot darken vertical surfaces near the ground; contact darkening at the base of objects | `shaders/basic.frag` (`regularSurface`) |
| Shadows | Hardware-compared `sampler2DShadow`, rotated Poisson disk (4/12/24 taps), normal-offset bias | `shaders/basic.frag`, `src/main.cpp` |
| Dynamic shadows | Static map baked once; each frame it is copied (blit) and animated soldiers are added with their skinned pose | `src/main.cpp` (DYNAMIC SHADOWS) |
| Atmosphere | Exponential height fog coloured by the sky + forward sun scattering | `shaders/basic.frag` (`applyAtmosphere`) |
| Characters | Soldiers lit in HDR by the same sun/sky/shadow map, cloth wrap lighting, rim sheen, fabric weave, foot contact occlusion | `shaders/soldier.frag/.vert`, `include/scene_lighting.h` |
| Weapons | Imported and fallback rifle shaders use the real sun direction, sky reflections and the same ACES exposure; procedural walnut grain and parkerized steel | `include/imported_weapon.h`, `include/first_person_weapon.h` |
| Particles | CPU-simulated soft billboards: smoke columns, fire, embers, sunlit dust motes, impact dust and sparks; procedural noise shapes, premultiplied alpha, soft-depth fade, wind | `src/particles.cpp`, `shaders/particle.*` |
| Dynamic lights | Muzzle flash and flickering fires light the world (up to 4 point lights) | `shaders/basic.frag`, `src/main.cpp` |
| Muzzle flash | Procedural star-burst billboard, additive | `include/combat_display.h` |
| Environment | Ruined quarter (photogrammetry villa ruin) with fire and smoke, 4 photoscanned rubble heaps, 11 background buildings/ruins on the hills, distant battle smoke | `src/world_models.cpp` |
| Foliage decals | Ivy on the old house is cut out (it was a white rectangle) | `src/world_models.cpp`, `shaders/basic.frag` |
| Presets | LOW / HIGH / ULTRA in Settings and `--quality` | `include/graphics_settings.h`, `src/game_menu.cpp` |
| Presentation | Loading screen, "HD REMASTERED" menu title | `src/main.cpp`, `src/game_menu.cpp` |
| Verification tool | `--screenshots <dir>` camera tour with PNG capture and frame-time log | `src/screenshot_tour.cpp` |

Not implemented (deliberately, to keep the build stable): parallax occlusion mapping (no height maps
were integrated), screen-space reflections, temporal anti-aliasing, volumetric light shafts.

## 3. Newly integrated assets

See [ASSET_CREDITS.md](ASSET_CREDITS.md). 12 Poly Haven CC0 texture sets (8 used in rendering),
3 CC BY 4.0 Sketchfab photogrammetry models. The overturned Willys Jeep, Opel truck, sandbag cover
and M1 Garand GLB are **not present on this Fedora machine** (their asset folders are missing), so the
game used its existing fallbacks here; the code paths for those assets are unchanged and the jeep
gets a smoke emitter when its model is present.

## 4. Blender automation workflow

```
asset_pipeline/prepare_hd_assets.py      # one command on any machine
 ├─ fetch_materials.py                   # Poly Haven API -> assets/textures/hd/<name>/
 └─ blender --background --factory-startup --python optimize_model.py -- in.glb out.glb <tris> <tex>
       import → clear parents, apply transforms → collapse decimation (UVs kept)
       → centre X/Z and put lowest point at y=0 → shrink textures → export GLB → JSON report
```

| Asset | Triangles before → after | Size (m) |
| --- | --- | --- |
| villa_ruin | 659 352 → 89 994 | 23.2 × 17.0 × 23.1 |
| forest_ruin | 990 000 → 69 994 | 30.0 × 10.7 × 15.0 |
| rubble_photo | 60 545 → 24 998 | 3.1 × 1.0 × 3.2 |

Collision: the villa uses its (decimated) mesh in the existing mesh-collision grid; rubble heaps use
box colliders; background scenery has no colliders.

## 5. Graphics settings

| Preset | MSAA | Shadow map | Shadow taps | Dynamic shadows | SSAO | Bloom | Particles | Terrain anti-tiling | Sharpen |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| LOW | 2× | 2048² | 4 | no | off | off | 250 | off | 0 |
| HIGH | 4× | 4096² | 12 | yes | half res | on | 900 | on | 0.20 |
| ULTRA | 8× | 4096² | 24 (wider) | yes | full res | on | 1800 | on | 0.35 |

## 6. Important source files

New: `include/post_process.h`, `src/post_process.cpp`, `include/particles.h`, `src/particles.cpp`,
`include/graphics_settings.h`, `include/scene_lighting.h`, `include/terrain_height.h`,
`include/screenshot_tour.h`, `src/screenshot_tour.cpp`, `shaders/fullscreen.vert`, `shaders/ssao.frag`,
`shaders/ssao_blur.frag`, `shaders/bloom_bright.frag`, `shaders/bloom_blur.frag`,
`shaders/composite.frag`, `shaders/particle.vert`, `shaders/particle.frag`, `asset_pipeline/*.py`.

Modified: `src/main.cpp`, `shaders/basic.frag`, `shaders/sky.frag`, `shaders/soldier.vert/.frag`,
`src/texture.cpp`, `include/texture.h`, `src/world_models.cpp`, `src/scenery.cpp`, `include/scenery.h`,
`src/soldier_model.cpp`, `include/imported_weapon.h`, `include/first_person_weapon.h`,
`include/combat_display.h`, `src/game_menu.cpp`, `include/game_menu.h`, `CMakeLists.txt`.

## 7. Build results (Fedora 44, GCC, Ninja, Release)

`cmake --build build/fedora-release` — succeeds with no errors.

## 8. Test results

Automated (actually run): `ctest --test-dir build/fedora-release` → **4/4 passed**
(soldier_animation, combat, audio, lan_loopback).

Runtime (actually run on the RTX 3050 Ti Laptop GPU, driver 620.73.04):
- 4 complete screenshot tours (HIGH ×2, ULTRA, LOW): all 11 views rendered, logs contain no shader,
  framebuffer or loading errors.
- NaN/Inf diagnostic pass (composite shader coloured non-finite pixels) — found and fixed the
  HDR sun overflow; re-checked visually afterwards.
- LAN smoke test: `--host` and `--join 127.0.0.1` instances ran side by side for 25 s without
  crashing. Whether they connected is only shown in the window title, so this was **not** verified.

Still to verify manually (not done by me): actual gameplay with mouse/keyboard (movement, combat,
reload, death/respawn, pause and settings menus, changing the preset in-game), a real two-computer
LAN match, audio, and the Windows build.

## 9. Performance (screenshot tour, 2560×1485 framebuffer, vsync off, average of 40 frames)

| View | LOW | HIGH | ULTRA |
| --- | --- | --- | --- |
| Village overview | 72 FPS | 53 FPS | 42 FPS |
| Fountain square | 63 FPS | 49 FPS | 41 FPS |
| Residential street | 53 FPS | 41 FPS | 34 FPS |
| Destroyed district | 58 FPS | 45 FPS | 38 FPS |
| Soldiers | 57 FPS | 44 FPS | 38 FPS |
| Smoke effects | 66 FPS | 51 FPS | 44 FPS |

The laptop panel uses a 1.67× scale, so this is close to 1440p rendering; a 1080p window will be faster.
The texture cap (2048 px for models with many maps) raised HIGH from ~5 FPS to ~45–55 FPS.

## 10. Screenshots

All in `docs/screenshots/` (HIGH preset, final build). `00_first_pass_artifacts.jpg` shows the first
attempt with the HDR overflow artefacts (blue specks) before they were fixed. A screenshot of the
original renderer was **not** captured before the changes, so there is no true "before" image;
the `--screenshots` tool can produce one from the previous commit if needed.

| | |
| --- | --- |
| ![](docs/screenshots/02_village_overview.jpg) | ![](docs/screenshots/03_fountain_square.jpg) |
| ![](docs/screenshots/05_destroyed_district.jpg) | ![](docs/screenshots/06_ground_materials.jpg) |
| ![](docs/screenshots/07_soldier.jpg) | ![](docs/screenshots/11_outskirts.jpg) |

## 11. Remaining limitations

- The M1 Garand GLB, Willys Jeep, Opel truck and sandbag models are missing on this machine, so the
  procedural rifle and procedural sandbags were what I could inspect; check them on the machine that has those assets.
- Third-person rifles are still simple boxes; the soldier model is the original low-poly CC0 rig.
- The perimeter wall and lamp posts are simple procedural boxes (now with HD stone texture).
- No parallax mapping, SSR or TAA. Smoke is billboard-based, not volumetric.
- SSAO is applied after particles, so smoke in front of a corner can be slightly darkened.

## 12. Final weapon upgrade

**Model choice.** Three downloads were inspected. *M1 Garand + Attachments* (ugangstaa) has no textures.
*Realistic M1 Garand* (Raymond) has 4K maps but flat wood and several loose parts (clip, bullet, casing).
**M1 Garand (US Rifle, Cal .30, M1)** by Sky_Hunter has worn, scratched walnut, parkerized steel and full
4K PBR maps with ambient occlusion, so it was used (CC BY 4.0, see ASSET_CREDITS.md).

**Preparation** – `asset_pipeline/prepare_weapon.py` (Blender, background mode): removes the floating ammo
clip, applies transforms, orients the muzzle forward (-Z) with the sights up and centres the model. It exports
a 17.5k-triangle viewmodel GLB (4K colour + normal, 2K ORM) and a 5k-triangle third-person GLB (1K maps).
`prepare_hd_assets.py` now runs it too.

**Rendering** (`include/imported_weapon.h`)
- Loads `m1_garand_hd/` first and falls back to the earlier `m1_garand/` model, then to the procedural rifle.
- 16× anisotropic filtering; sRGB colour texture; tangent-space normal map; ORM map supplies
  occlusion, roughness and metalness; specular occlusion.
- Lit by the real sun (moved into view space), the HDR sky (diffuse + roughness-blurred reflections)
  and **the village shadow map**: the rifle darkens when the player stands in a building's shade.
- Brief warm point light at the muzzle while firing; the same ACES exposure as the world.
- Hands (`shaders/soldier.frag`): same sun/sky/shadow lighting and firing light; the atlas's flat
  yellow hands and black sleeves become skin tone and olive-drab wool for the US rifleman.

**Presentation** – one shared viewmodel field of view (`VIEWMODEL_FOV = 54°`, was 65°) for rifle, hands
and flash, so the rifle reads at a natural size. Aim-down-sights is aligned automatically: the loader
finds the top of the front sight post and moves it onto the screen centre. The viewmodel keeps its own
depth clear and projection, so it never clips into walls. Recoil, bob, sprint and reload poses are
unchanged (`include/weapon_pose.h`).

**Effects** – smaller procedural muzzle flash, a thin smoke puff from the muzzle per shot (visual only).

**Third person** – AI soldiers and the remote LAN player now hold the textured Garand. It is drawn at the
existing animated rifle socket with the world PBR shader and casts dynamic shadows. The box rifle is
used only if the model is missing.

**Unchanged** – damage, ammunition, fire rate, reload time, hit detection, input and networking.

**Verification (actually run)** – clean build; `ctest` 4/4 passed; 20-view screenshot tour with no errors
in the log. The tour includes forced idle, aim, walk, sprint, reload, fire, shade, side-light and
third-person shots: `docs/screenshots/12_…20_*.jpg`, before/after in `weapon_before_after.jpg`.
HIGH preset frame time with the new rifle: 42–48 FPS at 2560×1485 (unchanged from before the upgrade).

**First-person arms (follow-up).** The low-poly soldier rig could not hold the longer HD rifle
believably: wrong grip points, and forearm stumps facing the camera. It was replaced by the CC0
*fps arms (rigged only)* model by para. `asset_pipeline/prepare_fp_arms.py` (Blender, background
mode) does the following:
- places the rig at the game's first-person camera in the rifle's own coordinates, with the shoulders
  just behind the eye;
- limits the IK chains to upper arm and forearm;
- moves the IK hand controls onto the pistol grip and the stock ahead of the receiver, orienting each
  hand by a "fingers point here / palm faces there" direction pair, and curls the fingers;
- bakes the pose, adds olive-drab sleeves, and exports `assets/models/weapons/fp_arms/arms.glb`.

`ImportedWeapon` loads that file with exactly the rifle's transform, so the hands cannot drift during
aim, bob, sprint, recoil or reload. They are lit by the same sun, sky, shadow map and muzzle flash as
the rifle. The script renders a preview from the viewmodel camera, plus side views, for tuning.

**Enemy animation (follow-up).** Soldiers chose Walk/Run from "did this frame's move succeed". When
crowded or near the player that flickers or bounces, which produced running on the spot. Each soldier
now keeps a smoothed real velocity: legs move only when he really travels (start above 0.5 m/s, stop
below 0.35 m/s), and he faces his averaged direction. Run/Walk is still chosen by chase/patrol intent.
`tests/combat_test.cpp` gained a boxed-in check and a jitter check.

**Limitations** – the arms are a single baked pose: there are no separate finger or hand
animations for reloading (the whole rifle-and-arms unit moves, as before). When aiming, the
sleeves fill more of the lower screen than in modern games. The running-in-place case is covered by
the new rule and its tests; it has not been confirmed by a play session.
