# Assets

Only files that Frontline 1944 actually loads are committed here (see the `/assets` rules in
`.gitignore`). Licences and authors: [ASSET_CREDITS.md](../ASSET_CREDITS.md).

| Folder | Contents |
| --- | --- |
| `textures/hd/` | Poly Haven CC0 PBR sets (albedo, OpenGL normal, AO/roughness/metal) for the terrain and walls |
| `textures/maple_*` | Bark and leaf maps for the maple trees |
| `models/world/` | Village houses, church, fountain, ruins, rubble, crates, barrels (`model.path` names the file) |
| `models/vegetation/maple/` | Maple tree geometry |
| `models/weapons/` | HD M1 Garand (first person and third person) and posed first-person arms |
| `lowpolysoldier/`, `animations/` | Soldier mesh, texture and animation clips |
| `skybox/sky.hdr` | Equirectangular HDR sky (also used for lighting) |

Processed with the scripts in `asset_pipeline/`. Embedded textures were reduced to the size the game
uploads (2048 px, or 4096 px for models with few textures), so the reduction causes no visual change.
