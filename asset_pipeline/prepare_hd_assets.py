#!/usr/bin/env python3
"""One command to rebuild every HD remaster asset on a new machine (Fedora or Windows).

    python3 asset_pipeline/prepare_hd_assets.py            (Fedora)
    py asset_pipeline\\prepare_hd_assets.py                  (Windows)

1. Downloads the Poly Haven CC0 PBR texture sets (fetch_materials.py).
2. Prepares the M1 Garand from ~/Downloads/Frontline-HD-Assets/weapons/ (prepare_weapon.py).
3. Downloads the CC0 first-person arms and poses them on the rifle (prepare_fp_arms.py).
4. Finds the downloaded Sketchfab CC-BY photogrammetry GLBs in
   ~/Downloads/Frontline-HD-Assets/manual/ and runs Blender in the background
   (optimize_model.py) to decimate, ground and re-export them into
   assets/models/world/<key>/model.glb.
Original downloads are never modified. Run from the repository root.
"""
import shutil, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
DOWNLOADS = Path.home() / "Downloads" / "Frontline-HD-Assets"

# game key -> (downloaded file, triangle budget, max texture size)
MODELS = {
    "villa_ruin":   ("unfinished_villa_ruin.glb", 90000, 2048),
    "forest_ruin":  ("forest_house_ruin.glb", 70000, 2048),
    "rubble_photo": ("rubble_pile_-_photoscan_optimized.glb", 25000, 2048),
}

def main():
    subprocess.run([sys.executable, "-I", str(HERE / "fetch_materials.py"),
                    "--downloads", str(DOWNLOADS),
                    "--game", str(ROOT / "assets" / "textures" / "hd")], check=False)

    blender = shutil.which("blender")
    if not blender:
        print("Blender not found on PATH: skipping model optimisation.")
        return
    for key, (name, budget, texture) in MODELS.items():
        source = DOWNLOADS / "manual" / name
        target = ROOT / "assets" / "models" / "world" / key
        if not source.exists():
            print(f"missing {source} (download it from the URL in ASSET_CREDITS.md)")
            continue
        target.mkdir(parents=True, exist_ok=True)
        subprocess.run([blender, "--background", "--factory-startup", "--python",
                        str(HERE / "optimize_model.py"), "--", str(source),
                        str(target / "model.glb"), str(budget), str(texture)], check=False)
        (target / "model.path").write_text("model.glb\n")
        print("prepared", key)

    # First-person + third-person M1 Garand (Sky_Hunter, CC BY 4.0).
    rifle = DOWNLOADS / "weapons" / "m1_garand__us_rifle_caliber_.30_m1.glb"
    if rifle.exists():
        view = ROOT / "assets" / "models" / "weapons" / "m1_garand_hd"
        third = ROOT / "assets" / "models" / "weapons" / "m1_garand_world"
        view.mkdir(parents=True, exist_ok=True); third.mkdir(parents=True, exist_ok=True)
        subprocess.run([blender, "--background", "--factory-startup", "--python",
                        str(HERE / "prepare_weapon.py"), "--", str(rifle),
                        str(view / "m1_garand_hd.glb"), str(third / "model.glb")], check=False)
        print("prepared M1 Garand (viewmodel + third person)")
    else:
        print(f"missing {rifle}: the game keeps its previous rifle")

    # First-person arms: CC0 "fps arms (rigged only)" by para (OpenGameArt).
    # Downloaded automatically, then posed on the rifle and baked by Blender.
    arms_dir = DOWNLOADS / "weapons" / "fps_arms"
    rig = arms_dir / "FPS ARMS RIG 1.blend"
    if not rig.exists():
        arms_dir.mkdir(parents=True, exist_ok=True)
        archive = arms_dir / "arms.7z"
        import urllib.request
        urllib.request.urlretrieve("https://opengameart.org/sites/default/files/fps%20arms.7z", archive)
        seven = shutil.which("7z") or shutil.which("7za")
        if seven:
            subprocess.run([seven, "x", "-y", f"-o{arms_dir}", str(archive)], check=False)
        else:
            print(f"extract {archive} into {arms_dir} (7-Zip not found)")
    viewmodel = ROOT / "assets" / "models" / "weapons" / "m1_garand_hd" / "m1_garand_hd.glb"
    if rig.exists() and viewmodel.exists():
        out = ROOT / "assets" / "models" / "weapons" / "fp_arms"
        out.mkdir(parents=True, exist_ok=True)
        subprocess.run([blender, "-b", str(rig), "--python", str(HERE / "prepare_fp_arms.py"), "--",
                        str(viewmodel), str(out / "arms.glb")], check=False, cwd=str(arms_dir))
        print("prepared first-person arms")

if __name__ == "__main__":
    main()
