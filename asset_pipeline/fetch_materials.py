#!/usr/bin/env python3
"""Download complete Poly Haven (CC0) PBR texture sets for Frontline 1944.

Raw downloads go to  <downloads>/materials/<id>/  (kept separate from the game).
Game-ready copies go to  assets/textures/hd/<short_name>/  with fixed names:
    albedo.jpg  normal.jpg (OpenGL convention)  arm.jpg (R=AO, G=roughness, B=metal)
Usage:  python3 asset_pipeline/fetch_materials.py [--downloads DIR]
"""
import argparse, json, os, shutil, sys, urllib.request
from pathlib import Path

# short name -> (Poly Haven id, resolution).  4k only for close-up ground surfaces.
MATERIALS = {
    "cobblestone":    ("cobblestone_pavement", "4k"),
    "plaster_damaged":("damaged_plaster", "2k"),
    "stone_wall":     ("old_stone_wall_02", "2k"),
    "plaster_brick":  ("rough_plaster_brick_02", "2k"),
    "brick_gravel":   ("brick_gravel", "2k"),
    "dirt":           ("dirt_aerial_02", "2k"),
    "grass_rock":     ("aerial_grass_rock", "2k"),
    "broken_wall":    ("broken_wall", "2k"),
    "mud":            ("brown_mud_leaves_01", "2k"),
    "planks":         ("weathered_planks", "2k"),
    "rust":           ("rusty_metal_02", "2k"),
    "roof_tiles":     ("roof_tiles_14", "2k"),
}
MAPS = {"albedo": "Diffuse", "normal": "nor_gl", "arm": "arm"}
UA = {"User-Agent": "frontline1944-asset-pipeline"}

def get_json(url):
    with urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=30) as r:
        return json.load(r)

def download(url, dest):
    if dest.exists() and dest.stat().st_size > 0:
        return
    tmp = dest.with_suffix(dest.suffix + ".part")
    with urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=120) as r, open(tmp, "wb") as f:
        shutil.copyfileobj(r, f)
    tmp.rename(dest)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--downloads", default=str(Path.home() / "Downloads" / "Frontline-HD-Assets"))
    ap.add_argument("--game", default="assets/textures/hd")
    args = ap.parse_args()
    report = {}
    for short, (pid, res) in MATERIALS.items():
        try:
            files = get_json(f"https://api.polyhaven.com/files/{pid}")
            raw = Path(args.downloads) / "materials" / pid
            out = Path(args.game) / short
            raw.mkdir(parents=True, exist_ok=True); out.mkdir(parents=True, exist_ok=True)
            for role, key in MAPS.items():
                entry = files[key][res]["jpg"]
                src = raw / Path(entry["url"]).name
                download(entry["url"], src)
                shutil.copyfile(src, out / f"{role}.jpg")
            report[short] = {"id": pid, "resolution": res, "license": "CC0",
                             "source": f"https://polyhaven.com/a/{pid}", "status": "ok"}
            print("ok  ", short, pid, res)
        except Exception as e:  # keep going; the game falls back to older textures
            report[short] = {"id": pid, "status": f"failed: {e}"}
            print("FAIL", short, pid, e, file=sys.stderr)
    Path(args.game, "materials.json").write_text(json.dumps(report, indent=2))

if __name__ == "__main__":
    main()
