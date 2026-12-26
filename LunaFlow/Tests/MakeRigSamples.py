"""Generate unskinned humanoids with continuous surfaces, in Blender batch mode.

Run with --background --factory-startup --python-exit-code 1 --python
LunaFlow/Tests/MakeRigSamples.py -- <new output directory>. Tested on 4.2.1.
No add-ons, external files or user scene are required.
"""
import math
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector


# Arm drop, torso radius, head radius, depth, shoulder offset, leg spacing,
# leg radius and foot length. Same voxel size for all six shapes.
SHAPES = [
    ("A-studio", 45, .174, .123, .119, .179, .096, .075, .137),
    ("B-long", 5, .148, .111, .105, .16, .087, .068, .129),
    ("C-broad", 36, .218, .13, .142, .235, .108, .084, .173),
    ("D-compact", 61, .19, .214, .121, .196, .097, .077, .143),
    ("E-down", 83, .161, .131, .106, .185, .099, .073, .138),
    ("F-close", 74, .194, .148, .115, .21, .105, .087, .167),
]


def generate(path, label, drop, body, head, depth, shoulder, hip, leg, feet):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    surface = bmesh.new()

    def blob(p, size, rotation=None):
        transform = Matrix.Translation(Vector(p))
        if rotation:
            transform = transform @ rotation.to_matrix().to_4x4()
        transform = transform @ Matrix.Diagonal(Vector([*size, 1]))
        bmesh.ops.create_uvsphere(surface, u_segments=28, v_segments=18, radius=1, matrix=transform)

    def limb(a, b, r):
        a, b = Vector(a), Vector(b)
        axes = (r, r, (b - a).length * .5 + r * .42)
        blob((a + b) * .5, axes, (b - a).to_track_quat('Z', 'Y'))
        blob(a, (r * .875,) * 3)
        blob(b, (r * .835,) * 3)

    blob((0, 0, 1.292), (body, depth, .214))
    blob((0, 0, 1.099), (body * .80, depth * .91, .215))
    blob((0, 0, .944), (hip + leg * .95, depth * .98, .123))
    limb((0, 0, 1.392), (0, 0, 1.58), .061)
    blob((0, 0, 1.545 + head * .96), (head, head * 1.03, head * 1.18))
    blob((0, -head * .929, 1.545 + head * .93), (head * .18, head * .20, head * .22))

    for side in (-1, 1):
        k = math.radians(drop)
        x, z = math.cos(k) * side, -math.sin(k)
        upper = Vector((side * shoulder, 0, 1.394))
        elbow = upper + Vector((x, .002, z)) * .291
        hand = elbow + Vector((x, -.065, z)) * .273
        limb((0, 0, 1.398), upper, .076)
        limb(upper, elbow, .064)
        limb(elbow, hand, .05)
        limb(hand, hand + Vector((x, -.1, z)) * .115, .047)
        knee = (side * hip * .94, -.017, .546)
        limb((side * hip, 0, .957), knee, leg)
        limb(knee, (side * hip, .008, .103), leg * .825)
        blob((side * hip, -feet * .45, .06), (leg * .94, feet, .071))

    mesh = bpy.data.meshes.new(label)
    surface.to_mesh(mesh)
    surface.free()
    obj = bpy.data.objects.new(label, mesh)
    bpy.context.collection.objects.link(obj)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj

    # Fuse intersecting surfaces, including wrist / hip contacts in the low pose.
    mesh.remesh_voxel_size = .012
    bpy.ops.object.voxel_remesh()
    smooth = obj.modifiers.new(name="Surface", type='SMOOTH')
    smooth.factor = .75
    smooth.iterations = 6
    bpy.ops.object.modifier_apply(modifier=smooth.name)
    simplify = obj.modifiers.new(name="Simplify", type='DECIMATE')
    simplify.ratio = .20
    bpy.ops.object.modifier_apply(modifier=simplify.name)
    mat = bpy.data.materials.new(name="Clay")
    mat.diffuse_color = (.36, .64, .53, 1)
    obj.data.materials.append(mat)
    bpy.ops.object.shade_smooth()
    bpy.ops.export_scene.fbx(filepath=str(path), use_selection=True, apply_unit_scale=True,
                             add_leaf_bones=False, bake_anim=False)
    print(label, len(mesh.vertices))


if __name__ == "__main__":
    if not bpy.app.background or "--" not in sys.argv or sys.argv[-2] != "--":
        raise RuntimeError("Run Blender in background mode with -- <output directory>.")
    folder = Path(sys.argv[-1]).resolve()
    folder.mkdir(exist_ok=True, parents=True)
    files = [folder / (shape[0] + ".fbx") for shape in SHAPES]
    if any(path.exists() for path in files):
        raise FileExistsError("Choose a fresh directory to avoid overwriting existing FBX files.")
    for path, shape in zip(files, SHAPES):
        generate(path, *shape)
