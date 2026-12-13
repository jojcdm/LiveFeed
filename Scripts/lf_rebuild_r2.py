"""Run with Scripts/lf_tool.sh py Scripts/lf_rebuild_r2.py."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir()) / "Scripts"


def definitions(name, marker):
    path = root / name
    code, sep, _ = path.read_text(encoding="utf-8-sig").partition(marker)
    if not sep:
        raise RuntimeError(f"Check build boundary in {path}")
    scope = {"__name__": "lf_r2_defs", "__file__": str(path)}
    exec(compile(code, str(path), "exec"), scope)
    return scope


m = definitions("create_motel_assets.py", "\nimport_textures()\nSURFACE = build_surface()")
b = definitions("create_bodycam_assets.py", "\nensure_folder()\nbuild_flame_material()")
eal = unreal.EditorAssetLibrary
paths = [m["MOTEL"] + "/" + name for name in ("M_MotelSurface", "M_MotelRain", "M_MotelSplash")]
paths += [m["ORM_DEFAULT"], m["WHITE"], m["FLAT_NORMAL"], b["FOLDER"] + "/" + b["KERNEL_NAME"]]
for path in paths:
    if not eal.load_asset(path):
        raise RuntimeError(f"Missing input {path}")
for path in paths[1:3]:
    if eal.load_asset(path).get_editor_property("blend_mode") != unreal.BlendMode.BLEND_ADDITIVE:
        raise RuntimeError(f"Expected Round 1 additive material at {path}")
m["build_surface"]()
m["build_rain"]()
tex = b["build_streak_kernel"]()
if not tex or not eal.save_loaded_asset(tex, only_if_is_dirty=False):
    raise RuntimeError("Kernel import or save failed")
unreal.log("LIVE FEED: R2 rebuild finished")
