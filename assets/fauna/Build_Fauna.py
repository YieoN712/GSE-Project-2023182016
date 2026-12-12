"""Author and export Ernheim's original low-poly fauna in Blender."""
from math import cos, pi, sin
from pathlib import Path
import struct

import bpy
from mathutils import Matrix, Vector

OUT = Path(__file__).resolve().parent
SAMPLES = 24
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.fps = 24
scene.frame_end = SAMPLES
AXES = Matrix.Rotation(-pi / 2, 4, "X")
COLORS = {
    "deer": "956448", "fox": "AF603D", "wolf": "586469", "bone": "BFA484",
    "cream": "DDC39D", "dark": "302C31", "mane": "40494F", "fur_light": "778285",
    "slate": "343749", "vein": "B98F68", "ore": "656378", "iris": "D5B579",
    "coat": "57605C", "leather": "564237",
}
materials = {}
for key, code in COLORS.items():
    m = bpy.data.materials.new(key)
    rgb = [int(code[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    m.diffuse_color = tuple(((v + .055) / 1.055) ** 2.4 for v in rgb) + (1,)
    m.use_nodes = True
    bsdf = m.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = m.diffuse_color
    bsdf.inputs["Roughness"].default_value = .55 if key in {"ore", "vein"} else .85
    materials[key] = m


class Creature:
    def __init__(self, name):
        self.name = name
        self.meshes = []
        self.joints = [("body", Vector(), -1)]
        self.collection = bpy.data.collections.new(name)
        scene.collection.children.link(self.collection)

    def joint(self, name, p, parent=0):
        self.joints.append((name, Vector(p), parent))
        return len(self.joints) - 1

    def mesh(self, name, points, faces, mat, joint):
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(points, [], faces)
        assert not mesh.validate()
        mesh.update()
        mesh.materials.append(materials[mat])
        obj = bpy.data.objects.new(name, mesh)
        self.collection.objects.link(obj)
        self.meshes.append((obj, mat, joint))

    def taper(self, name, a, b, rings, mat, joint=0, sides=8):
        a, b = Vector(a), Vector(b)
        up = (b - a).normalized()
        cross = Vector((1, 0, 0))
        if abs(up.dot(cross)) > .9:
            cross = Vector((0, 1, 0))
        right = (cross - up * up.dot(cross)).normalized()
        front = up.cross(right)
        points = []
        for t, w, d in rings:
            for i in range(sides):
                angle = i * 2 * pi / sides
                points.append(a.lerp(b, t) + right * (w * cos(angle)) + front * (d * sin(angle)))
        faces = [tuple(reversed(range(sides)))]
        for row in range(len(rings) - 1):
            for i in range(sides):
                a1, b1 = row * sides + i, row * sides + (i + 1) % sides
                faces.append((a1, b1, b1 + sides, a1 + sides))
        faces.append(tuple(range(len(points) - sides, len(points))))
        self.mesh(name, points, faces, mat, joint)

    def mass(self, name, a, b, w, d, mat, joint=0, *, sides=10, round_profile=False):
        rings = [(0, w * .42, d * .46), (.23, w, d)]
        if round_profile:
            rings.append((.47, w * 1.025, d * 1.02))
        rings.extend([(.72, w * .91, d * .90), (1, w * .34, d * .38)])
        self.taper(name, a, b, rings, mat, joint, sides)

    def shard(self, a, b, width, joint=0):
        self.taper("Fractured mineral", a, b, [(0, width * .72, width * .6),
                   (.28, width, width * .72), (.84, width * .54, width * .47),
                   (1, width * .07, width * .08)], "ore", joint, 5)
        a, b = Vector(a), Vector(b)
        ridge = Vector((width * .55, 0, 0))
        self.taper("Oxidized seam", a.lerp(b, .14) + ridge, a.lerp(b, .79) + ridge * .58,
                   [(0, width * .13, width * .10), (1, width * .023, width * .02)],
                   "vein", joint, 4)

    def animal(self, species, eroded):
        deer, fox = species == "deer", species == "fox"
        h, length, w = (1.04, .58, .205) if deer else (.57, .40, .125) if fox else (.83, .57, .235)
        base = "slate" if eroded else species
        self.mass("Rib cage and flank", (0, length, h), (0, -length, h + .04),
                  w, h * .29, base, round_profile=True)
        self.mass("Chest", (0, -.46 * length, h * .76), (0, -.97 * length, h * 1.19),
                  w * .99, w * .88, "slate" if eroded else "cream" if fox else base, round_profile=True)
        hz = h + (.49 if deer else .23)
        snout = -length - (.47 if deer else .46)
        neck = self.joint("neck", (0, -length * .77, h))
        self.mass("Neck", (0, -length * .68, h * .90), (0, snout + .26, hz),
                  w * .76, w * .73, base, neck)
        self.mass("Head", (0, snout + .37, hz + .065), (0, snout + .10, hz - .04),
                  w * .79, w * .65, base, neck, round_profile=True)
        self.mass("Tapered muzzle", (0, snout + .29, hz - .005), (0, snout, hz - .085),
                  w * .52, w * .45, "slate" if eroded else "cream" if fox else base, neck)
        self.mass("Nose", (0, snout + .044, hz - .08), (0, snout - .01, hz - .08),
                  w * .28, .035, "dark", neck, sides=8)
        for s in (-1, 1):
            ear_y = snout + .33
            ear = (s * w * .54, ear_y, hz + .10)
            tip = (s * (w + (.10 if deer else .024)), ear_y + .06, hz + (.33 if deer else .245))
            self.taper("Ear", ear, tip, [(0, w * .40, .04), (.29, w * .43, .049),
                       (1, .005, .006)], base, neck, 6)
            self.mass("Eye", (s * w * .65, snout + .17, hz), (s * w * .84, snout + .21, hz + .025),
                      .020, .016, "iris" if eroded else "dark", neck, sides=8)
            if deer:
                root = (s * .085, snout + .29, hz + .13)
                fork = (s * .21, snout + .36, hz + .37)
                for a, b in [(root, fork), (fork, (s * .28, snout + .47, hz + .57)),
                             (fork, (s * .31, snout + .17, hz + .43))]:
                    self.mass("Antler tine", a, b, .027, .024, "ore" if eroded else "bone", neck, sides=8)
            if eroded and s == 1:
                self.shard((.05, snout + .29, hz), (.25, snout + .18, hz + .22), .13, neck)

        tail = self.joint("tail", (0, length * .79, h + .04))
        tail_tip = (0, length + (.59 if fox else .37 if not deer else .16), h * (.75 if not deer else 1.14))
        self.mass("Tail", (0, length * .79, h + .04), tail_tip, .118 if fox else .077, .083, base, tail)
        self.mass("Tail tip", Vector(tail_tip).lerp(Vector((0, length, h)), .36), tail_tip,
                  .077 if fox else .045, .051, "slate" if eroded else "cream" if fox or deer else "mane", tail)
        for front in (True, False):
            for side in (-1, 1):
                x = side * w * .70
                y = length * (-.66 if front else .69)
                a = Vector((x, y, h * .92))
                b = Vector((x, y + (.09 if front else -.15) * h, h * .49))
                c = Vector((x, y + (.044 if front else .14) * h, .105 if deer else .09))
                label = ("fore" if front else "hind") + (".L" if side > 0 else ".R")
                upper = self.joint(label, a)
                lower = self.joint(label + "_lower", b, upper)
                foot = self.joint(label + "_foot", c, lower)
                replacement = eroded and front and side == 1
                self.mass("Shoulder" if front else "Haunch", a + Vector((0, 0, .16 * h)),
                          b - Vector((0, 0, .025)), w * (.46 if front else .60), w * .56, base, upper)
                self.taper("Mineral replacement" if replacement else "Lower leg",
                           b + Vector((0, 0, .057)), c - Vector((0, 0, .031)),
                           [(0, w * .33, w * .32), (.25, w * .31, w * .30),
                            (1, w * .21, w * .23)], "ore" if replacement else base,
                           lower, sides=8 if replacement else 10)
                self.taper("Cloven hoof" if deer else "Paw", (x, c.y + .046, .056),
                           (x, c.y - (.073 if deer else .112), .045),
                           [(0, w * .19, .032), (.38, w * .38, .052),
                            (.80, w * .32, .043), (1, w * .19, .027)],
                           "ore" if replacement else "dark", foot, sides=8 if replacement else 10)
                if replacement:
                    self.shard(b, b + Vector((.16, .13, .24)), w * .53, lower)
        if eroded:
            for x, y, dz in [(-.12, -.41, .48), (.04, -.25, .62), (.15, -.05, .37),
                             (-.16, .21, .27), (.09, .35, .33)]:
                self.shard((x, y, h + .08), (x * 1.72, y + .13, h + dz), .125)
        elif not deer and not fox:
            self.mass("Raised shoulder ruff", (0, -.17, h + .11), (0, -.58, h + .17),
                      w * .93, .19, "mane")
        return self

    def human(self):
        self.mass("Collapsed work coat", (0, .03, .85), (.03, -.02, 1.42),
                  .23, .13, "coat", round_profile=True)
        neck = self.joint("neck", (.03, -.02, 1.4))
        self.mass("Obscured head", (.03, -.04, 1.41), (.10, -.10, 1.75), .13, .105, "slate", neck)
        self.shard((.055, -.14, 1.48), (.155, -.16, 1.83), .105, neck)
        self.shard((-.06, .01, 1.24), (-.32, .10, 1.82), .15)
        self.shard((-.09, .08, 1.13), (-.24, .30, 1.55), .12)
        self.shard((.09, -.11, 1.22), (.22, -.20, 1.39), .095)
        for s in (-1, 1):
            suffix = ".L" if s > 0 else ".R"
            for label, a, b, c in [
                    ("arm", (s * .21, 0, 1.35), (s * .31, -.025, 1.01), (s * .35, -.12, .73)),
                    ("leg", (s * .12, .015, .91), (s * .16, -.05, .50), (s * .18, .02, .09))]:
                upper = self.joint(label + suffix, a)
                lower = self.joint(label + "_lower" + suffix, b, upper)
                self.mass(label, a, b, .082, .082, "coat" if label == "arm" else "slate", upper)
                self.mass(label + " lower", b, c, .081 if label == "leg" else .063, .064,
                          "leather" if s < 0 else "ore", lower)
                if label == "leg":
                    self.mass("Boot", c, (c[0], -.16, .05), .076, .049, "leather", lower)
                elif s > 0:
                    self.shard(b, (s * .46, -.18, .62), .11, lower)
                else:
                    self.mass("Hand", c, (c[0], -.15, .62), .052, .042, "slate", lower)
        return self

    def pose(self, kind, phase):
        run = kind == 2
        moving = kind != 0
        transforms = []
        for index, (name, p, parent) in enumerate(self.joints):
            angle = lift = 0
            axis = "X"
            if name == "body":
                lift = (.023 if run else .009) * (1 - cos(phase * 2)) if moving else .007 * sin(phase)
            elif name == "neck":
                angle = (.075 if moving else .10) * sin(phase)
            elif name == "tail":
                axis = "Z"
                angle = (.18 if run else .12) * sin(phase)
            else:
                left = name.endswith(".L") or ".L_" in name
                fore = name.startswith(("fore", "arm"))
                offset = (0 if left else pi) + (0 if fore else (pi if run else pi * .51))
                if run and self.name in {"Deer", "Eroded_Deer", "Fox"}:
                    offset = (0 if left else .66) + (0 if fore else pi)
                cy = phase + offset
                flex = max(0, cos(cy)) ** 2
                if moving:
                    if "_lower" in name:
                        angle = flex * (1 if run else .53) * (-1 if fore else 1)
                    elif "_foot" not in name:
                        angle = sin(cy) * (.48 if run else .25)
                if "_foot" in name:
                    # Keep the hoof or paw level and correct the full leg together.
                    upper = transforms[parent - 1]
                    lower = transforms[parent]
                    position = lower @ p
                    lift = (flex * (.16 if run else .064) if moving else 0) - (position.z - p.z)
                    for matrix in (upper, lower):
                        matrix.translation.z += lift
                    transforms.append(Matrix.Translation(lower @ p - p))
                    continue
            matrix = Matrix.Translation(p) @ Matrix.Rotation(angle, 4, axis) @ Matrix.Translation(-p)
            if parent >= 0:
                matrix = transforms[parent] @ matrix
            matrix.translation.z += lift
            transforms.append(matrix)
        return transforms

    def finish(self):
        arm = bpy.data.armatures.new(self.name + "_skeleton")
        rig = bpy.data.objects.new(self.name + "_rig", arm)
        self.collection.objects.link(rig)
        bpy.ops.object.select_all(action="DESELECT")
        rig.select_set(True)
        bpy.context.view_layer.objects.active = rig
        bpy.ops.object.mode_set(mode="EDIT")
        for name, p, parent in self.joints:
            bone = arm.edit_bones.new(name)
            bone.head, bone.tail = p, p + Vector((0, 0, .13))
            if parent >= 0:
                bone.parent = arm.edit_bones[self.joints[parent][0]]
        bpy.ops.object.mode_set(mode="OBJECT")
        rig.animation_data_create()
        for obj, _, joint in self.meshes:
            group = obj.vertex_groups.new(name=self.joints[joint][0])
            group.add(list(range(len(obj.data.vertices))), 1, "REPLACE")
            obj.parent = rig
            obj.modifiers.new("Shared joints", "ARMATURE").object = rig
        actions = []
        packed = bytearray()
        vertices, indices, lookup = [], [], {}
        for obj, mat, joint in self.meshes:
            mesh = obj.data
            mesh.calc_loop_triangles()
            for triangle in mesh.loop_triangles:
                for i in triangle.vertices:
                    p = AXES @ mesh.vertices[i].co
                    n = AXES.to_3x3() @ triangle.normal
                    v = (*p, *n, *materials[mat].diffuse_color[:3], joint)
                    if v not in lookup:
                        lookup[v] = len(vertices)
                        vertices.append(v)
                    indices.append(lookup[v])
        packed += struct.pack("<3I", len(vertices), len(indices), len(self.joints))
        packed += b"".join(struct.pack("<9fI", *v) for v in vertices)
        packed += struct.pack(f"<{len(indices)}H", *indices)
        for kind, clip in enumerate(("Idle", "Walk", "Run")):
            action = bpy.data.actions.new(self.name + "_" + clip)
            action.use_fake_user = True
            rig.animation_data.action = action
            for frame in range(SAMPLES + 1):
                transforms = self.pose(kind, 2 * pi * (frame % SAMPLES) / SAMPLES)
                for i, (name, _, parent) in enumerate(self.joints):
                    if frame < SAMPLES:
                        m = AXES @ transforms[i] @ AXES.inverted()
                        packed += struct.pack("<12f", *(m[row][col] for row in range(3) for col in range(4)))
                    bone = rig.pose.bones[name]
                    bind = arm.bones[name].matrix_local
                    inherited = transforms[parent] if parent >= 0 else Matrix.Identity(4)
                    bone.rotation_mode = "QUATERNION"
                    bone.matrix_basis = bind.inverted() @ inherited.inverted() @ transforms[i] @ bind
                    bone.keyframe_insert("location", frame=frame + 1, group=name)
                    bone.keyframe_insert("rotation_quaternion", frame=frame + 1, group=name)
            actions.append(action)
            track = rig.animation_data.nla_tracks.new()
            track.name = clip
            track.strips.new(clip, 1, action)
            track.mute = True
        rig.animation_data.action = None
        for track in rig.animation_data.nla_tracks:
            track.mute = False
        scene.frame_set(1)
        bpy.ops.object.select_all(action="DESELECT")
        for obj in [rig] + [obj for obj, _, _ in self.meshes]:
            obj.select_set(True)
        export = OUT / "glb"
        export.mkdir(exist_ok=True)
        assert bpy.ops.export_scene.gltf(filepath=str(export / (self.name + ".glb")),
                                          export_format="GLB", use_selection=True,
                                          export_animation_mode="NLA_TRACKS") == {"FINISHED"}
        for track in rig.animation_data.nla_tracks:
            track.mute = True
        rig.animation_data.action = actions[1]
        return rig, packed


creatures = [
    Creature("Deer").animal("deer", False), Creature("Fox").animal("fox", False),
    Creature("Wolf").animal("wolf", False), Creature("Eroded_Wolf").animal("wolf", True),
    Creature("Eroded_Deer").animal("deer", True), Creature("Eroded_Humanoid").human(),
]
output = bytearray(struct.pack("<8s2I", b"GDFAUNA1", len(creatures), SAMPLES))
for i, creature in enumerate(creatures):
    rig, packed = creature.finish()
    output += packed
for i, creature in enumerate(creatures):
    rig = next(obj for obj in creature.collection.objects if obj.type == "ARMATURE")
    rig.location.x = (i - 2.5) * 1.63
    rig.rotation_euler.z = -.62
    rig.animation_data.action = bpy.data.actions[creature.name + "_Walk"]
(OUT / "Ernheim.faunamesh").write_bytes(output)

def aim(obj, target):
    obj.rotation_euler = (Vector(target) - obj.location).to_track_quat("-Z", "Y").to_euler()

bpy.ops.mesh.primitive_plane_add(size=200, location=(0, 0, -.02))
bpy.context.object.data.materials.append(materials["mane"])
bpy.ops.object.camera_add(location=(.4, -12, 5.1))
scene.camera = bpy.context.object
aim(scene.camera, (0, 0, .87))
scene.camera.data.type = "ORTHO"
scene.camera.data.ortho_scale = 10.7
for location, power, tint in [((-4, -4, 6), 1200, (1, .82, .65)),
                              ((4, -2, 5), 900, (.68, .8, 1)),
                              ((0, 5, 6), 1400, (.74, .86, 1))]:
    bpy.ops.object.light_add(type="AREA", location=location)
    light = bpy.context.object
    light.data.energy, light.data.size, light.data.color = power, 6, tint
    aim(light, (0, 0, .6))
scene.render.engine = "CYCLES"
scene.cycles.samples = 18
scene.cycles.use_denoising = True
scene.render.resolution_x, scene.render.resolution_y = 1560, 620
scene.render.filepath = "//Fauna_Lineup.png"
scene.frame_set(5)
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(OUT / "Ernheim_Fauna.blend"), compress=True)
bpy.ops.render.render(write_still=True)
