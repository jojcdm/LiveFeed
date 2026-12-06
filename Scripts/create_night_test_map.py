"""Build /Game/LiveFeed/Maps/Lvl_TestNight: the First Person test arena at night, for judging lights and exposure.

Copies every static mesh from Lvl_FirstPerson into a new (non-World-Partition) level, then lights it with:
  - a dim cool moon (sun near zero) and a dark sky
  - one cool-white fluorescent fixture (3800 K, slight green tint)
  - one sodium street lamp (2400 K)
  - a dim warm interior corner
The player starts on the arena floor facing a wall ~5 m away.

Run: UnrealEditor-Cmd.exe LiveFeed.uproject -run=pythonscript -script=Scripts/create_night_test_map.py
"""

import unreal

SRC = "/Game/FirstPerson/Lvl_FirstPerson"
DST = "/Game/LiveFeed/Maps/Lvl_TestNight"

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

# 1) Read the arena geometry from the day map.
unreal.EditorLoadingAndSavingUtils.load_map(SRC)
meshes = []
for a in actors.get_all_level_actors():
    if not isinstance(a, unreal.StaticMeshActor):
        continue
    smc = a.static_mesh_component
    mesh = smc.static_mesh
    if mesh is None or "SkySphere" in mesh.get_name():
        continue  # the night sky comes from the atmosphere, not the day sky sphere
    meshes.append((a.get_actor_label(), mesh, a.get_actor_transform(), list(smc.get_materials())))
unreal.log("NIGHTMAP: %d meshes copied from %s" % (len(meshes), SRC))

# 2) Fresh level.
if unreal.EditorAssetLibrary.does_asset_exist(DST):
    # Rebuild in place: clear every actor except the level's own world settings / brush.
    unreal.EditorLoadingAndSavingUtils.load_map(DST)
    for a in actors.get_all_level_actors():
        if not isinstance(a, (unreal.WorldSettings, unreal.Brush)):
            actors.destroy_actor(a)
elif not levels.new_level(DST, False):
    raise RuntimeError("could not create " + DST)

for label, mesh, xf, mats in meshes:
    a = actors.spawn_actor_from_class(unreal.StaticMeshActor, xf.translation, xf.rotation.rotator())
    a.set_actor_scale3d(xf.scale3d)
    a.set_actor_label(label)
    smc = a.static_mesh_component
    smc.set_static_mesh(mesh)
    for i, m in enumerate(mats):
        smc.set_material(i, m)


def spawn(cls, loc, rot=unreal.Rotator(0, 0, 0), label=None):
    a = actors.spawn_actor_from_class(cls, loc, rot)
    if label:
        a.set_actor_label(label)
    return a


# Moon: near-zero cool key light, still drives the (now dark) sky atmosphere.
moon = spawn(unreal.DirectionalLight, unreal.Vector(0, 0, 600), unreal.Rotator(roll=0, pitch=-35, yaw=60), "Moon")
mc = moon.get_component_by_class(unreal.DirectionalLightComponent)
mc.set_intensity(0.08)  # lux
mc.set_editor_property("use_temperature", True)
mc.set_editor_property("temperature", 4100.0)
mc.set_light_color(unreal.LinearColor(0.75, 0.82, 1.0, 1.0))
mc.set_editor_property("atmosphere_sun_light", True)

spawn(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), label="SkyAtmosphere")
sky = spawn(unreal.SkyLight, unreal.Vector(0, 0, 500), label="SkyLight")
sc = sky.get_component_by_class(unreal.SkyLightComponent)
sc.set_editor_property("real_time_capture", True)
sc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
sc.set_intensity(1.0)
fog = spawn(unreal.ExponentialHeightFog, unreal.Vector(0, 0, -100), label="Fog")
fog.get_component_by_class(unreal.ExponentialHeightFogComponent).set_editor_property("fog_density", 0.01)

# Cool fluorescent fixture over the far half of the arena (3800 K, slight green).
fl = spawn(unreal.RectLight, unreal.Vector(-900, -600, 330), unreal.Rotator(roll=0, pitch=-90, yaw=0), "Fluorescent_3800K")
fc = fl.get_component_by_class(unreal.RectLightComponent)
fc.set_editor_property("intensity_units", unreal.LightUnits.LUMENS)
fc.set_intensity(2500.0)
fc.set_editor_property("use_temperature", True)
fc.set_editor_property("temperature", 3800.0)
fc.set_light_color(unreal.LinearColor(0.86, 1.0, 0.84, 1.0))
fc.set_editor_property("source_width", 120.0)
fc.set_editor_property("source_height", 15.0)
fc.set_editor_property("attenuation_radius", 1500.0)

# Sodium street lamp out in the yard (2400 K).
na = spawn(unreal.PointLight, unreal.Vector(0, -1500, 600), label="Sodium_2400K")
nc = na.get_component_by_class(unreal.PointLightComponent)
nc.set_editor_property("intensity_units", unreal.LightUnits.LUMENS)
nc.set_intensity(5000.0)
nc.set_editor_property("use_temperature", True)
nc.set_editor_property("temperature", 2400.0)
nc.set_light_color(unreal.LinearColor(1.0, 0.82, 0.55, 1.0))
nc.set_editor_property("attenuation_radius", 3000.0)
nc.set_editor_property("source_radius", 8.0)

# Dim warm interior corner between the end wall and the ramp.
cn = spawn(unreal.PointLight, unreal.Vector(1740, -760, 150), label="DimCorner_2700K")
cc = cn.get_component_by_class(unreal.PointLightComponent)
cc.set_editor_property("intensity_units", unreal.LightUnits.LUMENS)
cc.set_intensity(60.0)
cc.set_editor_property("use_temperature", True)
cc.set_editor_property("temperature", 2700.0)
cc.set_editor_property("attenuation_radius", 450.0)

# Player: arena floor, facing the end wall (face at x = 1800) from ~5 m.
spawn(unreal.PlayerStart, unreal.Vector(1300, -550, 100), unreal.Rotator(0, 0, 0), "PlayerStart")

levels.save_current_level()
unreal.log("NIGHTMAP: saved " + DST)
