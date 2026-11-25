"""Build the Ernheim character library with Blender's background Python."""

import json
import sys
from math import cos, pi, sin
from pathlib import Path

import bpy
from mathutils import Vector


OUT = Path(__file__).resolve().parent
sys.path.insert(0, str(OUT))
EXPORT = OUT / "glb"
EXPORT.mkdir(exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.unit_settings.system = "METRIC"
scene.unit_settings.scale_length = 1.0


def material(name, hex_rgb, roughness, metallic=0.0):
    rgb = [int(hex_rgb[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    rgba = tuple(x / 12.92 if x < .04045 else ((x + .055) / 1.055) ** 2.4 for x in rgb) + (1,)
    result = bpy.data.materials.new(name)
    result.diffuse_color = rgba
    result.use_nodes = True
    shader = result.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = rgba
    shader.inputs["Metallic"].default_value = metallic
    shader.inputs["Roughness"].default_value = roughness
    return result


palette = {
    "skin_clay": ("B78269", .73), "skin_ochre": ("956449", .73),
    "skin_rose": ("D2A08A", .73), "hair_umber": ("392B26", .84),
    "hair_black": ("28252A", .84), "hair_auburn": ("754733", .84),
    "linen": ("CABAA0", .93), "navy": ("344854", .90),
    "teal": ("386967", .86), "moss": ("5D634B", .89),
    "burgundy": ("743E3E", .90), "wool_dark": ("353337", .91),
    "canvas": ("7E6954", .94), "leather": ("624135", .75),
    "sole": ("30282B", .82), "brass": ("B98A4E", .38, .72),
    "steel": ("697780", .38, .68), "glass": ("689995", .26, .27),
    "eye": ("27242A", .38), "lip": ("743D3D", .83),
}
M = {k: material(k, *values) for k, values in palette.items()}


def proportion_z(z):
    """Lengthen the legs and raise the shoulders while locking the head and boots."""
    landmarks = ((.245, .245), (.88, .925), (1.25, 1.28), (1.395, 1.43), (1.50, 1.50))
    if z <= landmarks[0][0] or z >= landmarks[-1][0]:
        return z
    for (old_a, new_a), (old_b, new_b) in zip(landmarks, landmarks[1:]):
        if z <= old_b:
            return new_a + (z - old_a) / (old_b - old_a) * (new_b - new_a)


class Part:
    def __init__(self, key, slot):
        self.key = key
        self.slot = slot
        self.points = []
        self.faces = []
        self.colors = []

    def add(self, points, faces, mat):
        offset = len(self.points)
        self.points.extend(points)
        self.faces.extend(tuple(i + offset for i in face) for face in faces)
        self.colors.extend([mat] * len(faces))

    def loft(self, rings, mat, n=10):
        """Each ring is x, y, z, radius X, radius Y, ordered bottom to top."""
        if self.slot in {"sleeves", "lower"}:
            joint = 1.095 if self.slot == "sleeves" else .489
            extra = []
            for a, b in zip(rings, rings[1:]):
                extra.append(a)
                for z in (joint - .04, joint, joint + .04):
                    if a[2] < z < b[2]:
                        t = (z - a[2]) / (b[2] - a[2])
                        extra.append(tuple(x + (y - x) * t for x, y in zip(a, b)))
            rings = extra + [rings[-1]]
        points = [(x + rx * cos(i * 2 * pi / n), y + ry * sin(i * 2 * pi / n), z)
                  for x, y, z, rx, ry in rings for i in range(n)]
        faces = [tuple(reversed(range(n)))]
        for j in range(len(rings) - 1):
            for i in range(n):
                a, b = j * n + i, j * n + (i + 1) % n
                faces.append((a, b, b + n, a + n))
        faces.append(tuple(range(len(points) - n, len(points))))
        self.add(points, faces, mat)

    def oval(self, center, radii, mat, n=10, rows=5):
        x, y, z = center
        rx, ry, rz = radii
        points = [(x, y, z - rz)]
        for j in range(1, rows):
            a = -pi / 2 + pi * j / rows
            for i in range(n):
                t = i * 2 * pi / n
                points.append((x + rx * cos(a) * cos(t),
                               y + ry * cos(a) * sin(t), z + rz * sin(a)))
        top = len(points)
        points.append((x, y, z + rz))
        faces = []
        for i in range(n):
            a, b = i + 1, (i + 1) % n + 1
            faces.extend(((0, b, a), (top, top - n + i, top - n + (i + 1) % n)))
            for j in range(rows - 2):
                k = j * n
                faces.append((a + k, b + k, b + k + n, a + k + n))
        self.add(points, faces, mat)

    def box(self, center, size, mat, angle=0):
        x, y, z = center
        w, d, h = [v / 2 for v in size]
        points = [(x + a * cos(angle) + c * sin(angle), y + b,
                   z - a * sin(angle) + c * cos(angle))
                  for c in (-h, h) for a, b in ((-w, -d), (w, -d), (w, d), (-w, d))]
        self.add(points, [(3, 2, 1, 0), (4, 5, 6, 7), (0, 1, 5, 4),
                          (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], mat)

    def rod(self, start, end, radius, mat, n=8, end_radius=None):
        a, b = Vector(start), Vector(end)
        axis = (b - a).normalized()
        u = axis.cross(Vector((0, 0, 1) if abs(axis.z) < .9 else (0, 1, 0))).normalized()
        v = axis.cross(u)
        points = [tuple(p + r * (cos(t * 2 * pi / n) * u + sin(t * 2 * pi / n) * v))
                  for p, r in ((a, radius), (b, end_radius or radius)) for t in range(n)]
        faces = [tuple(reversed(range(n))), tuple(range(n, 2 * n))]
        faces += [(i, (i + 1) % n, (i + 1) % n + n, i + n) for i in range(n)]
        self.add(points, faces, mat)

    def finish(self, library):
        mesh = bpy.data.meshes.new(self.key)
        mesh.from_pydata([(x, y, proportion_z(z)) for x, y, z in self.points], [], self.faces)
        used = list(dict.fromkeys(self.colors))
        for key in used:
            mesh.materials.append(M[key])
        for poly, color in zip(mesh.polygons, self.colors):
            poly.material_index = used.index(color)
        assert not mesh.validate(), self.key
        mesh.update()
        mesh.calc_loop_triangles()
        obj = bpy.data.objects.new(self.key, mesh)
        obj["slot"] = self.slot
        library.objects.link(obj)
        return obj


parts = {}
library = bpy.data.collections.new("ASSET LIBRARY  |  Shared pivots at feet")
bpy.context.scene.collection.children.link(library)


def save(part):
    assert part.key not in parts
    parts[part.key] = part.finish(library)


def head(key, skin, jaw):
    p = Part(key, "head")
    p.loft([(0, .009, 1.315, .051, .049), (0, .006, 1.502, .047, .046)], skin)
    p.loft([(0, -.023, 1.50, jaw * .67, .046), (0, -.016, 1.533, jaw, .070),
            (0, -.003, 1.580, .082, .084), (0, .002, 1.632, .090, .087),
            (0, .007, 1.690, .083, .084), (0, .01, 1.732, .060, .062),
            (0, .01, 1.750, .021, .024)], skin, 16)
    for s in (-1, 1):
        p.oval((s * .086, .003, 1.602), (.017, .025, .035), skin, 8)
    save(p)


def face(key, skin, brow, arch):
    p = Part(key, "face")
    p.add([(-.015, -.078, 1.626), (.015, -.078, 1.626), (.021, -.082, 1.585),
           (-.021, -.082, 1.585), (0, -.111, 1.592), (0, -.091, 1.630)],
          [(0, 5, 4, 3), (5, 1, 2, 4), (3, 4, 2), (0, 1, 5), (0, 3, 2, 1)], skin)
    for s in (-1, 1):
        p.oval((s * .037, -.077, 1.625), (.016, .009, .007), "eye", 8, 4)
        p.rod((s * .023, -.082, 1.646), (s * .053, -.071, 1.645 + arch), .0045, brow, 6)
    p.rod((-.022, -.083, 1.555), (0, -.091, 1.553), .0028, "lip", 6)
    p.rod((0, -.091, 1.553), (.022, -.083, 1.555), .0028, "lip", 6)
    save(p)


def hair(key, mat, style):
    p = Part(key, "hair")
    n = 16
    points = []
    for ring in range(4):
        for i in range(n):
            t = i * 2 * pi / n
            front = max(0, -sin(t))
            back = max(0, sin(t))
            low = 1.610 + .065 * front - .080 * back
            if style == "sweep":
                low += .015 * cos(t) * front
            if style == "bob":
                low -= .035 * (1 - front)
            rx, ry, z = [( .097, .095, low), (.098, .097, 1.702),
                         (.077, .083, 1.741), (.034, .048, 1.765)][ring]
            points.append((rx * cos(t) - (.010 if style == "sweep" else 0) * ring / 3,
                           .011 + ry * sin(t), z))
    faces = [tuple(range(3 * n, 4 * n))]
    for j in range(3):
        for i in range(n):
            a, b = j * n + i, j * n + (i + 1) % n
            faces.append((a, b, b + n, a + n))
    p.add(points, faces, mat)
    if style == "bun":
        p.oval((0, .100, 1.60), (.058, .051, .060), mat)
    if style == "sweep":
        p.oval((-.026, -.067, 1.711), (.060, .035, .038), mat)
    save(p)


def hands(key, mat):
    p = Part(key, "hands")
    for s in (-1, 1):
        p.oval((s * .279, -.002, .828), (.036, .032, .068), mat)
        p.oval((s * .247, -.020, .844), (.014, .019, .032), mat, 8)
    save(p)


def top(key, cloth, trim, style):
    p = Part(key, "upper")
    sleeve = Part(key.replace("upper_", "sleeves_") if key.startswith("upper_")
                  else "hero_sleeves", "sleeves")
    fitted = style in {"coat", "market"}
    p.loft([(0, .008, .900, .154, .093),
            (0, .006, 1.013, .120 if fitted else .141, .084),
            (0, 0, 1.181, .163 if fitted else .176, .101),
            (0, .004, 1.306, .182, .082),
            (0, .007, 1.358, .062, .056)], cloth, 12)
    p.loft([(0, .005, 1.331, .068, .061), (0, .005, 1.393, .060, .055)], trim, 12)
    for s in (-1, 1):
        sleeve.loft([(s * .267, .004, .873, .039, .042),
                (s * .250, .007, .983, .046, .050),
                (s * .220, .014, 1.095, .053, .057),
                (s * .196, .011, 1.219, .063, .063),
                (s * .172, .007, 1.302, .065, .067),
                (s * .154, .007, 1.334, .033, .043)], cloth)
        sleeve.loft([(s * .267, .004, .866, .043, .047),
                (s * .263, .005, .913, .045, .049)], trim)
    if style == "hero":
        sleeve.loft([(-.265, .005, .895, .044, .049), (-.252, .006, .988, .051, .055)],
                    "leather")
        sleeve.rod((-.258, -.048, .909), (-.252, -.047, .974), .012, "brass", 6)
    p.box((0, -.082, 1.272), (.082, .027, .119), trim)
    for z in (1.05, 1.105, 1.16, 1.215):
        p.rod((.018, -.094, z), (.018, -.107, z), .009, "brass", 8)
    if style == "work":
        for s in (-1, 1):
            p.rod((s * .143, -.055, 1.288), (s * .084, -.101, 1.012), .017, trim, 6)
        p.box((0, -.09, .967), (.255, .05, .10), trim)
    if style in {"coat", "bank"}:
        for s in (-1, 1):
            p.add([(s * .041, -.064, 1.357), (s * .104, -.087, 1.306),
                   (s * .073, -.112, 1.207), (s * .014, -.107, 1.256)],
                  [(3, 2, 1, 0) if s == 1 else (0, 1, 2, 3)], trim)
    if style == "market":
        p.add([(-.127, -.075, 1.334), (.119, -.075, 1.334), (.092, -.109, 1.248),
               (.01, -.121, 1.166), (-.08, -.107, 1.235)],
              [(0, 4, 3, 2, 1)], trim)
    p.loft([(0, .008, .899, .156, .096), (0, .008, .931, .151, .095)],
           "leather" if style == "hero" else "wool_dark", 12)
    save(p)
    save(sleeve)


def trousers(key, cloth, trim):
    p = Part(key, "lower")
    p.loft([(0, .008, .841, .154, .091), (0, .008, .892, .153, .091),
            (0, .008, .922, .142, .084)], cloth, 12)
    for s in (-1, 1):
        p.loft([(s * .094, .013, .165, .047, .054), (s * .094, .015, .312, .061, .064),
                (s * .087, -.001, .489, .067, .071), (s * .077, .015, .685, .078, .077),
                (s * .073, .008, .879, .078, .080)], cloth)
        if key != "lower_charcoal":
            p.box((s * .106, -.067, .701), (.056, .020, .077), trim, s * .15)
    save(p)


def boots(key, leather, trim, height):
    p = Part(key, "feet")
    for s in (-1, 1):
        x = s * .094
        p.loft([(x, -.036, 0, .066, .119), (x, -.036, .030, .067, .120)], "sole")
        p.loft([(x, -.035, .024, .065, .115), (x, -.037, .073, .061, .111),
                (x, .007, .119, .059, .071), (x, .013, height, .055, .062)], leather)
        p.loft([(x, .013, height - .027, .057, .065),
                (x, .013, height + .007, .059, .066)], trim)
    save(p)


def cap(key, mat, style):
    p = Part(key, "headwear")
    shapes = {
        "work": [(1.698, .103, .105), (1.744, .112, .110), (1.774, .084, .083)],
        "bank": [(1.735, .118, .113), (1.756, .118, .113), (1.760, .082, .081),
                 (1.866, .087, .086), (1.882, .074, .075)],
    }
    p.loft([(0, .012, z, x, y) for z, x, y in shapes[style]], mat, 16)
    if style == "work":
        p.oval((0, -.070, 1.703), (.104, .073, .013), mat)
    else:
        p.loft([(0, .012, 1.76, .084, .083), (0, .012, 1.79, .087, .086)], "burgundy", 16)
    save(p)


def hero_parts():
    p = Part("hero_apron_harness", "gear")
    p.loft([(0, .003, .944, .153, .098), (0, .003, .982, .151, .099)], "leather", 12)
    outline = [(-.116, -.124, .763), (.106, -.124, .763), (.117, -.111, .953),
               (.074, -.111, 1.171), (-.074, -.111, 1.171), (-.116, -.111, .953)]
    p.add(outline + [(x, y + .009, z) for x, y, z in outline],
          [(0, 1, 2, 3, 4, 5), (11, 10, 9, 8, 7, 6)] +
          [(i, i + 6, (i + 1) % 6 + 6, (i + 1) % 6) for i in range(6)], "leather")
    p.box((-.028, -.128, .944), (.119, .041, .116), "canvas", -.12)
    p.box((-.028, -.151, .984), (.128, .017, .027), "leather", -.12)
    for s in (-1, 1):
        p.rod((s * .070, -.120, 1.159), (s * .143, -.059, 1.306), .013, "leather", 6)
        p.rod((s * .143, -.059, 1.306), (s * .133, .060, 1.306), .013, "leather", 6)
        p.rod((s * .133, .060, 1.306), (-s * .100, .111, .985), .013, "leather", 6)
        p.rod((s * .060, -.108, .972), (s * .060, -.119, .972), .009, "brass", 8)
    p.box((.167, .012, .902), (.095, .125, .190), "leather", -.14)
    p.box((.173, -.057, .936), (.093, .02, .075), "canvas", -.14)
    p.rod((.179, .012, .881), (.216, .011, 1.088), .015, "steel", 8)
    p.rod((.202, .007, 1.056), (.218, .007, 1.104), .031, "steel", 8)
    p.rod((-.168, -.032, .960), (-.168, -.032, .851), .038, "brass", 10)
    p.rod((-.168, -.032, .854), (-.168, -.032, .820), .028, "glass", 10)
    save(p)
    p = Part("hero_goggles", "accessory")
    p.loft([(0, .010, 1.739, .105, .112), (0, .010, 1.765, .106, .111)], "leather", 16)
    for s in (-1, 1):
        p.rod((s * .049, -.083, 1.758), (s * .051, -.119, 1.749), .039, "brass", 12)
        p.rod((s * .051, -.118, 1.749), (s * .051, -.124, 1.748), .029, "glass", 12)
    p.rod((-.018, -.115, 1.75), (.018, -.115, 1.75), .010, "brass", 8)
    save(p)


for name, skin, jaw, brow, arch in (
        ("clay", "skin_clay", .071, "hair_umber", .004),
        ("ochre", "skin_ochre", .074, "hair_black", -.002),
        ("rose", "skin_rose", .063, "hair_auburn", .009)):
    head("head_" + name, skin, jaw)
    face("face_" + name, skin, brow, arch)
    hands("hands_" + name, skin)
hands("hands_work_gloves", "leather")
hair("hair_side_sweep", "hair_umber", "sweep")
hair("hair_bob", "hair_black", "bob")
hair("hair_low_bun", "hair_auburn", "bun")
top("upper_work_jacket", "navy", "canvas", "work")
top("upper_market_shawl", "burgundy", "linen", "market")
top("upper_field_coat", "moss", "wool_dark", "coat")
top("upper_formal_coat", "wool_dark", "burgundy", "bank")
top("hero_workwear", "teal", "linen", "hero")
trousers("lower_charcoal", "wool_dark", "wool_dark")
trousers("lower_canvas", "canvas", "leather")
trousers("lower_indigo", "navy", "navy")
boots("feet_work_boots", "leather", "sole", .244)
boots("feet_town_boots", "sole", "sole", .204)
cap("headwear_work_cap", "canvas", "work")
cap("headwear_top_hat", "wool_dark", "bank")
hero_parts()

presets = {
    "01_Mechanic_Protagonist": ("head_clay", "face_clay", "hair_side_sweep", "hero_workwear",
                              "lower_indigo", "hands_work_gloves", "feet_work_boots",
                              "headwear_work_cap", "hero_goggles", "hero_apron_harness"),
    "02_Worker": ("head_ochre", "face_ochre", "hair_bob", "upper_work_jacket",
                       "lower_canvas", "hands_ochre", "feet_work_boots", "headwear_work_cap"),
    "03_Field_Resident": ("head_rose", "face_rose", "hair_low_bun", "upper_field_coat",
                          "lower_charcoal", "hands_rose", "feet_town_boots"),
    "04_Banker": ("head_clay", "face_clay", "hair_side_sweep", "upper_formal_coat",
                  "lower_charcoal", "hands_clay", "feet_town_boots", "headwear_top_hat"),
    "05_Market_Vendor": ("head_ochre", "face_ochre", "hair_bob", "upper_market_shawl",
                        "lower_canvas", "hands_ochre", "feet_town_boots"),
}
for label, keys in presets.items():
    upper = next(key for key in keys if parts[key]["slot"] == "upper")
    sleeves = upper.replace("upper_", "sleeves_") if upper.startswith("upper_") else "hero_sleeves"
    presets[label] = keys + (sleeves,)


def export(filename, selected):
    bpy.ops.object.select_all(action="DESELECT")
    for obj in selected:
        obj.select_set(True)
    assert bpy.ops.export_scene.gltf(filepath=str(filename), export_format="GLB",
                                    use_selection=True, export_yup=True) == {"FINISHED"}


for key, obj in parts.items():
    export(EXPORT / (key + ".glb"), [obj])
hero_keys = presets["01_Mechanic_Protagonist"]
export(EXPORT / "protagonist_assembled.glb", [parts[key] for key in hero_keys])
bpy.ops.object.select_all(action="DESELECT")
library.hide_viewport = True
library.hide_render = True

lineup = bpy.data.collections.new("PREVIEW  |  Five assembled characters")
stage = bpy.data.collections.new("STUDIO  |  Render only")
scene.collection.children.link(lineup)
scene.collection.children.link(stage)
for index, (label, keys) in enumerate(presets.items()):
    collection = bpy.data.collections.new(label)
    lineup.children.link(collection)
    root = bpy.data.objects.new(label, None)
    collection.objects.link(root)
    root.location.x = (index - 2) * .98
    root.rotation_euler.z = (.15, -.12, .23, -.18, .13)[index]
    root.empty_display_size = .12
    for key in keys:
        original = parts[key]
        obj = original.copy()
        obj.name = label[:2] + "_" + key
        collection.objects.link(obj)
        obj.parent = root


def move_to_stage(obj):
    for group in list(obj.users_collection):
        group.objects.unlink(obj)
    stage.objects.link(obj)


def aim(obj, target):
    obj.rotation_euler = (Vector(target) - obj.location).to_track_quat("-Z", "Y").to_euler()


bpy.ops.mesh.primitive_plane_add(size=200)
ground = bpy.context.object
ground.name = "Studio matte"
ground.location.z = -.005
ground.data.materials.append(material("studio", "283641", .94))
move_to_stage(ground)
ground.hide_set(True)
bpy.ops.object.camera_add(location=(.25, -7.7, 2.40))
camera = bpy.context.object
move_to_stage(camera)
aim(camera, (0, 0, .91))
scene.camera = camera
camera.data.type = "ORTHO"
camera.data.ortho_scale = 5.48

for name, location, power, size, tint in (
        ("Warm key", (-3, -4, 5), 620, 5, (1, .77, .59)),
        ("Cool fill", (4, -2, 3), 410, 4.5, (.57, .78, 1)),
        ("Rim", (0, 3, 4), 670, 4, (.85, .90, 1))):
    lamp = bpy.data.lights.new(name, "AREA")
    lamp.energy, lamp.size, lamp.color = power, size, tint
    obj = bpy.data.objects.new(name, lamp)
    stage.objects.link(obj)
    obj.location = location
    aim(obj, (0, 0, .9))

scene.world = bpy.data.worlds.new("Cool grey")
scene.world.use_nodes = True
scene.world.node_tree.nodes.get("Background").inputs["Color"].default_value = (.27, .32, .41, 1)
scene.world.node_tree.nodes.get("Background").inputs["Strength"].default_value = .24
scene.render.engine = "CYCLES"
scene.cycles.device = "CPU"
scene.cycles.samples = 20
scene.cycles.use_denoising = True
scene.render.resolution_x = 1440
scene.render.resolution_y = 700
scene.render.resolution_percentage = 100
scene.view_settings.view_transform = "AgX"
scene.render.image_settings.file_format = "PNG"
scene.render.filepath = "//Character_Lineup.png"

for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type == "VIEW_3D":
            area.spaces.active.shading.type = "SOLID"
            area.spaces.active.shading.color_type = "MATERIAL"
            area.spaces.active.region_3d.view_perspective = "CAMERA"

manifest = {
    "schema": 1, "height_bareheaded_m": 1.75, "head_height_m": .25,
    "axes": {"blender": "Z up, -Y front", "glb": "Y up, +Z front"},
    "pivot": "shared feet center (0,0,0)",
    "scale": "1 unit = 1 meter", "rig": None,
    "fit": {"neck_center_z": round(proportion_z(1.37), 4),
            "waist_z": round(proportion_z(.915), 4),
            "wrist_centers_xyz": [[x, .004, round(proportion_z(.871), 4)]
                                  for x in (-.267, .267)],
            "ankle_centers_xyz": [[x, .013, proportion_z(.18)] for x in (-.094, .094)]},
    "parts": {key: {"slot": obj["slot"], "triangles": len(obj.data.loop_triangles),
                    "file": "glb/" + key + ".glb"} for key, obj in parts.items()},
    "presets": {name: {"parts": keys, "triangles": sum(
        len(parts[key].data.loop_triangles) for key in keys)} for name, keys in presets.items()},
}
(OUT / "Character_Kit.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(OUT / "Ernheim_Character_Kit.blend"), compress=True)
ground.hide_set(False)
bpy.ops.render.render(write_still=True)

# Keep static interchange files for the game packer and author a separate animated library.
from Rig_Character_Kit import build_rigged_library
build_rigged_library(OUT)
