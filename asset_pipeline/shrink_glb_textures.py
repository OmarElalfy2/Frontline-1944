#!/usr/bin/env python3
"""Shrink embedded GLB textures to the size the game actually uploads.

WorldModels (src/world_models.cpp) halves every texture until it fits a limit:
4096 px for models with at most 4 embedded textures, otherwise 2048 px. Storing
larger images in the repository only costs space, so this script applies the
same limit to the files themselves (box-filter halving, like the game). Images
that need no change are copied byte-for-byte; geometry and materials are untouched.

Usage:  python3 asset_pipeline/shrink_glb_textures.py <model.glb> [--dry-run] [--strip-images]

--strip-images removes every embedded image and texture reference. Used for
maple_pack.glb, whose geometry is read by src/maple_model.cpp while the bark and
leaf textures come from assets/textures/maple_*.png.
Requires Pillow (pip install pillow).
"""
import io, json, struct, sys
from PIL import Image

def read_glb(path):
    data = open(path, "rb").read()
    magic, version, _ = struct.unpack_from("<III", data, 0)
    assert magic == 0x46546C67, "not a GLB file"
    offset, chunks = 12, []
    while offset < len(data):
        length, kind = struct.unpack_from("<II", data, offset)
        chunks.append((kind, data[offset + 8: offset + 8 + length]))
        offset += 8 + length
    gltf = json.loads(chunks[0][1])
    binary = chunks[1][1] if len(chunks) > 1 else b""
    return gltf, binary

def write_glb(path, gltf, binary):
    js = json.dumps(gltf, separators=(",", ":")).encode()
    js += b" " * ((4 - len(js) % 4) % 4)
    binary += b"\0" * ((4 - len(binary) % 4) % 4)
    total = 12 + 8 + len(js) + 8 + len(binary)
    with open(path, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, total))
        f.write(struct.pack("<II", len(js), 0x4E4F534A)); f.write(js)
        f.write(struct.pack("<II", len(binary), 0x004E4942)); f.write(binary)

def main():
    path, dry = sys.argv[1], "--dry-run" in sys.argv
    gltf, binary = read_glb(path)
    if "--strip-images" in sys.argv:
        image_views = {img["bufferView"] for img in gltf.get("images", []) if "bufferView" in img}
        for material in gltf.get("materials", []):
            pbr = material.get("pbrMetallicRoughness", {})
            for key in ("baseColorTexture", "metallicRoughnessTexture"):
                pbr.pop(key, None)
            for key in ("normalTexture", "occlusionTexture", "emissiveTexture"):
                material.pop(key, None)
        for key in ("images", "textures", "samplers"):
            gltf.pop(key, None)
        # Keep buffer views (indices must not shift) but empty the image ones.
        new_binary = bytearray()
        for index, view in enumerate(gltf["bufferViews"]):
            start = view.get("byteOffset", 0)
            blob = b"" if index in image_views else binary[start:start + view["byteLength"]]
            while len(new_binary) % 4:
                new_binary.append(0)
            view["byteOffset"] = len(new_binary); view["byteLength"] = max(len(blob), 1); view["buffer"] = 0
            new_binary += blob if blob else b"\0"
        gltf["buffers"] = [{"byteLength": len(new_binary)}]
        print(f"{path}: stripped {len(image_views)} images, {len(binary)/1048576:.1f} MB -> {len(new_binary)/1048576:.1f} MB")
        if not dry:
            write_glb(path, gltf, bytes(new_binary))
        return
    images = gltf.get("images", [])
    limit = 4096 if 0 < len(images) <= 4 else 2048
    views = gltf["bufferViews"]
    image_views = {img["bufferView"]: i for i, img in enumerate(images) if "bufferView" in img}

    # Rebuild the binary chunk view by view, replacing oversized images.
    new_binary, changed = bytearray(), 0
    for index, view in enumerate(views):
        start = view.get("byteOffset", 0)
        blob = binary[start:start + view["byteLength"]]
        if index in image_views:
            img = images[image_views[index]]
            picture = Image.open(io.BytesIO(blob))
            if max(picture.size) > limit:
                while max(picture.size) > limit:
                    picture = picture.resize((max(1, picture.width // 2), max(1, picture.height // 2)), Image.BOX)
                out = io.BytesIO()
                if picture.mode in ("RGBA", "LA", "P") and img.get("mimeType") == "image/png":
                    picture.save(out, "PNG", optimize=True)
                else:
                    picture.convert("RGB").save(out, "JPEG", quality=92)
                    img["mimeType"] = "image/jpeg"
                blob = out.getvalue(); changed += 1
        while len(new_binary) % 4:
            new_binary.append(0)
        view["byteOffset"] = len(new_binary)
        view["byteLength"] = len(blob)
        view["buffer"] = 0
        new_binary += blob
    gltf["buffers"] = [{"byteLength": len(new_binary)}]
    before = len(binary) / 1048576
    after = len(new_binary) / 1048576
    print(f"{path}: {len(images)} images, limit {limit}px, {changed} shrunk, {before:.1f} MB -> {after:.1f} MB")
    if not dry and changed:
        write_glb(path, gltf, bytes(new_binary))

if __name__ == "__main__":
    main()
