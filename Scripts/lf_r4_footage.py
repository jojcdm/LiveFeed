"""Rebuild only the existing footage post-process asset."""
from pathlib import Path
import unreal
src = Path(unreal.Paths.project_dir()) / "Scripts" / "create_bodycam_assets.py"
defs, marker, _ = src.read_text(encoding="utf-8-sig").partition("\nensure_folder()\nbuild_flame_material()")
if not marker:
    raise RuntimeError("Unexpected builder version")
scope = {"__name__":"lf_r4_defs","__file__":str(src)}
exec(compile(defs,str(src),"exec"),scope)
path = scope["FOLDER"] + "/" + scope["FOOTAGE_NAME"]
if path != "/Game/LiveFeed/Bodycam/M_FootageLook" or not unreal.EditorAssetLibrary.load_asset(path):
    raise RuntimeError("Expected R2 footage material missing")
material = scope["build_footage_material"]()
if not unreal.EditorAssetLibrary.save_loaded_asset(material,only_if_is_dirty=False):
    raise RuntimeError("Footage save failed")
unreal.log("LIVE FEED: R4 footage saved")
