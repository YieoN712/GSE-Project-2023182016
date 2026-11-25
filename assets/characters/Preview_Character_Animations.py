"""Inspect skin/action data and render 24 PNGs for a run preview without running the game."""

from math import isfinite, pi
from pathlib import Path
import sys

import bpy
from mathutils import Matrix, Vector

OUT = Path(__file__).resolve().parent
sys.path.insert(0, str(OUT))
from Character_Rig import NAMES, pose
bpy.ops.wm.open_mainfile(filepath=str(OUT / "Ernheim_Character_Kit.blend"))
scene = bpy.context.scene
rigs = sorted((o for o in scene.objects if o.type == "ARMATURE"), key=lambda o: o.name)
clips = ("Run", "Walk", "Gather", "Ledger", "Sell")
for rig in rigs:
    assert len(rig.data.bones) == 9
    for obj in rig.children:
        assert all(abs(sum(g.weight for g in v.groups) - 1) < 1e-5 for v in obj.data.vertices)
    for name in ("Idle", "Walk", "Run", "Repair", "Gather", "Ledger", "Sell", "Rest"):
        rig.animation_data.action = bpy.data.actions[rig.name[:2] + "_" + name]
        stop = int(rig.animation_data.action.frame_range[1])
        scene.frame_set(1)
        start_pose = [b.matrix.copy() for b in rig.pose.bones]
        scene.frame_set(stop)
        assert max(abs(a - b) for bone, saved in zip(rig.pose.bones, start_pose)
                   for row_a, row_b in zip(bone.matrix, saved)
                   for a, b in zip(row_a, row_b)) < 1e-4, (rig.name, name)
        for frame in (1, stop // 4, stop // 2, 3 * stop // 4):
            scene.frame_set(frame)
            motion = 2 if name == "Run" else 1 if name == "Walk" else 0
            task = "Wait" if name in {"Idle", "Walk", "Run"} else name
            transforms = pose((frame - 1) / (stop - 1) * 2 * pi, motion, 0, task, loop=True)[3]
            for bone_name, (angle, dy, dz) in zip(NAMES, transforms):
                bone = rig.pose.bones[bone_name]
                expected = Matrix.Rotation(angle, 4, "X")
                expected.translation = Vector((0, -dz, dy))
                actual = bone.matrix @ bone.bone.matrix_local.inverted()
                assert max(abs(a - b) for row_a, row_b in zip(actual, expected)
                           for a, b in zip(row_a, row_b)) < 1e-4, (rig.name, name, bone.name)
            graph = bpy.context.evaluated_depsgraph_get()
            for obj in rig.children:
                evaluated = obj.evaluated_get(graph)
                mesh = evaluated.to_mesh()
                assert all(isfinite(x) for v in mesh.vertices for x in v.co)
                assert min(v.co.z for v in mesh.vertices) > -.002, (rig.name, name, frame)
                evaluated.to_mesh_clear()

print("Checked 40 actions: skin weights, loop endpoints, bind matrices, finite geometry and floor clearance.")
scene.render.resolution_x = 1100
scene.render.resolution_y = 570
scene.cycles.samples = 12
camera = scene.camera
camera.location = (-3.8, -8.5, 2.6)
camera.rotation_euler = (Vector((0, 0, .96)) - camera.location).to_track_quat("-Z", "Y").to_euler()
scene.render.filepath = str(OUT / "Character_Animation_Preview.png")
for rig, clip in zip(rigs, clips):
    rig.animation_data.action = bpy.data.actions[rig.name[:2] + "_" + clip]
scene.frame_set(7)
bpy.ops.render.render(write_still=True)

# A single protagonist, viewed from the side, displays one full run cycle.
for rig in rigs[1:]:
    for obj in rig.children:
        obj.hide_render = True
hero = rigs[0]
hero.parent.location = (0, 0, 0)
hero.parent.rotation_euler.z = 0
hero.animation_data.action = bpy.data.actions["01_Run"]
camera.location = (3.3, -4.0, 2.0)
camera.rotation_euler = (Vector((0, 0, .88)) - camera.location).to_track_quat("-Z", "Y").to_euler()
camera.data.ortho_scale = 2.35
scene.render.resolution_x = 440
scene.render.resolution_y = 440
scene.cycles.samples = 8
frames = OUT / "preview_frames"
frames.mkdir(exist_ok=True)
for frame in range(1, 25):
    scene.frame_set(frame)
    scene.render.filepath = str(frames / f"Run_{frame:02}.png")
    bpy.ops.render.render(write_still=True)
