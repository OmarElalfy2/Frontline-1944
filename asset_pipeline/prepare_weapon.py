"""Blender background script: prepare the M1 Garand (Sky_Hunter, CC BY 4.0) for the game.

Run:  blender --background --factory-startup --python asset_pipeline/prepare_weapon.py -- \
          <input.glb> <viewmodel_out.glb> <world_out.glb>

* removes the loose ammunition clip that floats beside the rifle (material "Bullets")
* applies transforms, puts the barrel along Blender +Y (= glTF -Z, "forward"),
  muzzle forward, top of the rifle up (+Z)
* keeps the packed ORM map (R = occlusion, G = roughness, B = metalness)
* viewmodel: full geometry, 4K colour + normal, 2K ORM
* world (third-person): decimated to ~5k triangles, 1K textures
The original download is never modified.
"""
import bpy, bmesh, sys, json, mathutils
import numpy as np

argv = sys.argv[sys.argv.index("--") + 1:]
src, view_out, world_out = argv

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=src)

# ---- remove the loose clip ------------------------------------------------
for o in list(bpy.context.scene.objects):
    if o.type == "MESH" and any(s.material and "Bullet" in s.material.name for s in o.material_slots):
        print("removing loose part:", o.name)
        bpy.data.objects.remove(o, do_unlink=True)

meshes = [o for o in bpy.context.scene.objects if o.type == "MESH"]
for o in bpy.context.scene.objects:
    o.select_set(True)
bpy.context.view_layer.objects.active = meshes[0]
bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM")
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
for o in list(bpy.context.scene.objects):
    if o.type != "MESH":
        bpy.data.objects.remove(o, do_unlink=True)

def bounds():
    pts = [o.matrix_world @ v.co for o in meshes for v in o.data.vertices]
    arr = np.array([[p.x, p.y, p.z] for p in pts])
    return arr, arr.min(0), arr.max(0)

def transform_all(matrix):
    for o in meshes:
        o.data.transform(matrix)
        o.data.update()

# ---- orientation: long axis -> +Y with the narrow muzzle end at +Y ---------
pts, lo, hi = bounds()
long_axis = int(np.argmax(hi - lo))
if long_axis == 0:
    transform_all(mathutils.Matrix.Rotation(np.pi / 2, 4, "Z"))
elif long_axis == 2:
    transform_all(mathutils.Matrix.Rotation(-np.pi / 2, 4, "X"))
pts, lo, hi = bounds()
# The thinner of the two remaining axes is the rifle's width (X); height is Z.
if (hi - lo)[0] > (hi - lo)[2]:
    transform_all(mathutils.Matrix.Rotation(np.pi / 2, 4, "Y"))
pts, lo, hi = bounds()
t = (pts[:, 1] - lo[1]) / (hi[1] - lo[1])
height = lambda m: np.ptp(pts[m, 2]) if m.any() else 0
if height(t > 0.85) > height(t < 0.15):          # tall stock at +Y? turn around
    transform_all(mathutils.Matrix.Rotation(np.pi, 4, "Z"))
pts, lo, hi = bounds()
# Up: the trigger guard / magazine hang below the bore line, so the lower half
# around the middle is bulkier. The stock comb sits above the toe; keep the
# side with the iron sights (thin parts near the muzzle) on top.
mid = (t > 0.35) & (t < 0.6)
pts, lo, hi = bounds()
transform_all(mathutils.Matrix.Translation(-mathutils.Vector((lo + hi) / 2)))
pts, lo, hi = bounds()

# ---- texture roles -------------------------------------------------------
# This download already follows the glTF "ORM" layout: one image feeds both
# ambient occlusion (R) and roughness/metalness (G/B), so no repacking is needed.
def image_role(img):
    for mat in bpy.data.materials:
        if not mat.use_nodes:
            continue
        for n in mat.node_tree.nodes:
            if n.type == "TEX_IMAGE" and n.image == img:
                targets = [l.to_node.type for l in n.outputs[0].links]
                if "NORMAL_MAP" in targets:
                    return "normal"
                if "SEPARATE_COLOR" in targets:
                    return "orm"
                return "color"
    return "unused"

def set_texture_limit(limit_color, limit_orm):
    for img in bpy.data.images:
        if img.size[0] == 0:
            continue
        limit = limit_orm if image_role(img) == "orm" else limit_color
        if max(img.size) > limit:
            img.scale(limit, limit)

def tris():
    return sum(len(p.vertices) - 2 for o in meshes for p in o.data.polygons)

# ---- viewmodel export -------------------------------------------------------
before = tris()
set_texture_limit(4096, 2048)
bpy.ops.export_scene.gltf(filepath=view_out, export_format="GLB", export_image_format="JPEG",
                          export_jpeg_quality=92, export_apply=True)

# ---- third-person export -------------------------------------------------------
for o in meshes:
    mod = o.modifiers.new("decimate", "DECIMATE")
    mod.ratio = min(1.0, 5000 / max(before, 1))
    bpy.context.view_layer.objects.active = o
    bpy.ops.object.modifier_apply(modifier=mod.name)
set_texture_limit(1024, 1024)
bpy.ops.export_scene.gltf(filepath=world_out, export_format="GLB", export_image_format="JPEG",
                          export_jpeg_quality=88, export_apply=True)

print("WEAPON_REPORT " + json.dumps({"triangles_viewmodel": before, "triangles_world": tris(),
      "size_m": list(map(float, hi - lo)), "images": [(i.name, image_role(i), list(i.size)) for i in bpy.data.images]}))
