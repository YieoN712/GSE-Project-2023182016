"""Convert the Ernheim Blender GLB exports into the game's indexed character meshes."""

import argparse
import json
import math
import struct
from pathlib import Path


ASSETS = Path(__file__).resolve().parents[1] / "assets" / "characters"
OUTPUT = ASSETS / "Ernheim.charmesh"
MAGIC = b"GDCHAR01"
VERTEX = struct.Struct("<9f4B")


def glb(path):
    data = path.read_bytes()
    magic, version, size, json_size, json_type = struct.unpack_from("<5I", data)
    if (magic, version, size, json_type) != (0x46546C67, 2, len(data), 0x4E4F534A):
        raise ValueError(f"{path}: invalid GLB header")
    end_json = 20 + json_size
    document = json.loads(data[20:end_json])
    bin_size, bin_type = struct.unpack_from("<2I", data, end_json)
    binary = data[end_json + 8:]
    if bin_type != 0x004E4942 or bin_size != len(binary) or "skins" in document:
        raise ValueError(f"{path}: expected one embedded buffer and static geometry")
    return document, binary


def accessor(document, binary, index, layout, component_type, shape):
    entry = document["accessors"][index]
    view = document["bufferViews"][entry["bufferView"]]
    if (entry["componentType"], entry["type"]) != (component_type, shape):
        raise ValueError("Unexpected GLB vertex or index format")
    if view["buffer"] != 0 or "sparse" in entry or entry.get("normalized", False):
        raise ValueError("Unexpected GLB accessor storage")
    base = view.get("byteOffset", 0)
    stride = view.get("byteStride", layout.size)
    start = base + entry.get("byteOffset", 0)
    count = entry["count"]
    end = start + (count - 1) * stride + layout.size
    if count < 1 or stride < layout.size or not base <= start < end <= min(
        len(binary), base + view["byteLength"]
    ):
        raise ValueError("GLB accessor is out of bounds")
    return [layout.unpack_from(binary, start + i * stride) for i in range(count)]


def smooth_weight(value):
    t = min(1.0, max(0.0, value))
    return round(255 * t * t * (3 - 2 * t))


def limb(slot, position):
    x, y, _ = position
    right = int(x > 0)
    if slot in {"sleeves", "hands"}:
        return 1 + right, smooth_weight((1.36 - y) / .19)
    if slot in {"lower", "feet"}:
        weight = 255 if slot == "feet" else smooth_weight((.87 - y) / .17)
        return 3 + right, weight
    return 0, 0


def primitives(path, parts):
    document, binary = glb(path)
    root = document["scenes"][document["scene"]]["nodes"]
    for node_index in root:
        node = document["nodes"][node_index]
        if set(node) - {"mesh", "name", "extras"}:
            raise ValueError(f"{path}: expected mesh nodes at the shared origin")
        slot = parts[node["name"]]["slot"]
        for primitive in document["meshes"][node["mesh"]]["primitives"]:
            if primitive.get("mode", 4) != 4 or "targets" in primitive:
                raise ValueError(f"{path}: expected indexed static triangles")
            attributes = primitive["attributes"]
            positions = accessor(document, binary, attributes["POSITION"], struct.Struct("<3f"), 5126, "VEC3")
            normals = accessor(document, binary, attributes["NORMAL"], struct.Struct("<3f"), 5126, "VEC3")
            indices = accessor(document, binary, primitive["indices"], struct.Struct("<H"), 5123, "SCALAR")
            material = document["materials"][primitive["material"]]
            pbr = material["pbrMetallicRoughness"]
            red, green, blue, alpha = pbr["baseColorFactor"]
            if alpha != 1 or "baseColorTexture" in pbr:
                raise ValueError(f"{path}: expected untextured opaque materials")
            cloth = {"linen", "navy", "teal", "moss", "burgundy", "wool_dark", "canvas"}
            surface = 5 if pbr.get("metallicFactor", 0) >= .5 else 4 if material["name"] in cloth else 0
            if len(positions) != len(normals) or len(indices) % 3:
                raise ValueError(f"{path}: inconsistent triangle data")
            yield [
                (*p, *n, red, green, blue, surface, *limb(slot, p), 0)
                for p, n in zip(positions, normals)
            ], [i for (i,) in indices]


def pack_profile(files, parts, expected_triangles):
    vertices = []
    indices = []
    shared = {}
    for path in files:
        for source_vertices, source_indices in primitives(path, parts):
            for i in source_indices:
                if not 0 <= i < len(source_vertices):
                    raise ValueError(f"{path}: invalid triangle index")
                vertex = source_vertices[i]
                if vertex not in shared:
                    shared[vertex] = len(vertices)
                    vertices.append(vertex)
                indices.append(shared[vertex])
    if not 0 < len(vertices) <= 65535 or len(indices) != expected_triangles * 3:
        raise ValueError("Profile differs from the kit's triangle counts")
    if any(not all(math.isfinite(v) for v in vertex[:9]) for vertex in vertices):
        raise ValueError("Profile contains non-finite geometry or colors")
    if min(v[1] for v in vertices) != 0 or not 1.75 <= max(v[1] for v in vertices) < 2.0:
        raise ValueError("Profile does not use the kit's feet and head alignment")
    return (
        struct.pack("<2I", len(vertices), len(indices))
        + b"".join(VERTEX.pack(*vertex) for vertex in vertices)
        + struct.pack(f"<{len(indices)}H", *indices)
    )


def build():
    kit = json.loads((ASSETS / "Character_Kit.json").read_text(encoding="utf-8"))
    parts = kit["parts"]
    presets = kit["presets"]
    worker = presets["02_Worker"]["parts"]
    field = presets["03_Field_Resident"]["parts"]
    banker = presets["04_Banker"]["parts"]
    market = presets["05_Market_Vendor"]["parts"]

    def outfit(base, **replacements):
        by_slot = {parts[key]["slot"]: key for key in base}
        by_slot.update(replacements)
        return list(by_slot.values())

    ria = outfit(market, head="head_rose", face="face_rose", hair="hair_low_bun",
                 hands="hands_rose", lower="lower_charcoal")
    guard = outfit(banker, headwear="headwear_work_cap", feet="feet_work_boots")
    visitor = outfit(field, head="head_ochre", face="face_ochre", hair="hair_side_sweep",
                     hands="hands_ochre", headwear="headwear_work_cap")
    profiles = [worker, field, banker, market, ria, guard, visitor]
    hero = presets["01_Mechanic_Protagonist"]
    assembled = ASSETS / "glb" / "protagonist_assembled.glb"
    document, _ = glb(assembled)
    if sorted(node["name"] for node in document["nodes"]) != sorted(hero["parts"]):
        raise ValueError("Assembled protagonist parts differ from the kit's recipe")
    packed = [pack_profile([assembled], parts, hero["triangles"])]
    for profile in profiles:
        packed.append(pack_profile(
            [ASSETS / parts[key]["file"] for key in profile],
            parts,
            sum(parts[key]["triangles"] for key in profile),
        ))
    return MAGIC + struct.pack("<I", len(packed)) + b"".join(packed)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="Check the packaged file without writing")
    args = parser.parse_args()
    contents = build()
    if args.check:
        if not OUTPUT.is_file() or OUTPUT.read_bytes() != contents:
            parser.exit(1, f"{OUTPUT.name} is out of date\n")
    else:
        OUTPUT.write_bytes(contents)
    print(f"{OUTPUT.name}: {len(contents):,} bytes")
