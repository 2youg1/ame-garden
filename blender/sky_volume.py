"""Load advected cloud volumes in metres and light the scene through them."""

import json
import math
from pathlib import Path

import bpy
from mathutils import Vector

LAYERS = {"rain_deck": "Low rain deck", "anvil": "Upper cloud"}


def volume_shader(label):
    material = bpy.data.materials.new(label)
    material.use_nodes = True
    tree = material.node_tree
    tree.nodes.clear()

    def node(name, x, y):
        item = tree.nodes.new("ShaderNode" + name)
        item.location = x, y
        return item

    extinction = node("Attribute", -700, 140)
    extinction.attribute_name = "density"
    extinction.label = "Extinction per metre"
    scattering = node("VolumeScatter", -220, 120)
    scattering.inputs["Color"].default_value = (0.992, 0.996, 1.0, 1.0)
    scattering.inputs["Anisotropy"].default_value = 0.54
    absorption = node("VolumeAbsorption", -220, -100)
    absorption.inputs["Color"].default_value = (0.06, 0.04, 0.02, 1.0)
    for i, (target, fraction) in enumerate(((scattering, 0.989), (absorption, 0.011))):
        factor = node("Math", -472, 120 - 205 * i)
        factor.operation = "MULTIPLY"
        factor.inputs[1].default_value = fraction
        tree.links.new(extinction.outputs["Fac"], factor.inputs[0])
        tree.links.new(factor.outputs[0], target.inputs["Density"])
    add = node("AddShader", 44, 120)
    tree.links.new(scattering.outputs[0], add.inputs[0])
    tree.links.new(absorption.outputs[0], add.inputs[1])
    tree.links.new(add.outputs[0], node("OutputMaterial", 260, 120).inputs["Volume"])
    return material


def atmosphere(scene, sun, solar, collection):
    world = bpy.data.worlds.new("Tokyo   /   molecular sky")
    world.use_nodes = True
    scene.world = world
    tree = world.node_tree
    source = tree.nodes.new("ShaderNodeTexSky")
    source.sky_type = "NISHITA"
    source.sun_disc = False
    source.sun_elevation = math.asin(max(-1.0, min(sun[2], 1.0)))
    source.sun_rotation = math.atan2(sun[0], sun[1])
    source.altitude = 29.0
    source.dust_density = 1.4
    source.air_density = 1.0
    source.location = -485, 292
    bg = tree.nodes.get("Background")
    bg.inputs["Strength"].default_value = 0.18
    tree.links.new(source.outputs["Color"], bg.inputs["Color"])
    data = bpy.data.lights.new("Unoccluded solar irradiance", "SUN")
    star = bpy.data.objects.new(data.name, data)
    collection.objects.link(star)
    star.location = Vector(sun) * 45
    star.rotation_mode = "QUATERNION"
    star.rotation_quaternion = Vector(sun).to_track_quat("Z", "Y")
    data.angle = math.radians(0.533)
    scale = max(solar)
    data.energy = scale if sun[2] > 0 else 0
    data.color = tuple(c / max(scale, 1.0e-7) for c in solar)
    return star


def install(scene, folder, frame, export=None, lighting=True):
    """Frame numbers follow Blender convention. VDB grids stay external."""
    folder = Path(folder).resolve()
    manifest = json.loads((folder / "weather.json").read_text(encoding="utf-8"))
    if (
        manifest["schema"] != 1
        or manifest["frame"] != "east_north_up"
        or [item["layer"] for item in manifest["media"]] != list(LAYERS)
    ):
        raise ValueError("Unexpected volume coordinate system or layer list")
    collection = bpy.data.collections.new("Atmosphere   /   moving cloud volumes")
    scene.collection.children.link(collection)
    collection.color_tag = "COLOR_05"
    collection["Time (s)"] = manifest["time_s"]
    collection["Rainfall (mm/h)"] = manifest["rain_mm_h"]
    collection["Snow fraction"] = manifest["snow_fraction"]
    if lighting:
        atmosphere(scene, manifest["sun"], manifest["solar_rgb"], collection)
    for camera in (o for o in scene.objects if o.type == "CAMERA"):
        camera.data.clip_end = max(35000, camera.data.clip_end)
    scene.cycles.volume_bounces = max(3, scene.cycles.volume_bounces)
    scene.cycles.volume_max_steps = max(768, scene.cycles.volume_max_steps)
    for entry in manifest["media"]:
        key = entry["layer"]
        path = (folder / (key + ".vdb")).resolve(strict=True)
        data = bpy.data.volumes.new(LAYERS[key])
        data.filepath = str(path)
        data.grids.load()
        if not data.grids.get("density"):
            raise ValueError(f"Missing extinction in {key}")
        data.name = LAYERS[key]
        data.display.density = 1.0
        data.materials.append(volume_shader(LAYERS[key] + "   /   water"))
        obj = bpy.data.objects.new(data.name, data)
        collection.objects.link(obj)
        obj["Active voxels"] = entry["voxels"]
        obj["Voxel edge (m)"] = manifest["voxel_m"]
        obj["Drift (m/s)"] = entry["velocity_m_s"]
        obj.display_type = "BOUNDS"
        # Keep weather visible in the final render and out of the
        # modelling viewport so framing the assembly stays practical.
        bpy.context.view_layer.update()
        obj.hide_set(True)
        for n in (scene.frame_start, scene.frame_end):
            t = (n - frame) * scene.render.fps_base / scene.render.fps
            obj.location = Vector(entry["velocity_m_s"]) * t
            obj.keyframe_insert(data_path="location", frame=n, group="Wind")
        for curve in obj.animation_data.action.fcurves:
            for point in curve.keyframe_points:
                point.interpolation = "LINEAR"
        if export is not None:
            # Resolve only relative to the destination .blend, even on its
            # first save. The caller must ship both adjacent VDB files.
            data.filepath = bpy.path.relpath(str(path), start=str(Path(export).resolve().parent))
    scene.frame_set(frame)
    return collection
