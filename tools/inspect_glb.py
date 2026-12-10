import json
import struct
import sys
from pathlib import Path

path = Path(sys.argv[1])

with path.open("rb") as f:
    magic, version, total = struct.unpack(
        "<4sII", f.read(12)
    )

    if magic != b"glTF":
        raise RuntimeError("Invalid GLB file")

    length, chunk = struct.unpack("<II", f.read(8))

    if chunk != 0x4E4F534A:
        raise RuntimeError("Missing JSON chunk")

    data = json.loads(f.read(length))

print("=" * 60)
print("GLB MODEL INSPECTION")
print("=" * 60)

print("File:", path)
print("Version:", version)
print("Size:", round(total / 1024**2, 2), "MB")

nodes = data.get("nodes", [])
meshes = data.get("meshes", [])
materials = data.get("materials", [])
images = data.get("images", [])
accessors = data.get("accessors", [])

print("\n===== SUMMARY =====")
print("Nodes:", len(nodes))
print("Meshes:", len(meshes))
print("Materials:", len(materials))
print("Images:", len(images))

print("\n===== NODES =====")

for i, node in enumerate(nodes):
    print(
        f"[{i}] {node.get('name', 'Unnamed')}",
        "| Mesh:", node.get("mesh", "-"),
        "| Children:", node.get("children", []),
        "| Translation:", node.get("translation", [])
    )

print("\n===== MESHES =====")

for i, mesh in enumerate(meshes):
    vertices = 0
    triangles = 0
    used_materials = set()

    for primitive in mesh.get("primitives", []):
        position = primitive.get(
            "attributes", {}
        ).get("POSITION")

        count = 0

        if position is not None:
            count = accessors[position]["count"]
            vertices += count

        if primitive.get("mode", 4) == 4:
            if "indices" in primitive:
                triangles += accessors[
                    primitive["indices"]
                ]["count"] // 3
            else:
                triangles += count // 3

        used_materials.add(
            primitive.get("material", -1)
        )

    print(
        f"[{i}] {mesh.get('name', 'Unnamed')}",
        "| Vertices:", vertices,
        "| Triangles:", triangles,
        "| Materials:", sorted(used_materials)
    )

print("\n===== MATERIALS =====")

for i, material in enumerate(materials):
    print(
        f"[{i}] {material.get('name', 'Unnamed')}",
        "| Alpha:", material.get("alphaMode", "OPAQUE"),
        "| Double sided:", material.get("doubleSided", False)
    )

print("\n===== IMAGES =====")

for i, image in enumerate(images):
    print(
        f"[{i}] {image.get('name', 'Unnamed')}",
        "| Type:", image.get("mimeType", "Unknown"),
        "| Embedded:", "bufferView" in image,
        "| URI:", image.get("uri", "-")[:100]
    )

print("\n===== EXTENSIONS =====")
print(data.get("extensionsUsed", []))

print("\nInspection completed.")
