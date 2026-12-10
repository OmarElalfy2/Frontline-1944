
## Environment Textures

Provider: Poly Haven
License: CC0 1.0 Universal
Resolution: 2048x2048
Maps: Diffuse, Normal (OpenGL), Roughness

| Material | Source |
|---|---|
| Ground | https://polyhaven.com/a/cobblestone_floor_08 |
| Stone Wall | https://polyhaven.com/a/stone_wall_03 |
| Roof | https://polyhaven.com/a/clay_roof_tiles |
| Plaster | https://polyhaven.com/a/worn_plaster_wall |


Wood: https://polyhaven.com/a/weathered_planks (CC0)

grass: https://polyhaven.com/a/leafy_grass (CC0)

bark: https://polyhaven.com/a/bark_brown_01 (CC0)

## Imported world models

- French House WW2 — Thomas Visonà; https://sketchfab.com/3d-models/french-house-ww2-b79fc74625354c2c8b693ae3b5645cf0; CC BY (verify exact license version before publishing). Imported, scaled and rendered with alpha cutout where needed.

- Old French house low poly — Valerij Dančenko; https://sketchfab.com/3d-models/old-french-house-low-poly-4209fe28889942c8bbb9a4c0a9ffee20; CC BY (verify exact license version before publishing). Imported, scaled and rendered with alpha cutout where needed.

- Church — Tiago Lopes; https://sketchfab.com/3d-models/church-867a847b67364484bf44912e1af190af; CC BY (verify exact license version before publishing). Imported, scaled and rendered with alpha cutout where needed.

- Fountain | Low Poly Stone Fountain — Model Wala; https://sketchfab.com/3d-models/fountain-low-poly-stone-fountain-93aff8db39e84a788723ce5d891120c1; CC BY (verify exact license version before publishing). Imported, scaled and rendered with alpha cutout where needed.

- Dirty stones pile — matousekfoto; https://sketchfab.com/3d-models/dirty-stones-pile-893e64e62f414b439672a8770dd2869d; CC BY (verify exact license version before publishing). Imported, scaled and rendered with alpha cutout where needed.

- wooden_military_crate — Poly Haven; https://polyhaven.com/a/wooden_military_crate; CC0. Scaled for game placement.

- wooden_barrels_01 — Poly Haven; https://polyhaven.com/a/wooden_barrels_01; CC0. Scaled for game placement.

## First-person rifle
- Model: M1 Garand by CG_Soup.
- Source: https://sketchfab.com/3d-models/m1-garand-4dac51f2da3642d1b66838eac3126cdd
- The GLB identifies the license as [Creative Commons Attribution 4.0](https://creativecommons.org/licenses/by/4.0/).
- Changes: imported, reoriented and rescaled for first-person rendering. The detached display clip and eight loose cartridges are filtered at draw-mesh import.

## Soldier and first-person hands

The existing LowpolySoldier FBX and texture are from **Rigged Lowpoly WW2 Soldier** by **nisu**, released under CC0. The game skins the body and helmet, poses the original skeleton, and uses its forearms and hands for the first-person rifle. The source has no animation clips. [Asset and license](https://opengameart.org/content/rigged-lowpoly-ww2-soldier)

The third-person rifle silhouette, procedural rig motions, HUD lettering and synthesized sound effects were created for this project.

## HD Remaster assets (added in the final release)

### PBR texture sets — Poly Haven, CC0 1.0 (no attribution required)

Downloaded through the official Poly Haven API by `asset_pipeline/fetch_materials.py`
(albedo, OpenGL normal, packed AO/roughness/metal "ARM" maps). Unmodified; stored in
`assets/textures/hd/<name>/`.

| Game name | Poly Haven asset | Resolution | Used for |
|---|---|---|---|
| cobblestone | https://polyhaven.com/a/cobblestone_pavement | 4K | square and streets (terrain layer 0) |
| dirt | https://polyhaven.com/a/dirt_aerial_02 | 2K | packed-earth terrain layer |
| grass_rock | https://polyhaven.com/a/aerial_grass_rock | 2K | outskirts terrain layer, grass |
| brick_gravel | https://polyhaven.com/a/brick_gravel | 2K | rubble/gravel terrain layer |
| stone_wall | https://polyhaven.com/a/old_stone_wall_02 | 2K | perimeter walls, stone props |
| plaster_damaged | https://polyhaven.com/a/damaged_plaster | 2K | plaster surfaces |
| roof_tiles | https://polyhaven.com/a/roof_tiles_14 | 2K | procedural roofs |
| planks | https://polyhaven.com/a/weathered_planks | 2K | wooden props |
| plaster_brick, broken_wall, mud, rust | rough_plaster_brick_02, broken_wall, brown_mud_leaves_01, rusty_metal_02 | 2K | downloaded for future use (not referenced yet) |

### Photogrammetry models — Sketchfab, CC BY 4.0 (attribution required)

Processed with Blender 5.2 by `asset_pipeline/optimize_model.py` (transforms applied,
collapse-decimated, grounded and centred, textures limited to 2048 px, re-exported as GLB).
Originals are kept unmodified in `~/Downloads/Frontline-HD-Assets/manual/`.

| Game key | Title — author | Source | Modification |
|---|---|---|---|
| villa_ruin | Unfinished villa ruin — axonite | https://sketchfab.com/3d-models/unfinished-villa-ruin-cf29e727c57c4a8eb8e033a584a34df6 | 659,352 → 89,994 triangles |
| forest_ruin | Forest house ruin — matousekfoto | https://sketchfab.com/3d-models/forest-house-ruin-d19549af2c6c45638cedaa70f805414b | 990,000 → 69,994 triangles |
| rubble_photo | Rubble Pile - Photoscan (Optimized) — GameDev Nick | https://sketchfab.com/3d-models/rubble-pile-photoscan-optimized-5986d1487d9443b883d67b121c2c903c | 60,545 → 24,998 triangles |

License text: https://creativecommons.org/licenses/by/4.0/ — the license version for the
earlier Sketchfab models above (French House WW2, Old French house, Church, Fountain, Dirty
stones pile) was confirmed from the GLB metadata as CC BY 4.0.

### HDR sky
The existing `assets/skybox/sky.hdr` is unchanged. The sun direction is now detected from it
automatically. Two extra CC0 Poly Haven HDRIs (wasteland_clouds_puresky, cloud_layers) were
downloaded and can be tried with `--sky <file>`; they are not used by default.

### Created for this project
Particle shapes (smoke, fire, embers, dust, sparks), the muzzle-flash star-burst, terrain
blending, procedural wood/steel rifle shading and the woven fabric detail are generated in
shaders; no external images are used for them.

## HD M1 Garand (final weapon upgrade)

- Model: **M1 Garand (US Rifle, Caliber .30, M1)** by **Sky_Hunter** —
  https://sketchfab.com/3d-models/m1-garand-us-rifle-caliber-30-m1-1be4bb0f8c05423abdccb50b779de6e6 —
  license **CC BY 4.0** (https://creativecommons.org/licenses/by/4.0/), read from the GLB metadata.
- Changes (`asset_pipeline/prepare_weapon.py`, Blender 5.2 background mode): the loose ammunition
  clip beside the rifle was removed; transforms applied; rotated so the muzzle points along -Z and
  the sights up; centred. Viewmodel copy keeps all 17,518 triangles with 4K colour and normal maps
  and a 2K packed occlusion/roughness/metal map. The third-person copy is decimated to 5,000 triangles
  with 1K maps. The original download is unchanged.
- Used for: the first-person rifle (`assets/models/weapons/m1_garand_hd/`) and the rifles carried by AI
  soldiers and the remote LAN player (`assets/models/weapons/m1_garand_world/`).
- Evaluated but not used: *Realistic M1 Garand* by Raymond (CC BY 4.0; flatter wood texture and
  several loose parts) and *M1 Garand + Attachments* by ugangstaa (CC BY 4.0; untextured).
- The previous M1 Garand by CG_Soup (above) is still supported as a fallback if the HD folder is absent.

## First-person arms

- **fps arms (rigged only)** by **para** — https://opengameart.org/content/fps-arms-rigged-only —
  license **CC0** (public domain; credit given as a courtesy).
- Changes (`asset_pipeline/prepare_fp_arms.py`, Blender 5.2 background mode): the rig was scaled and
  placed at the game's first-person camera, its IK hands were posed on the HD M1 Garand (right hand on
  the pistol grip, left hand under the stock ahead of the receiver), the fingers were curled into a
  grip, and the pose was baked into a static mesh. Arms are covered by olive-drab M1941-style sleeves,
  only the hands stay bare, and the skin texture was warmed slightly. The download is kept unchanged in
  `~/Downloads/Frontline-HD-Assets/weapons/fps_arms/`.
- The earlier first-person hands taken from the low-poly soldier rig are now only a fallback.
