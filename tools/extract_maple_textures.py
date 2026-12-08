import io
import json
import struct
from pathlib import Path
from PIL import Image

path = Path(
    "assets/models/vegetation/maple/maple_pack.glb"
)

with path.open("rb") as f:
    magic, version, total = struct.unpack("<4sII", f.read(12))

    if magic != b"glTF" or version != 2:
        raise RuntimeError("Expected a GLB version 2 file")

    length, kind = struct.unpack("<II", f.read(8))

    if kind != 0x4E4F534A:
        raise RuntimeError("Missing JSON chunk")

    data = json.loads(f.read(length))

    length, kind = struct.unpack("<II", f.read(8))

    if kind != 0x004E4942:
        raise RuntimeError("Missing binary chunk")

    binary = f.read(length)

out = Path("assets/textures")
out.mkdir(parents=True, exist_ok=True)

def get_image(info):
    if info.get("texCoord", 0) != 0:
        raise RuntimeError("Unsupported UV channel")

    if "KHR_texture_transform" in info.get("extensions", {}):
        raise RuntimeError("Texture transformation requires inspection")

    texture = data["textures"][info["index"]]
    image = data["images"][texture["source"]]
    view = data["bufferViews"][image["bufferView"]]

    start = view.get("byteOffset", 0)
    end = start + view["byteLength"]

    return Image.open(
        io.BytesIO(binary[start:end])
    ).copy()

generated = {}

for material_name, prefix in [
    ("Bark_Mat", "maple_bark"),
    ("Cluster_Mat", "maple_leaf")
]:
    material = next(
        m for m in data["materials"]
        if m.get("name") == material_name
    )

    pbr = material.get("pbrMetallicRoughness", {})

    # Original color and opacity
    diffuse = get_image(
        pbr["baseColorTexture"]
    ).convert("RGBA")

    factor = pbr.get("baseColorFactor", [1, 1, 1, 1])

    channels = [
        channel.point(
            lambda value, k=k: round(value * k)
        )
        for channel, k in zip(diffuse.split(), factor)
    ]

    diffuse = Image.merge("RGBA", channels)

    if material.get("alphaMode", "OPAQUE") == "OPAQUE":
        diffuse.putalpha(255)

    if prefix == "maple_leaf":
        alpha_range = diffuse.getchannel("A").getextrema()

        print("Foliage alpha range:", alpha_range)

        if alpha_range[0] >= 90 or alpha_range[1] <= 90:
            raise RuntimeError(
                "Foliage alpha mask requires inspection"
            )

    generated[prefix + ".png"] = diffuse

    # Normal map
    if "normalTexture" in material:
        normal = get_image(
            material["normalTexture"]
        ).convert("RGB")
    else:
        normal = Image.new(
            "RGB", diffuse.size, (128, 128, 255)
        )

    generated[prefix + "_normal.png"] = normal

    # glTF stores roughness in the green channel.
    roughness_factor = pbr.get("roughnessFactor", 1.0)

    roughness_info = pbr.get("metallicRoughnessTexture")

    if roughness_info and roughness_info.get("texCoord", 0) == 0:
        roughness = get_image(
            roughness_info
        ).convert("RGB").getchannel("G")

        roughness = roughness.point(
            lambda value: round(value * roughness_factor)
        )
    else:
        roughness = Image.new(
            "L", diffuse.size,
            round(255 * roughness_factor)
        )

    generated[prefix + "_roughness.png"] = roughness

for filename, image in generated.items():
    image.save(out / filename)
    print("Extracted:", filename, image.size, image.mode)

print("SUCCESS: Original maple textures extracted")
