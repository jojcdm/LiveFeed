# LIVE FEED (gasp branch) - make /Game/LiveFeed/GASP/BP_LFOfficer_GASP: the Game Animation Sample's CMC character Blueprint,
# reparented onto ALFBodycamCharacter with bExternalLocomotion on. Its anim graph drives the legs, pelvis and torso; LiveFeed's
# bodycam rig, pistol, arms IK and input sit on top. Run after `python Scripts/migrate_gasp.py in` (LiveFeed_TryGASP.bat does):
#   UnrealEditor-Cmd.exe LiveFeed.uproject -run=pythonscript -script=<this file> -unattended -nosplash -nullrhi
# The made asset is git-ignored (it is a copy of Epic sample content); re-run this to remake it.
import unreal

SRC = "/Game/Blueprints/SandboxCharacter_CMC"
DST_DIR = "/Game/LiveFeed/GASP"
DST = DST_DIR + "/BP_LFOfficer_GASP"

lib = unreal.EditorAssetLibrary
if not lib.does_asset_exist(SRC):
    raise RuntimeError("GASP content missing: run `python Scripts/migrate_gasp.py in` first")
src = lib.load_asset(SRC)
src_cdo = unreal.get_default_object(src.generated_class())
src_mesh = src_cdo.get_editor_property("mesh")
want = {
    "skeletal_mesh_asset": src_mesh.get_editor_property("skeletal_mesh_asset"),
    "anim_class": src_mesh.get_editor_property("anim_class"),
    "relative_location": src_mesh.get_editor_property("relative_location"),
    "relative_rotation": src_mesh.get_editor_property("relative_rotation"),
}
# Made once and then kept (re-running re-applies the parent and settings; delete it to take a fresh copy of the sample's).
bp = lib.load_asset(DST) if lib.does_asset_exist(DST) else lib.duplicate_asset(SRC, DST)
if not bp:
    raise RuntimeError("could not make " + DST)
parent = unreal.load_class(None, "/Script/LiveFeed.LFBodycamCharacter")
unreal.BlueprintEditorLibrary.reparent_blueprint(bp, parent)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)

cdo = unreal.get_default_object(bp.generated_class())
cdo.set_editor_property("bExternalLocomotion", True)
mesh = cdo.get_editor_property("mesh")
fixed = []
for k, v in want.items():
    if mesh.get_editor_property(k) != v:
        mesh.set_editor_property(k, v)
        fixed.append(k)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
lib.save_loaded_asset(bp)

cdo = unreal.get_default_object(bp.generated_class())
mesh = cdo.get_editor_property("mesh")
unreal.log("LFGASP made %s parent=%s external=%s mesh=%s anim=%s meshclass=%s restored=%s" % (
    DST, bp.generated_class().get_super_class() if hasattr(bp.generated_class(), "get_super_class") else "?",
    cdo.get_editor_property("bExternalLocomotion"), mesh.get_editor_property("skeletal_mesh_asset").get_name() if mesh.get_editor_property("skeletal_mesh_asset") else None,
    mesh.get_editor_property("anim_class").get_name() if mesh.get_editor_property("anim_class") else None, mesh.get_class().get_name(), fixed))
