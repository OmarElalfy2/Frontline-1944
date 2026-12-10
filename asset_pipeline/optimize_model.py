"""Blender background script: turn a downloaded (photogrammetry) GLB into a game-ready GLB.

Run:  blender --background --factory-startup --python asset_pipeline/optimize_model.py -- \
          <input.glb> <output.glb> <target_triangles> [max_texture_size]

Steps: import -> apply transforms -> report/validate geometry -> decimate to a
per-asset triangle budget (UVs are kept by the collapse decimator) -> recentre on X/Z
and put the lowest point on the ground -> shrink oversized textures -> export GLB.
"""
import bpy, sys, json, mathutils

argv = sys.argv[sys.argv.index("--") + 1:]
src, dst, budget = argv[0], argv[1], int(argv[2])
max_tex = int(argv[3]) if len(argv) > 3 else 2048

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=src)

meshes = [o for o in bpy.context.scene.objects if o.type == "MESH"]
bpy.ops.object.select_all(action="DESELECT")
for o in bpy.context.scene.objects:
    o.select_set(True)
bpy.context.view_layer.objects.active = meshes[0]
# Bake parent/child transforms into the vertices so the engine sees one space.
bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM")
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)

def tri_count(objs):
    total = 0
    for o in objs:
        for p in o.data.polygons:
            total += len(p.vertices) - 2
    return total

before = tri_count(meshes)
ratio = min(1.0, budget / max(before, 1))
if ratio < 0.999:
    for o in meshes:
        mod = o.modifiers.new("decimate", "DECIMATE")
        mod.decimate_type = "COLLAPSE"
        mod.ratio = ratio
        mod.use_collapse_triangulate = True
        bpy.context.view_layer.objects.active = o
        bpy.ops.object.modifier_apply(modifier=mod.name)
after = tri_count(meshes)

# Ground the asset: centre X/Y (Blender's ground plane), lowest Z at 0.
lo = mathutils.Vector((1e9, 1e9, 1e9)); hi = -lo
for o in meshes:
    for v in o.data.vertices:
        w = o.matrix_world @ v.co
        lo = mathutils.Vector(map(min, lo, w)); hi = mathutils.Vector(map(max, hi, w))
offset = mathutils.Vector((-(lo.x + hi.x) / 2, -(lo.y + hi.y) / 2, -lo.z))
for o in meshes:
    o.data.transform(mathutils.Matrix.Translation(offset))

missing = 0
for img in bpy.data.images:
    if img.size[0] == 0:
        missing += 1
        continue
    w, h = img.size
    if max(w, h) > max_tex:
        s = max_tex / max(w, h)
        img.scale(max(1, int(w * s)), max(1, int(h * s)))

bpy.ops.export_scene.gltf(filepath=dst, export_format="GLB", export_image_format="JPEG",
                          export_jpeg_quality=88, export_apply=True)
print("ASSET_REPORT " + json.dumps({"src": src, "dst": dst, "triangles_before": before,
      "triangles_after": after, "size_m": list(hi - lo), "images": len(bpy.data.images),
      "missing_images": missing}))
