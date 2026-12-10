# Executed by Blender only for original-format downloads.
import bpy,sys
from pathlib import Path
src,dst=map(Path,sys.argv[sys.argv.index('--')+1:])
bpy.ops.wm.read_factory_settings(use_empty=True)
if src.suffix.lower()=='.blend':bpy.ops.wm.open_mainfile(filepath=str(src),load_ui=False,use_scripts=False)
elif src.suffix.lower()=='.fbx':bpy.ops.import_scene.fbx(filepath=str(src),use_image_search=True)
elif src.suffix.lower()=='.obj':bpy.ops.wm.obj_import(filepath=str(src))
else:raise ValueError(src)
if not any(o.type=='MESH' for o in bpy.context.scene.objects):raise RuntimeError('No meshes imported')
# Export existing materials and textures, without baking or inventing missing maps.
bpy.ops.export_scene.gltf(filepath=str(dst),export_format='GLB',export_yup=True)
