# LIVE FEED - rebuild only the two bodycam post-process materials (M_BodycamLens and M_FootageLook) from
# create_bodycam_assets.py, and the lamp streak kernel (KERNEL=0 skips it), leaving DA_Bodycam and the rest untouched. Run: UnrealEditor-Cmd.exe LiveFeed.uproject
# -run=pythonscript -script=Scripts/rebuild_bodycam_post.py
import os
import unreal

src_path = os.path.join(unreal.Paths.project_dir(), "Scripts", "create_bodycam_assets.py")
with open(src_path, encoding="utf-8") as f:
    src = f.read()
# Everything above the build calls at the bottom (they start at ensure_folder()).
defs = src[:src.index("\nensure_folder()\nbuild_flame_material()")]
ns = {"__name__": "create_bodycam_assets_defs"}
exec(compile(defs, src_path, "exec"), ns)
ns["ensure_folder"]()
ns["build_material"]()
ns["build_footage_material"]()
ns["build_lamp_material"]()
if os.environ.get("KERNEL", "1") == "1":
    ns["build_streak_kernel"]()
unreal.log("LIVE FEED: bodycam post materials rebuilt")
