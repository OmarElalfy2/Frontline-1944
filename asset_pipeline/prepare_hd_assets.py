#!/usr/bin/env python3
"""One command to rebuild every HD remaster asset on a new machine (Fedora or Windows).

    python3 asset_pipeline/prepare_hd_assets.py            (Fedora)
    py asset_pipeline\\prepare_hd_assets.py                  (Windows)

1. Downloads the Poly Haven CC0 PBR texture sets (fetch_materials.py).
2. Finds the downloaded Sketchfab CC-BY photogrammetry GLBs in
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

if __name__ == "__main__":
    main()
