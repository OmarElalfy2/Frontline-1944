"""Blender background script: pose the CC0 "fps arms" rig (para, OpenGameArt) on the
HD M1 Garand and bake it into a static first-person arms mesh.

Run:
  blender -b "<FPS ARMS RIG 1.blend>" --python asset_pipeline/prepare_fp_arms.py -- \
      <rifle m1_garand_hd.glb> <arms_out.glb> [preview.png]

How it works (all distances are in the rifle file's units; the rifle is 2.0 long):
 1. The rifle is imported (muzzle along Blender +Y, sights up +Z).
 2. The arms rig is scaled to real arm length and placed so its eye point sits
    where the game's first-person camera is relative to the rifle (hip carry).
 3. The IK hand controls are moved onto the pistol grip and the handguard and
    rotated so the palms wrap the wood; finger bones are curled into a grip.
 4. The pose is applied to the mesh (armature modifier baked), the upper arms
    receive an olive-drab sleeve material, and only the arms are exported.
Because the arms are stored in the rifle's own coordinates, the game draws them
with exactly the same transform as the rifle, so the hands can never drift.
"""
import bpy, sys, math, json
from mathutils import Vector, Matrix, Euler

argv = sys.argv[sys.argv.index("--") + 1:]
rifle_path, out_path = argv[0], argv[1]
preview = argv[2] if len(argv) > 2 else None

# ------------------------------------------------------------------ tunables
# Game camera relative to the rifle in idle carry (see WeaponPose/ImportedWeapon),
# converted to Blender rifle coordinates (x right, y towards the muzzle, z up).
CAMERA = Vector((-0.388, -1.288, 0.356))
ARM_LENGTH = 1.45               # shoulder-to-wrist, rifle units (viewmodel arms are
                                # stretched ~20%, as in most FPS games)
# The rig's eye is put this far from the game camera: shoulders a little
# behind and below the eye, so the open shoulder ends are never in view.
RIG_OFFSET = Vector((0.2, -0.15, -0.18))
RIGHT_WRIST = Vector((0.05, -0.72, 0.045))    # behind the top of the pistol grip
LEFT_WRIST = Vector((-0.06, -0.12, -0.07))     # under the stock, just ahead of the receiver
# Hand orientation: direction the hand bone points (wrist -> knuckles) and the
# direction the palm faces, both in rifle coordinates.
RIGHT_FINGERS = (-0.05, 0.70, -0.71)   # down/forward along the slanted pistol grip
RIGHT_PALM = (-1.0, 0.0, 0.0)          # palm against the right side of the grip
LEFT_FINGERS = (0.35, 0.85, 0.35)      # forward and around the far side of the stock
LEFT_PALM = (0.25, 0.0, 1.0)           # palm up, cradling the wood
PALM_AXIS = "X"                        # bone axis that is the palm normal in this rig
PALM_SIGN = 1.0
FINGER_CURL_R = 58.0                          # degrees per joint
FINGER_CURL_L = 55.0
THUMB_CURL = 25.0
for kv in argv[3:]:                           # NAME=value overrides for iteration
    k, v = kv.split("=")
    val = eval(v, {"Vector": Vector})
    globals()[k] = Vector(val) if isinstance(val, tuple) and k in ("CAMERA", "RIG_OFFSET", "RIGHT_WRIST", "LEFT_WRIST") else val

scene = bpy.context.scene
arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
body = next(o for o in bpy.data.objects if o.type == "MESH")
rig_cam = next((o for o in bpy.data.objects if o.type == "CAMERA"), None)
eye = rig_cam.matrix_world.translation.copy() if rig_cam else Vector((0, 0, 1.19))

# ---- scale + place the rig: eye -> CAMERA, rig forward (-Y) -> rifle forward (+Y)
b = arm.data.bones
chain = (b["upper_arm.R"].tail_local - b["upper_arm.R"].head_local).length + \
        (b["forearm.R"].tail_local - b["forearm.R"].head_local).length
scale = ARM_LENGTH / chain
# Which way does the rig face? From the shoulders towards the hands (rest pose).
mw = arm.matrix_world
shoulders = (mw @ b["upper_arm.R"].head_local + mw @ b["upper_arm.L"].head_local) / 2
hands = (mw @ b["hand.R"].head_local + mw @ b["hand.L"].head_local) / 2
facing = Vector((hands.x - shoulders.x, hands.y - shoulders.y, 0)).normalized()
turn = math.atan2(1.0, 0.0) - math.atan2(facing.y, facing.x)      # rotate facing onto +Y
place = Matrix.Translation(CAMERA + RIG_OFFSET) @ Matrix.Rotation(turn, 4, "Z") @ Matrix.Scale(scale, 4) @ Matrix.Translation(-eye)
arm.matrix_world = place @ arm.matrix_world
bpy.context.view_layer.update()
r = arm.matrix_world @ b["upper_arm.R"].head_local; l = arm.matrix_world @ b["upper_arm.L"].head_local
print("SIDES right shoulder x", round(r.x, 3), "left shoulder x", round(l.x, 3))

# ---- import the rifle for alignment and preview
before = set(bpy.data.objects)
bpy.ops.import_scene.gltf(filepath=rifle_path)
rifle_objs = [o for o in bpy.data.objects if o not in before]

# ---- IK only bends the upper arm and forearm; shoulders stay where they are.
for side in ("R", "L"):
    for c in arm.pose.bones["forearm." + side].constraints:
        if c.type == "IK":
            print("IK", side, "target", c.subtarget, "chain was", c.chain_count, "pole", c.pole_subtarget)
            c.chain_count = 2

# ---- move the IK controls (pose-space matrices)
def oriented(fingers, palm):
    """Rotation whose bone Y axis points along `fingers` and whose palm axis faces `palm`."""
    y = Vector(fingers).normalized()
    p = Vector(palm); p = (p - y * p.dot(y)).normalized() * PALM_SIGN
    if PALM_AXIS == "X":
        x = p; z = x.cross(y)
    else:
        z = p; x = y.cross(z)
    m = Matrix((x, y, z)).transposed()
    return m.to_4x4()

def set_control(name, world_pos, fingers, palm):
    """Place an IK hand control. The control and the hand share orientation."""
    pb = arm.pose.bones[name]
    hand = arm.pose.bones[name.replace(".control", "")]
    # Offset between control and hand rest orientations (usually identity).
    offset = pb.bone.matrix_local.to_3x3().inverted() @ hand.bone.matrix_local.to_3x3()
    world = Matrix.Translation(world_pos) @ (oriented(fingers, palm).to_3x3() @ offset.inverted()).to_4x4()
    pb.matrix = arm.matrix_world.inverted() @ world
    bpy.context.view_layer.update()

set_control("hand.R.control", RIGHT_WRIST, RIGHT_FINGERS, RIGHT_PALM)
set_control("hand.L.control", LEFT_WRIST, LEFT_FINGERS, LEFT_PALM)

# ---- curl the fingers (the .02/.03 joints copy the .01 rotation in this rig)
for side, curl in (("R", FINGER_CURL_R), ("L", FINGER_CURL_L)):
    for f in ("index", "middle", "ring", "pinky"):
        for j in ("01", "02", "03"):
            n = f"f_{f}.{j}.{side}"
            if n in arm.pose.bones and not arm.pose.bones[n].constraints:
                arm.pose.bones[n].rotation_mode = "XYZ"
                arm.pose.bones[n].rotation_euler = (math.radians(curl), 0, 0)
    for j in ("02",):
        n = f"thumb.{j}.{side}"
        arm.pose.bones[n].rotation_mode = "XYZ"
        arm.pose.bones[n].rotation_euler = (math.radians(THUMB_CURL), 0, 0)
bpy.context.view_layer.update()

# Report where the chain ended up (helps when tuning the constants above).
for n in ("upper_arm.R", "forearm.R", "hand.R", "upper_arm.L", "forearm.L", "hand.L"):
    pb = arm.pose.bones[n]
    print("BONE_WORLD", n, tuple(round(x, 3) for x in (arm.matrix_world @ pb.head)), tuple(round(x, 3) for x in (arm.matrix_world @ pb.tail)))
print("BODY_HIDE", body.hide_render, body.hide_get(), [c.name for c in body.users_collection])

# ---- bake the pose, add sleeves, export only the arms
bpy.ops.object.select_all(action="DESELECT")
body.select_set(True); bpy.context.view_layer.objects.active = body
for m in list(body.modifiers):
    if m.type == "ARMATURE":
        bpy.ops.object.modifier_apply(modifier=m.name)
world_matrix = body.matrix_world.copy()
body.parent = None
body.matrix_world = world_matrix
for coll in list(body.users_collection):
    coll.objects.unlink(body)
scene.collection.objects.link(body)
body.hide_render = False; body.is_holdout = False; body.visible_camera = True
bpy.context.view_layer.objects.active = body; body.select_set(True)
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)

# Skin: convert the old diffuse-only material into a principled material with
# the same texture, so the glTF export carries a sensible roughness.
skin = body.data.materials[0]
image = next((n.image for n in skin.node_tree.nodes if n.type == "TEX_IMAGE"), None)
skin.node_tree.nodes.clear()
out = skin.node_tree.nodes.new("ShaderNodeOutputMaterial")
pbsdf = skin.node_tree.nodes.new("ShaderNodeBsdfPrincipled")
pbsdf.inputs["Roughness"].default_value = 0.55
skin.node_tree.links.new(pbsdf.outputs[0], out.inputs[0])
if image:
    # Warm the very pale source texture a little (baked into the pixels so the
    # glTF export needs no extra shader nodes).
    import numpy as np
    image.reload()                      # make sure the pixels are in memory
    w, h = image.size
    px = np.array(image.pixels[:]).reshape(-1, 4)
    px[:, :3] *= (0.90, 0.78, 0.68)
    warm = bpy.data.images.new("skin_warm", w, h)
    warm.pixels.foreach_set(px.ravel().astype(np.float32))
    warm.update()
    image = warm
    tex = skin.node_tree.nodes.new("ShaderNodeTexImage"); tex.image = image
    skin.node_tree.links.new(tex.outputs[0], pbsdf.inputs["Base Color"])
skin.blend_method = "OPAQUE"

# M1941 field-jacket sleeves: everything except the hands is olive-drab wool,
# so only the hands and wrists are bare skin.
sleeve = bpy.data.materials.new("OD_Sleeve"); sleeve.use_nodes = True
bsdf = sleeve.node_tree.nodes["Principled BSDF"]
bsdf.inputs["Base Color"].default_value = (0.060, 0.056, 0.032, 1); bsdf.inputs["Roughness"].default_value = 0.95
body.data.materials.append(sleeve)
idx = len(body.data.materials) - 1
groups = {g.index: g.name for g in body.vertex_groups}
HAND_GROUPS = ("hand", "palm", "f_", "thumb")
def hand_weight(v):
    return sum(g.weight for g in v.groups if any(k in groups[g.group] for k in HAND_GROUPS))
for poly in body.data.polygons:
    if sum(hand_weight(body.data.vertices[i]) for i in poly.vertices) / len(poly.vertices) < 0.35:
        poly.material_index = idx

# ---- preview from the game camera
if preview:
    for coll in bpy.data.collections:
        coll.hide_render = False
    def unexclude(layer):
        layer.exclude = False; layer.hide_viewport = False
        for child in layer.children: unexclude(child)
    unexclude(bpy.context.view_layer.layer_collection)
    body.hide_render = False
    cam = bpy.data.objects.new("gamecam", bpy.data.cameras.new("gamecam"))
    scene.collection.objects.link(cam)
    cam.data.sensor_fit = "VERTICAL"
    cam.data.angle = math.radians(54.0)
    cam.data.clip_start = 0.02
    cam.location = CAMERA
    cam.rotation_euler = (math.radians(90), 0, 0)     # look along +Y
    scene.camera = cam
    for o in bpy.data.objects:
        if o.type == "LIGHT":
            o.data.energy = 3 if o.data.type == "SUN" else o.data.energy
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy = 2.5; sun.rotation_euler = (0.9, 0.2, 0.6); scene.collection.objects.link(sun)
    w = bpy.data.worlds.new("w"); w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (0.55, 0.62, 0.7, 1)
    w.node_tree.nodes["Background"].inputs[1].default_value = 0.45; scene.world = w
    scene.render.engine = "CYCLES"; scene.cycles.samples = 16
    scene.render.resolution_x, scene.render.resolution_y = 1280, 720
    scene.render.resolution_percentage = 100
    scene.render.filepath = preview
    bpy.ops.render.render(write_still=True)
    # Close-ups from the right and the left side of the rifle.
    for tag, location, rotation in (("right", (1.1, -0.35, 0.0), (90, 0, 90)),
                                    ("left", (-1.1, -0.35, 0.0), (90, 0, -90)),
                                    ("below", (0.0, -0.35, -1.1), (0, 0, 0))):
        cam.location = location
        cam.rotation_euler = tuple(math.radians(a) for a in rotation)
        if tag == "below":
            cam.rotation_euler = (math.radians(180), 0, 0)
        cam.data.type = "ORTHO"; cam.data.ortho_scale = 1.3
        scene.render.filepath = preview.replace(".png", "_" + tag + ".png")
        bpy.ops.render.render(write_still=True)
    cam.data.type = "PERSP"

for o in rifle_objs + [arm] + [o for o in bpy.data.objects if o.type in ("CAMERA", "LIGHT")]:
    bpy.data.objects.remove(o, do_unlink=True)
bpy.ops.object.select_all(action="DESELECT"); body.select_set(True)
bpy.ops.export_scene.gltf(filepath=out_path, export_format="GLB", use_selection=True,
                          export_image_format="JPEG", export_apply=True)
print("ARMS_REPORT " + json.dumps({"scale": scale, "triangles": sum(len(p.vertices) - 2 for p in body.data.polygons)}))
