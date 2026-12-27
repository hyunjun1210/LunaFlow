"""Blender background render. Uses only the baked LunaFlow sample and analytic studio lights.
blender -b --factory-startup --python-exit-code 1 -P Release/Media/KeyArt.py -- Courier.lunaflow out 2048 wave jump walk
"""
import sys
import json
import math
from pathlib import Path
import bpy
from mathutils import Matrix, Quaternion, Vector

source, output, size, *shots = sys.argv[sys.argv.index("--") + 1:]
sample = json.loads(Path(source).read_text("utf-8"))
scene = sample["scene"]
folder = Path(output).resolve()
folder.mkdir(exist_ok=True, parents=True)
size = int(size)
settings = {
    # clip, key time, azimuth in degrees, camera elevation relative to center
    "wave": (0, 3.01, 19, .66),
    "jump": (2, 1.02, 32, -.65),
    "walk": (1, .05, 38, .34),
    "salute": (0, .08, -14, .56),
}


def point(obj, target):
    obj.rotation_euler = (Vector(target) - obj.location).to_track_quat("-Z", "Y").to_euler()


def rotation(a):
    x, y, z, w = a
    return Quaternion((w, x, y, z)).normalized()


def interpolate(keys, t, convert):
    if t <= keys[0]["time"]:
        return convert(keys[0]["value"])
    for a, b in zip(keys, keys[1:]):
        if t <= b["time"]:
            left, right = convert(a["value"]), convert(b["value"])
            r = (t - a["time"]) / (b["time"] - a["time"])
            return left.slerp(right, r) if convert is rotation else left.lerp(right, r)
    return convert(keys[-1]["value"])


def pose(clip, t):
    tracks = {track["bonePath"]: track for track in sample["clips"][clip]["tracks"]}
    matrices = []
    for bone in scene["bones"]:
        bind, track = bone["bindLocal"], tracks.get(bone["path"], {})

        def get(field, kind):
            keys = track.get(field + "s", [])
            return interpolate(keys, t, kind) if keys else kind(bind[field])

        local = Matrix.LocRotScale(get("translation", Vector) if not track.get("positions")
                                    else interpolate(track["positions"], t, Vector),
                                    get("rotation", rotation), get("scale", Vector))
        matrices.append(matrices[bone["parent"]] @ local if bone["parent"] >= 0 else local)
    return matrices


def surface(name):
    palette = {
        "Ceramic": ((.809, .82, .79), .06, .26),
        "Carbon": ((.062, .081, .099), .53, .31),
        "Joints": ((.021, .028, .033), .14, .4),
        "Apricot": ((1.0, .30, .009), .23, .25),
        "Vermilion": ((.87, .085, .004), .32, .23),
        "Visor": ((.004, .014, .024), .62, .19),
        "Lights": ((.11, .95, .88), .15, .17),
        "Alloy": ((.406, .45, .48), .84, .21),
        "Highlights": ((.91, .99, 1.), .20, .2),
        "Seams": ((.008, .014, .022), .15, .34),
    }
    color, metal, rough = palette[name]
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    n = mat.node_tree.nodes.get("Principled BSDF")
    n.inputs["Base Color"].default_value = (*color, 1.)
    n.inputs["Metallic"].default_value = metal
    n.inputs["Roughness"].default_value = rough
    if name in ("Lights", "Highlights"):
        n.inputs["Emission Color"].default_value = (*color, 1.)
        n.inputs["Emission Strength"].default_value = 2 if name == "Lights" else .42
    if name in ("Visor", "Apricot", "Ceramic"):
        n.inputs["Coat Weight"].default_value = .23
        n.inputs["Coat Roughness"].default_value = .18
    return mat


def geometry(shot):
    clip, t, _, _ = settings[shot]
    matrices = pose(clip, t)
    bounds = []
    for mesh in scene["meshes"]:
        skin = []
        for slot in mesh["skin"]:
            iv = slot["inverseBind"]
            inv = Matrix([iv[i:i+4] for i in range(0, 16, 4)]).transposed()
            skin.append(matrices[slot["bone"]] @ inv)
        points = []
        for v in mesh["vertices"]:
            p = Vector(v["p"])
            state = sum(((skin[j] @ p)*w for j, w in zip(v["j"], v["w"]) if w > 0), Vector())
            points.append((state.x, state.z, state.y))
        bounds.extend(points)
        idx = mesh["indices"]
        faces = [idx[i:i+3] for i in range(0, len(idx), 3)]
        data = bpy.data.meshes.new(mesh["name"])
        data.from_pydata(points, [], faces)
        data.validate()
        obj = bpy.data.objects.new(data.name, data)
        bpy.context.collection.objects.link(obj)
        data.materials.append(surface(scene["materials"][mesh["material"]]["name"]))
        # Each part is closed, so recalculate normals after the handedness swap.
        import bmesh
        bm = bmesh.new()
        bm.from_mesh(data)
        bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
        bm.to_mesh(data)
        bm.free()
        data.polygons.foreach_set("use_smooth", [True] * len(data.polygons))
        mod = obj.modifiers.new(name="Smooth studio silhouette", type="SUBSURF")
        mod.levels = 1
        mod.render_levels = 2 if size >= 1500 else 1
    return [Vector(p) for p in bounds]


def light(name, xyz, color, intensity, width, height, target):
    lamp = bpy.data.lights.new(name, "AREA")
    lamp.energy = intensity
    lamp.shape = "RECTANGLE"
    lamp.size, lamp.size_y = width, height
    lamp.color = color
    obj = bpy.data.objects.new(name, lamp)
    bpy.context.collection.objects.link(obj)
    obj.location = Vector(xyz) + target
    point(obj, target)


def render(shot):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    s.render.engine = "CYCLES"
    s.cycles.samples = 64 if size >= 1500 else 12
    s.cycles.use_denoising = True
    s.cycles.max_bounces = 5
    s.cycles.adaptive_threshold = .009 if size >= 1500 else .03
    try:
        prefs = bpy.context.preferences.addons["cycles"].preferences
        prefs.compute_device_type = "OPTIX"
        prefs.refresh_devices()
        for dev in prefs.devices:
            dev.use = (dev.type == "OPTIX")
        if any(dev.use for dev in prefs.devices):
            s.cycles.device = "GPU"
    except (TypeError, AttributeError, KeyError):
        pass
    s.render.resolution_percentage = 100
    s.render.resolution_x = s.render.resolution_y = size
    s.render.film_transparent = True
    s.render.image_settings.file_format = "PNG"
    s.render.image_settings.color_mode = "RGBA"
    s.render.image_settings.color_depth = "8"
    s.view_settings.view_transform = "AgX"
    s.view_settings.look = "AgX - Medium High Contrast"
    s.world = bpy.data.worlds.new("Studio")
    s.world.color = (.044, .075, .092)
    points = geometry(shot)
    _, _, angle, up = settings[shot]
    az = math.radians(angle)
    center = Vector([(min(p[i] for p in points)+max(p[i] for p in points))/2 for i in range(3)])
    cam = bpy.data.cameras.new("Product lens")
    s.camera = bpy.data.objects.new("Camera", cam)
    bpy.context.collection.objects.link(s.camera)
    s.camera.location = center + Vector((5.3*math.sin(az), -5.3*math.cos(az), up))
    point(s.camera, center)
    bpy.context.view_layer.update()
    proj = s.camera.matrix_world.inverted()
    view = [proj @ p for p in points]
    factor = max(max(abs(p.x), abs(p.y)) / -p.z for p in view)
    cam.lens = cam.sensor_width * .473 / factor
    light("Softbox", (-3, -3.6, 4), (1., .87, .72), 595, 3.6, 3.0, center)
    light("Fill", (3.6, -1.6, 1.9), (.60, .87, 1.), 225, 1, 3, center)
    light("Aqua rim", (1.6, 2, .5), (.20, .94, 1.), 450, .46, 3.1, center)
    light("Warm edge", (-2.5, 1., 1.2), (1., .54, .29), 150, .78, 2.9, center)
    light("Topline", (.6, .6, 3.5), (.73, .89, 1.), 225, 2, 1, center)
    light("Bounce", (0, -2, -.9), (.60, .82, 1.), 42, 2.3, 1.6, center)
    s.render.filepath = str(folder / (shot+".png"))
    bpy.ops.render.render(write_still=True)
    print("Saved", shot, s.cycles.device, flush=True)


for label in shots or settings:
    render(label)
