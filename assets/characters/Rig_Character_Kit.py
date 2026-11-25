"""Author shared armatures, three-weight skinning and looped actions in Blender."""

import json
from math import pi
from pathlib import Path

import bpy
from mathutils import Matrix, Vector

from Character_Rig import NAMES, PARENTS, PIVOTS, pose, weights


CLIPS = {"Idle": (60, 0, "Wait"), "Walk": (32, 1, "Wait"),
         "Run": (24, 2, "Wait"), "Repair": (48, 0, "Repair"),
         "Gather": (60, 0, "Gather"), "Ledger": (60, 0, "Ledger"),
         "Sell": (72, 0, "Sell"), "Rest": (72, 0, "Rest")}


def build_rigged_library(out):
    scene = bpy.context.scene
    scene.render.fps = 30
    scene.frame_start, scene.frame_end = 1, 32
    lineup = bpy.data.collections.get("PREVIEW  |  Five assembled characters")
    manifest = json.loads((out / "Character_Kit.json").read_text(encoding="utf-8"))
    rigs = []
    for collection in list(lineup.children):
        root = next(obj for obj in collection.objects if obj.type == "EMPTY")
        armature = bpy.data.armatures.new(root.name + "_Skeleton")
        rig = bpy.data.objects.new(root.name + "_Rig", armature)
        collection.objects.link(rig)
        rig.parent = root
        rig.show_in_front = True
        rig["contract"] = "GDCHAR02 / shared 9-bone planar rig"
        bpy.ops.object.select_all(action="DESELECT")
        rig.select_set(True)
        bpy.context.view_layer.objects.active = rig
        bpy.ops.object.mode_set(mode="EDIT")
        for i, (x, y, z) in enumerate(PIVOTS):
            bone = armature.edit_bones.new(NAMES[i])
            bone.head = (x, -z, y)
            bone.tail = (x, -z, y + .12)
            if i:
                bone.parent = armature.edit_bones[NAMES[PARENTS[i]]]
        bpy.ops.object.mode_set(mode="OBJECT")
        armature.display_type = "STICK"
        for obj in list(collection.objects):
            if obj.type != "MESH":
                continue
            # Copy object-level groups so preview copies remain independent of the static library.
            slot = obj["slot"]
            obj.data = obj.data.copy()
            obj.vertex_groups.clear()
            obj.parent = rig
            groups = [obj.vertex_groups.new(name=name) for name in NAMES]
            for vertex in obj.data.vertices:
                x, y, z = vertex.co
                joint, active, bend = weights(slot, (x, z, -y))
                a, b = active / 255, bend / 255
                values = [(0, 1 - a)]
                if joint:
                    distal = joint + 4
                    values.extend(((joint, a * (1 - b)), (distal, a * b)))
                for index, value in values:
                    if value > 0:
                        groups[index].add([vertex.index], value, "REPLACE")
            modifier = obj.modifiers.new("Shared skeletal deformation", "ARMATURE")
            modifier.object = rig
        rig.animation_data_create()
        for clip, (frames, motion, task) in CLIPS.items():
            action = bpy.data.actions.new(root.name[:2] + "_" + clip)
            action.use_fake_user = True
            rig.animation_data.action = action
            for frame in range(1, frames + 2):
                u = (frame - 1) / frames
                time = u * 2 * pi / (3 if task == "Repair" else 1.7)
                # Work clips use their own exact common period, no hard end discontinuity.
                sample_time = u * 2 * pi
                _, _, _, transforms = pose(u * 2 * pi, motion,
                                           sample_time if motion == 0 else time, task, loop=True)
                matrices = []
                for i, transform in enumerate(transforms):
                    a, dy, dz = transform
                    game_matrix = Matrix.Rotation(a, 4, "X")
                    # Game Y up/+Z front -> Blender Z up/-Y front.
                    game_matrix.translation = Vector((0, -dz, dy))
                    matrices.append(game_matrix)
                    bone = rig.pose.bones[NAMES[i]]
                    bone.rotation_mode = "QUATERNION"
                    rest = armature.bones[NAMES[i]].matrix_local
                    parent = matrices[PARENTS[i]] if i else Matrix.Identity(4)
                    bone.matrix_basis = rest.inverted() @ parent.inverted() @ game_matrix @ rest
                    bone.keyframe_insert("location", frame=frame, group=NAMES[i])
                    bone.keyframe_insert("rotation_quaternion", frame=frame, group=NAMES[i])
            # Make endpoints exactly equal for every pose channel, including idle/task oscillations.
            scene.frame_set(1)
            for bone in rig.pose.bones:
                bone.keyframe_insert("location", frame=frames + 1, group=bone.name)
                bone.keyframe_insert("rotation_quaternion", frame=frames + 1, group=bone.name)
            track = rig.animation_data.nla_tracks.new()
            track.name = clip
            strip = track.strips.new(clip, 1, action)
            strip.repeat = 1
            track.mute = True
        rig.animation_data.action = bpy.data.actions[root.name[:2] + "_Walk"]
        rigs.append(rig)
    scene.frame_set(9)
    for rig in rigs:
        for obj in rig.children:
            for vertex in obj.data.vertices:
                assert abs(sum(g.weight for g in vertex.groups) - 1) < 1e-5
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(out / "Ernheim_Character_Kit.blend"), compress=True)
    hero = rigs[0]
    for track in hero.animation_data.nla_tracks:
        track.mute = False
    hero.animation_data.action = None
    bpy.ops.object.select_all(action="DESELECT")
    hero.select_set(True)
    for obj in hero.children:
        obj.select_set(True)
    bpy.ops.export_scene.gltf(filepath=str(out / "glb" / "protagonist_animated.glb"),
                             export_format="GLB", use_selection=True,
                             export_yup=True, export_animation_mode="NLA_TRACKS")
    for track in hero.animation_data.nla_tracks:
        track.mute = True
    hero.animation_data.action = bpy.data.actions["01_Walk"]
    scene.frame_set(9)
    # Side view separates the bent knees and elbows for the motion review.
    camera = scene.camera
    camera.location = (-5.5, -7.5, 3.0)
    camera.rotation_euler = (Vector((0, 0, .95)) - camera.location).to_track_quat("-Z", "Y").to_euler()
    scene.render.filepath = "//Character_Animation_Preview.png"
    bpy.ops.render.render(write_still=True)
    manifest["rig"] = {"bones": list(NAMES), "parents": list(PARENTS),
                       "pivots_game_axes": PIVOTS, "clips": list(CLIPS),
                       "format": "GDCHAR02", "animated_glb": "glb/protagonist_animated.glb"}
    (out / "Character_Kit.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
