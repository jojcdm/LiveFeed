# LIVE FEED - import the LF-9 pistol (Import/Pistol/SKM_LF9.glb, built by Import/Pistol/build_glb.py) as a skeletal
# mesh and log where its bones (moving parts plus marker bones Muzzle, ShellEject, sights, TriggerFace) landed.
# Run: UnrealEditor-Cmd.exe LiveFeed.uproject -run=pythonscript -script=Scripts/import_lf9.py
import json
import os
import unreal

EAL = unreal.EditorAssetLibrary
DEST = "/Game/LiveFeed/Weapon/LF9"
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(PROJECT, "Import", "Pistol", "SKM_LF9.glb")
FRAME = json.load(open(os.path.join(PROJECT, "Import", "Pistol", "lf9_game_frame.json")))

if EAL.does_directory_exist(DEST):
    EAL.delete_directory(DEST)
EAL.make_directory(DEST)

task = unreal.AssetImportTask()
task.filename = SRC
task.destination_path = DEST
task.automated = True
task.replace_existing = True
task.save = True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
for p in task.imported_object_paths:
    unreal.log("LF9IMPORT imported " + p)

skm = None
for a in EAL.list_assets(DEST, recursive=True):
    obj = EAL.load_asset(a)
    unreal.log("LF9IMPORT asset %s %s" % (a, obj.get_class().get_name()))
    if isinstance(obj, unreal.SkeletalMesh):
        skm = obj

if skm:
    pose = unreal.AnimPoseExtensions.get_reference_pose(skm.skeleton)
    for b in unreal.AnimPoseExtensions.get_bone_names(pose):
        t = unreal.AnimPoseExtensions.get_bone_pose(pose, b, unreal.AnimPoseSpaces.WORLD)
        l = t.translation
        unreal.log("LF9IMPORT bone %s %.3f %.3f %.3f rot %s" % (b, l.x, l.y, l.z, t.rotation.rotator()))
    bounds = skm.get_bounds()
    unreal.log("LF9IMPORT bounds origin %s extent %s" % (bounds.origin, bounds.box_extent))
    for i, m in enumerate(skm.materials):
        unreal.log("LF9IMPORT slot %d %s" % (i, m.material_slot_name))
    # One instance of M_LF9 per part (built by Scripts/create_range_assets.py), Part = slot index.
    master = EAL.load_asset("/Game/LiveFeed/Weapon/M_LF9")
    if master:
        mats = list(skm.materials)
        for i, m in enumerate(mats):
            name = "MI_LF9_" + str(m.material_slot_name)
            mi_path = DEST + "/" + name
            if EAL.does_asset_exist(mi_path):
                EAL.delete_asset(mi_path)
            mi = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, DEST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
            unreal.MaterialEditingLibrary.set_material_instance_parent(mi, master)
            unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mi, "Part", float(i))
            EAL.save_loaded_asset(mi)
            m.set_editor_property("material_interface", mi)
            mats[i] = m
            unreal.log("LF9IMPORT material %d %s -> %s" % (i, m.material_slot_name, name))
        skm.set_editor_property("materials", mats)
        EAL.save_loaded_asset(skm)
    else:
        unreal.log_warning("LF9IMPORT M_LF9 missing: run Scripts/create_range_assets.py first")
    # Muzzle, ShellEject, RearSightNotch, FrontSightTop and TriggerFace are marker bones in the mesh itself:
    # sockets can't be added from Python, and the game looks bones up by name the same way.
    unreal.log("LF9IMPORT done")
